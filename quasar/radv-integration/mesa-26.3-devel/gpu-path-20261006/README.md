# 0035 — revisão do lado GPU do driver e knobs

Aplicar depois de 0001–0032 + [0033](../adpf-hints-20261006/README.md) + [0034](../cpu-path-20261006/README.md).
Pacote: [perf4](../../../../packages/quasar940-adrenotools/perf4/README.md). **BUILT / NOT DEVICE-TESTED.**
O 0035 **não muda o comportamento padrão**: só acrescenta knobs e corrige o modo 2 de espera, que não
é o padrão.

## Escopo

Tudo o que a série acrescenta ao fluxo de comandos e que custa tempo de GPU ou reduz vazão:

- flushes e drenos por draw;
- barreiras PWS;
- prefetch de shader;
- binning;
- compressão de imagens (DCC/HTILE/FMASK);
- formato de export de cor;
- NGG (culling, reuso de vértice, modo);
- preâmbulo por submit;
- decodificação BCn.

Medição de contexto: nas janelas do RDR2 a GPU fica 32–49% ocupada, no clock mínimo.
Isso sugere priorizar CPU/sincronização, mas não exclui custo GPU/driver nem
prova que ADPF/FEX liberarão a CPU. Nenhuma mudança arriscada GPU virou padrão.

## Custos de GPU encontrados, do maior para o menor (estimado)

| # | O quê | Onde | Custo | Status |
| --- | --- | --- | --- | --- |
| 1 | **Dreno VS/PS após cada draw e CS após cada dispatch** (0023 modo 1, padrão) | `radv_cmd_buffer_after_draw` | Cada draw espera o anterior esvaziar a GPU: sem sobreposição entre draws. Sonda: 1,49 vs 0,52 ms em 256 draws (~3,8 µs/draw no clock da sonda; mais no clock mínimo) | Mantido. O modo 2 agora funciona (ver abaixo) |
| 2 | **Flush + invalidação dos caches de cor após cada draw** (`FLUSH_AND_INV_CB_META` + `CB_PIXEL_DATA`) | `radv_after_draw` | Os caches de cor/DCC são escritos de volta e invalidados entre draws do mesmo passe; blending e overdraw recarregam do L2. Copiado de um stream Samsung que faz isso **só após o draw de clear** | Novo knob `RADV_XCLIPSE_CBFLUSH=all\|meta\|off`, padrão `all` |
| 3 | **Binning fixo:** `PA_SC_BINNER_CNTL_0/1` = valores Samsung de um triângulo 64×64 (bins de 128×128, 2 estados de contexto e 1 persistente por bin) para qualquer render target | `radv_emit_binning_state` | Com vários MRTs de 64 bits (G-buffer) o bin ideal é menor; bins grandes demais transbordam e forçam passes extras do binner | Documentado, sem mudança: desligar binning já travou o 940 (P6.7) |
| 4 | NGG culling desligado no 940 (0013): sem descarte de triângulos no shader | `use_ngg_culling` | Mais trabalho do rasterizador em cenas densas (vegetação) | Mantido: culling consecutivo travava |
| 5 | Prefetch de shader via CP DMA desligado (0029) | `radv_emit_shader_prefetch` | Primeira wave de cada shader novo espera o I-cache | Mantido: era a causa do hang do RDR2 |
| 6 | Export de cor FP16 como 4×32 bits (0012/0013) | export PS | Dobra a banda de export em alvos RGBA16F | ABI do 940 (bit 23), igual ao driver Samsung. Não mexer |
| 7 | Após decodificar BCn: `CS_PARTIAL_FLUSH + WB_L2 + INV_L2 + INV_VCACHE` | `radv_emit_cache_flush` | Writeback e invalidação do L2 inteiro a cada lote de upload BCn | Inativo hoje (o Wrapper emula BCn). Anotado para quando o BCn nativo for usado |
| 8 | Preâmbulo com 624 registradores por submit | `radv_queue.c` | ~1,2 mil dwords por submit, ~40 submits/s: desprezível | Ok |

Conferidos e **sem** problema de desempenho:

- `VERTEX_REUSE_DEPTH`: a tabela do 940 grava 0, mas o valor do RADV (30) é emitido depois no preâmbulo;
- DCC e HTILE seguem a política do RADV (só DCC em MSAA fica desligado, por falta de FMASK);
- `PA_SC_NGG_MODE_CNTL` (valor Samsung);
- wave32 no NGG;
- PWS.

### Achado de correção (não é desempenho)

O bloco de binning fixo grava **três** registradores crus a partir de `0x028C44`. O terceiro é
`PA_SC_CONSERVATIVE_RASTERIZATION_CNTL` (`0x03e00000`), que o RADV também emite pelo cache de registradores
rastreados. A escrita crua não atualiza esse cache, então o valor do RADV pode não ser reemitido. Isso
afeta rasterização conservativa e as máscaras de AA. Registrado, sem alteração.

## O que o 0035 muda

1. **`RADV_XCLIPSE_CBFLUSH`** (env ou `debug.radv_xclipse_cbflush`), uma linha no log:
   `radv: Xclipse 940 CB flush after draw=...`.
   - `all`: padrão, igual a hoje;
   - `meta`: só depois dos draws internos do RADV (clear, blit, resolve), como o stream Samsung;
   - `off`: nunca, igual ao antigo `RADV_XCLIPSE_CBFLUSH_SKIP=1`, que continua valendo.
2. **Modo 2 de espera funciona com PWS.** `RADV_XCLIPSE_HANG_WA=2` pede um dreno VS/PS/CS antes de cada
   flush de cor/profundidade. Só o ramo antigo (`WAIT_REG_MEM`) o emitia; com PWS (padrão desde o 0027) o
   pedido era descartado. Esse defeito estava no perf1; sua relação causal com
   ERR_GFX_STATE continua OPEN, sem VkResult contemporâneo. Agora o dreno sai também
   antes do release PWS. O padrão continua no modo 1.

## Ordem de A/B sugerida (no jogo, um por vez, nas variáveis do container)

1. `RADV_XCLIPSE_CBFLUSH=meta`: menor risco; o Samsung faz assim.
2. `RADV_XCLIPSE_HANG_WA=2`: o modo 2 que o perf1 deveria ter sido.
3. Os dois juntos.

Parar ao primeiro erro gráfico. `RADV_XCLIPSE_PERF=1` mostra FPS e espera de GPU por thread
(logcat, tag `RADV_PERF`).
