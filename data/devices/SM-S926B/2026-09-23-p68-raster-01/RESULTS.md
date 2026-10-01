# P6.8 — auditoria da variabilidade do rasterizador (2026-09-23)

> **Correção (P6.9c, 2026-09-27, SM-S721B):** os dwords de contexto
> `0xdd..0xe3` que o decoder desta sessão rotulou `PA_SC_CLIPRECT_*_EXT` e
> `UNNAMED` são, no 940, o bloco exclusivo Samsung `CVC_*`
> (`gc_10_4_0_offset_m2.h`). `analysis/writes-physical.tsv` já mostrava o
> stock zerando os sete e escrevendo `CVC_CNTL=0x81000000` por draw, e o
> Quasar sem escrever nenhum — é a causa da variabilidade, provada em
> [P6.9c](../../SM-S721B/2026-09-27-p69c-01/RESULTS.md). Além disso, os
> pacotes `0x6A`/`0x9B` do stock são pares (offset, valor), não runs (P7.0).
> As conclusões abaixo são o registro desta sessão.

**Resultado: P6.8 AINDA NÃO É PASS-A NEM PASS-B.** A investigação isolou
diferenças reais, rejeitou três candidatos por A/B e reproduziu a
variabilidade com o **mesmo CB reenviado no mesmo processo/contexto**, mas não
demonstrou uma causa causal nem observou todo o estado interno/metadata do
hardware. Não há fix novo no ICD. Nada foi promovido por aproximação.

## Identidade e método

- SM-S926B / Xclipse 940 / Android 16 / sem root; ADB `RQCWC05E23D`.
- ICD P6.7 `icd_fbflush.so`, SHA-256
  `1798539d5e1ff09d0dc1d11d9e8ede497f5fe44ffaf0c854ad6cf7ea8f3a2d45`.
- Harness original `gfx/vktri-dump-p66`, SHA-256
  `87bc1ca6cd6d918d95715efd7c07beae47a70cea0078b2d5c5c9fd558d2cb65b`.
- Harness de repetição `gfx/vktri-p68v2` (fonte
  `quasar/tools/vk-triangle-offscreen.c`), SHA-256
  `4bdf4ec1dbe8946eb833a08ac430e089799b97f3e87f0b338c630fc46c7cf4d8`.
- Interposer final de observação (não mutante), SHA-256
  `1a674c9ed8a2d758e25cee2f501eae87f3399df2e02b915bfcc641054f344c37`.
- Shaders `gfx/triangle.vert.spv`/`triangle.frag.spv`, alvo RGBA8 linear
  64×64, `QUASAR_QUERY_PROBE=1 QUASAR_LINEAR_IMAGE=1`.
- Todas as tabelas se referem a `VK_QUERY_TYPE_PIPELINE_STATISTICS` e à
  leitura da imagem **e** cópia para buffer após `vkQueueWaitIdle`. Em todos
  os runs completados: `copy_mismatch=0`, `guard_violations=0` e
  `command_status_word=0x12345678`.

Comando de processo novo (executar 10 vezes, alternando `system` e
`./icd_fbflush.so`):

```sh
cd /data/local/tmp/quasar-p65-20260923
QUASAR_QUERY_PROBE=1 QUASAR_LINEAR_IMAGE=1 QUASAR_ROW_MAP=1 \
  ./gfx/vktri-dump-p66 system gfx/triangle.vert.spv gfx/triangle.frag.spv
QUASAR_QUERY_PROBE=1 QUASAR_LINEAR_IMAGE=1 QUASAR_ROW_MAP=1 \
  ./gfx/vktri-dump-p66 ./icd_fbflush.so gfx/triangle.vert.spv gfx/triangle.frag.spv
```

## Baseline congelado: 10 processos novos cada

`red/black/wrong` são contagens do buffer de leitura com RGBA exato; zero
no RGB com alpha incorreto **não** conta como pixel preto. Logs individuais
com `QUASAR_ROW_MAP` em `raw/{stock,quasar}-fresh-XX.log`.

| Run | Stock `fs; red/black/wrong` | Quasar `fs; red/black/wrong` |
| --- | --- | --- |
| 01 | 1152; 1152/2944/0 | 206; 752/2160/1312 |
| 02 | 1152; 1152/2944/0 | 312; 1152/2944/0 |
| 03 | 1152; 1152/2944/0 | 186; 688/1584/2000 |
| 04 | 1152; 1152/2944/0 | 186; 688/1584/2000 |
| 05 | 1152; 1152/2944/0 | 186; 688/1584/2000 |
| 06 | 1152; 1152/2944/0 | 186; 688/1584/2000 |
| 07 | 1152; 1152/2944/0 | 186; 688/1584/2000 |
| 08 | 1152; 1152/2944/0 | 206; 752/2160/1312 |
| 09 | 1152; 1152/2944/0 | 206; 752/2160/1312 |
| 10 | 1152; 1152/2944/0 | 186; 688/1584/2000 |

Stock determinístico 10/10. Quasar **1/10 imagem perfeita**, mas nesse run
`fs=312`, não 1152. O contador stock e o contador Quasar não são
intercambiáveis como meta numérica sem provar a mesma semântica de contagem;
o critério textual estrito de P6.8 (`1152/10` também no Quasar) não foi
atingido. Outra série de 10 processos com captura (`raw/cap/`) registrou
Quasar `312,186,206,186,206,206,312,186,0,312`; confirma que uma imagem
perfeita pode ocorrer com os **mesmos** IBs dos runs ruins, não que o
resultado tenha estabilizado. A distribuição não deve ser suavizada.

O corte espacial de `fs=186` difere do de `206` a partir da linha 40;
`copy_mismatch=0` em ambos. Imagens PNG convertidas dos bytes RGBA brutos:
`analysis/stock-final.png`, `analysis/quasar-fresh-fail.png` e
`analysis/quasar-reused-fail.png`; bytes originais em `raw/repeat-v2/`.

## Captura temporal: stock × Quasar

O interposer foi ampliado para guardar `ctx_id`, limites/flags dos chunks
DRM CS e payload inicial dos chunks não-IB. A análise percorre os IBs
submetidos **e** o preâmbulo indireto Quasar de 1232 dwords que o IB de 24
dwords aponta em `0xffff800100001000` (capturado no CPU unmap pré-submit).
Sem esse preâmbulo, seria incorreto chamar os dois IBs diretos de sequência
completa. Fontes: `raw/cap/`, `raw/bos/`, `analysis/timeline.tsv`,
`analysis/writes-physical.tsv`, `analysis/ib-hashes.tsv`.

| Evento | Samsung stock | Quasar P6.7 | Estado |
| --- | --- | --- | --- |
| Submissões DRM CS | 2; `ctx=1`, 4 chunks e depois 5 | 1; `ctx=1`, 5 chunks | EXPECTED DIFFERENCE estrutural; efeito causal não provado |
| IBs GFX diretos | 824+104 DW; depois 128+232+1024 DW | 24+672 DW | EXPECTED DIFFERENCE estrutural |
| Preâmbulo/contexto | IBs stock com flags `0x40` nos primeiros IBs de cada CS | IB 24 DW encadeia preâmbulo indireto 1232 DW; flags `0x0` | SUSPECT testado: flag `0x40` rejeitada por A/B |
| Binning/shader setup | primeiro draw em `0004:0x1ae`; segundo em `0004:0x386` | primeiro em `0001:0x184`; segundo em `0001:0x225` | EXPECTED DIFFERENCE; ambos têm dois draws |
| Pós-draw | `EVENT_WRITE`; `RELEASE_MEM` em `0x397`/`0x39f`; `ACQUIRE_MEM` em `0x3a7` | `DMA_DATA`; eventos `0x22f`/`0x231`/`0x233`; `RELEASE_MEM` em `0x237` | SUSPECT testado; par stock acrescentado sem fix |
| Espera/cópia | `ACQUIRE_MEM` e dispatches/cópia posteriores | `RELEASE_MEM` em `0x261`, `WAIT_REG_MEM` em `0x269`; `DISPATCH_DIRECT` em `0x277`; `RELEASE_MEM`/wait em `0x28c`/`0x294` | QUIRK; ordenação não é byte-equivalente |
| Chunk de fence/syncobj | stock: chunk ID 9; Quasar: IDs 2 e 9 | Quasar contém fence explícita adicional | DIFFERENT; sem A/B isolado |

O stock usa `RELEASE_MEM` `0x80000514,0x00010000,...` seguido de
`ACQUIRE_MEM` `0x00002800,0xffffffff,0x000000ff,...,0x80000000,0x000003a0`
após o segundo draw. O Quasar tem `RELEASE_MEM` `0x00000528,0x23000000,...`
e posteriormente outro release+`WAIT_REG_MEM`. Os payloads, tipo de evento,
destino, política e posição **não** são equivalentes só porque ambos
contêm pacotes de sincronização. O A/B abaixo acrescentou o par
address-free stock *sem apagar* os comandos Quasar existentes; isso testa
a hipótese de falta daquele par, **não** prova equivalência global das
sequências.

## Repetibilidade da sequência inteira observável

- Nos 10 processos capturados em `raw/cap/`, os **dois IBs diretos** Quasar
  tinham, respectivamente, 24 e 672 dwords e SHA-256 constantes; o mesmo
  vale para cada um dos cinco IBs stock. `analysis/ib-hashes.tsv` lista os
  hashes LE de todos os dwords de `stock-01`, `quasar-01`, `quasar-02`.
- Em `raw/bos/q-01`…`q-10`, preâmbulo indireto de 4928 bytes com o **mesmo**
  SHA-256 `ab8267056271757d…` em 10/10, inclusive `q-02 fs=206` e
  `q-03 fs=186`. Os 13 artefatos BO capturados antes de cada submissão são
  byte-idênticos nesses 10 runs; só dois BOs capturados *após* a submissão
  diferem (saída). Manifestos completos em `analysis/bo-hashes.tsv` e
  `analysis/bo-equivalence.tsv`.
- `ctx=1`, chunk count/tipos/flags e dwords dos IBs foram iguais entre os
  runs Quasar `206` e `186` no mesmo lote; endereços CPU/ponteiros no chunk
  de BO-list não são estáveis e foram tratados como metadata, não comandos.
- **Prova mais forte:** `raw/reusecap/q.log` reenvia o *mesmo* CB dez vezes
  no **mesmo processo, VkDevice e contexto DRM**. Cada submissão contém os
  mesmos IBs 24/672 DW (hashes idênticos nos 20 arquivos); a distribuição
  exata é `fs=206,206,186,206,186,206,206,186,206,186` e
  `red=752,752,704,752,704,752,752,704,752,704`. Chunk count/tipos,
  endereço de BO-list e `ctx_id=1` permanecem constantes dentro desse
  processo. Isso exclui diferença de bytes *dos IBs capturados* como
  explicação necessária da variabilidade, mas **não** exclui estado
  implícito do kernel, metadata de tile/bin, cache ou firmware.

O conteúdo de BOs da GPU pode mudar após o snapshot; o interposer não
captura comandos implícitos que o kernel acrescente nem registradores
internos do rasterizador. Por isso **não** afirmamos que a sequência
efetivamente executada no silício seja matematicamente idêntica.

## Matriz de vida útil (harness P6.8 corrigido)

`QUASAR_REPEAT_COUNT=10`; `QUASAR_REPEAT_NEW_CB=1` só na coluna CB novo.
O flag Vulkan `ONE_TIME_SUBMIT` é preservado para processo novo/CB novo;
só o CB realmente reenviado usa flag 0. As primeiras capturas
`raw/repeat/` usaram flag 0 também para CB novo e são **diagnóstico
confundido**, não entram nesta conclusão. Dados corrigidos em
`raw/repeat-v2/`, incluindo imagem/cópia por run.

| Cenário (10 draws) | `fs_invocations` por run | Pixels vermelhos por run | PASS imagem |
| --- | --- | --- | --- |
| Stock, mesmo CB/processo | 1152,1152,1152,1152,1152,1152,1152,1152,1152,1152 | 1152,1152,1152,1152,1152,1152,1152,1152,1152,1152 | 10/10 |
| Stock, CB novo/mesmo processo | 1152,1152,1152,1152,1152,1152,1152,1152,1152,1152 | 1152,1152,1152,1152,1152,1152,1152,1152,1152,1152 | 10/10 |
| Quasar, mesmo CB/processo | 206,206,206,206,206,206,206,206,206,186 | 752,752,752,752,752,752,752,752,752,704 | 0/10 |
| Quasar, CB novo/mesmo processo | 206,206,206,186,186,186,206,186,206,186 | 752,752,752,704,704,704,752,704,752,704 | 0/10 |
| Stock, processo novo (original) | 1152,1152,1152,1152,1152,1152,1152,1152,1152,1152 | 1152,1152,1152,1152,1152,1152,1152,1152,1152,1152 | 10/10 |
| Quasar, processo novo (original) | 206,312,186,186,186,186,186,206,206,186 | 752,1152,688,688,688,688,688,752,752,688 | 1/10 |

Uma segunda série fresh com o harness corrigido também está em
`raw/repeat-v2/{stock,quasar}-fresh-XX.log`: stock 10/10, Quasar 0/10;
nenhum run é substituído por média. **Contexto Vulkan recriado dentro do
mesmo processo** ainda não foi isolado: fresh-process recria contexto *e*
processo simultaneamente. Portanto a hipótese de contexto residual está
**ANALYZED, NÃO FECHADA**.

## Registradores físicos antes do draw final

`analysis/draw-state-comparison.tsv` acumula writes do preâmbulo Quasar
indireto e de todos os IBs stock; `ac_titan_kmap.h` é invertido para mapear
offset físico MGFX2 → nome lógico. Nomes conflitantes GFX10/GFX12 são
resolvidos a favor da definição mais antiga; a **coluna física e o valor
bruto são a autoridade**, não o rótulo.

| Registro | Físico (byte) | Stock | Quasar | Classificação |
| --- | --- | --- | --- | --- |
| `PA_SC_RASTER_CONFIG`/`_1` | `0x028350`/`0x028354` | `0`/`0` | `0`/`0` | IDENTICAL após preâmbulo |
| `PA_SC_AA_CONFIG` | `0x028be0` | `0x30000000` | `0x30000000` | IDENTICAL |
| `PA_SC_MODE_CNTL_0` | `0x028c40` | `0x00000002` | `0x00000002` | IDENTICAL |
| `PA_SC_MODE_CNTL_1` | `0x028a4c` | `0x760201bc` | `0x760201bc` | IDENTICAL |
| `PA_CL_CLIP_CNTL` | `0x028814` | `0x01080000` | `0x01080000` | IDENTICAL |
| Screen/window/generic/vport0 scissors | `0x028030`/`0x028204`/`0x028240`/`0x028250` (TL) | TL/BR iguais | TL/BR iguais | IDENTICAL; genérico vem do preâmbulo Quasar |
| `PA_CL_VPORT_XSCALE/XOFFSET/YSCALE/YOFFSET` | `0x028444`…`0x028450` | `0x42000000` cada | `0x42000000` cada | IDENTICAL (32.0) |
| `PA_SC_BINNER_CNTL_0` | `0x028c44` | `0x19ffed20` | `0x19ffed20` | IDENTICAL; 1 bin 128×128 para 64×64 |
| `VGT_SHADER_STAGES_EN` final | `0x028a98` | `0x06412010` | `0x00412010` | SUSPECT, mas A/B de um valor trava |
| Guard-band clip V/H | `0x028434`/`0x02843c` | `0x447fc000` | `0x44800000` | EXPECTED DIFFERENCE pequena; A/B rejeitado |

`PA_SC_RASTER_CONFIG`, generic scissor e screen-scissor TL **pareciam
ausentes** se se lessem apenas os 672 DW de draw Quasar; estão presentes no
preâmbulo indireto. Nenhum A/B viewport/scissor foi feito porque o estado
físico observado antes do draw é igual nos campos relevantes. Scissor BR é
`0x00400040` nos três casos ativos (64×64); viewport X/Y scale+offset 32.0,
Z scale 1.0/offset 0.0. Isso descarta diferença *observada* de viewport e
scissor, não prova identidade do estado interno do clipper.

VS shader, buffers de entrada e primitive topology são iguais entre os
runs Quasar com 186/206 e `ia_vertices=3`, `vs_invocations=3`,
`clip_primitives=1` em ambos. **O valor das posições exportadas pela VS não
foi capturado diretamente**; igualdade de input/código/contadores não é
prova de igualdade física do primitive antes do rasterizer. Metadata de
bin/tile e context roll interno também não foi observada.

## A/B controlado: 10/10 ou rejeição

Cada célula é a distribuição exata de `fs_invocations` em 10 processos
novos; `A1 → B1 → A2 → B2` usa o mesmo ICD e harness original, mesmo
interposer, mudando só a variável indicada. Logs, row maps, IBs e eventos
em `raw/ab/` (`EMIT_MEM_SYNC`), `raw/gb/` (guard-band) e `raw/sync/`
(par stock). Os binários diagnósticos exatos ficam em
`raw/diagnostic-binaries/`; **não** fazem parte do driver versionado.

| Hipótese/variável B | A1 | B1 | A2 | B2 | Classificação |
| --- | --- | --- | --- | --- | --- |
| Primeiro IB com `AMDGPU_IB_FLAG_EMIT_MEM_SYNC=0x40` | 206,206,206,206,206,206,206,186,186,186 | 206,186,206,206,206,186,206,186,186,186 | 186,186,186,186,186,186,206,186,206,206 | 206,206,186,186,186,186,186,186,206,206 | REJECTED: 0/20 imagens corretas em B, variabilidade persiste |
| Guard-band clip V/H igual ao stock | 186,206,206,206,206,312,206,206,206,206 | 206,206,186,206,206,206,206,206,186,206 | 206,206,206,206,206,206,206,206,186,206 | 206,206,206,206,186,206,206,186,186,186 | REJECTED: B 0/20; A1 teve 1 PASS casual |
| Inserir par stock `RELEASE_MEM`+`ACQUIRE_MEM` após draw | 206,206,186,206,206,206,206,206,186,206 | 186,206,186,186,206,206,206,186,186,206 | 206,186,186,186,206,206,206,206,186,206 | 206,206,186,186,206,186,186,206,186,206 | REJECTED: B 0/20; `copy_mismatch=0` |

Em B do teste de sincronização, os 10/10 eventos `ab_stock_sync` constam
em cada lote, e os 16 dwords inseridos são visíveis nos IBs; não foi um
knob inerte. Em B do teste de flag, o header do IB mostra `flags=0x40`.
Resultado `wrong_pixels>0` em todos os B; guards/copy continuaram zero.

Teste de **um run** `VGT_SHADER_STAGES_EN=0x06412010` no draw final Quasar:
`vkQueueSubmit=VK_SUCCESS`, processo bloqueou em `vkQueueWaitIdle` >35 s,
foi morto somente esse PID (`kill -9 8409`), e stock e Quasar baseline
foram reexecutados imediatamente depois (stock PASS, Quasar voltou ao
resultado variável). `raw/stage/` guarda log e IB alterado. **UNSAFE / NÃO
PROMOVIDO / NÃO REPETIR 10×**. Isolar somente os bits de primitive-gen sem
adaptar o restante da pipeline não é um A/B válido para correção causal.

## Snapshot BPMD do kernel (pós-draw, sanitizado)

A API `SGPU_INFO_BPMD_TO_FD` retornou `-EINVAL` no modo FD, mas o fallback
`sgpu_query_dump_bpmd` em userptr funcionou: 772168 bytes por snapshot,
libdrm 3.42, um controle stock e dez runs Quasar. Distribuição Quasar
exata com esta instrumentação: `fs=312,206,312,186,186,206,206,186,312,312`;
stock `fs=1152`, imagem perfeita. Os logs estão em `raw/bpmd-logs/`.

O formato está definido pelo kernel Samsung em `sgpu_bpmd_layout*.h`.
Os dumps brutos incluem pacotes BO, ring memory e informação de VA/task
potencialmente de outros processos: **não foram versionados**. O script
`quasar/scripts/analyze-p68-bpmd.py` extraiu somente contagem/tamanho dos
tipos de pacotes e o primeiro snapshot de 107 registradores MMIO globais,
sem payload BO/ring/VA. Resultados em `analysis/bpmd-summary.tsv`,
`bpmd-packets-sanitized.tsv` e `bpmd-registers-sanitized.tsv`.

Os registradores MMIO pós-draw não dão uma assinatura causal simples.
Exemplo: `CP_CNTX_STAT=0x10200000` tanto em `q-02` (`fs=206`, falha)
quanto em `q-10` (`fs=312`, imagem correta); `RLC_GPM_STAT=0x00140037`
tanto em `q-02` (falha) quanto em `q-03` (imagem correta).
`CP_RB0_WPTR` avança entre runs como esperado. Esses snapshots **não**
contêm primitive export nem metadata interna da fronteira de rasterização,
e foram tirados só depois de `vkQueueWaitIdle`; não provam identidade
pré-draw. A maior frequência de imagens corretas neste lote (4/10) não é
um fix nem deve ser usada como timing hack.

## Regressão e classificação final

- Nenhum código do ICD, `radv_xclipse_ctx_init_940[]` ou workaround P6.3/P6.5/
  P6.6/P6.7 foi alterado. Stock: 10/10 fresh, 10/10 CB novo, 10/10 CB
  reutilizado; todas as imagens com 1152 vermelhos/2944 pretos/0 errados.
- Quasar: `copy_mismatch=0`, `guard_violations=0` em todos os runs completos;
  color export e image→buffer continuam corretos **para os pixels
  produzidos**. Não equivale a triângulo funcional determinístico.
- Matriz P5.2 executada contra o **ICD de compute P5.2 original**:
  `pass=9 unsupported=3 fail=0`, incluindo o controle ACO. O ICD gráfico
  P6.7 não emitiu os marcadores `program_installed` esperados pelo script:
  houve `pass=1 unsupported=0 fail=11` no **classificador**, embora um
  dispatch direto `add1_64` tenha retornado `wrong=0 guard_violations=0`
  e `vk_compute_matrix=PASS`. Portanto a compatibilidade de instrumentação
  P5.2 no ICD gráfico atual **não está provada**; não declarar 11/11 nele.
- `same CB` com IBs 24/672 byte-idênticos e resultados diferentes:
  **PROVEN no aparelho**. `stock` determinístico nas condições medidas:
  **PROVEN**. Ausência de diferença observável nos principais PA_SC,
  viewport/scissor e preâmbulo entre runs Quasar 186/206:
  **PROVEN no limite da captura**. Flag mem-sync, guard-band e par stock
  como fixes isolados: **REJECTED**. Contexto novo no mesmo processo,
  primitive export real, metadata/tile internos e comandos implícitos do
  kernel: **NOT TESTED / NOT REACHABLE com esta instrumentação**.
- Causa raiz: **ANALYZED, NOT PROVEN**. P6.8 não recebe PASS-B, pois as
  superfícies internas acima e o contexto independente ainda não foram
  isolados. P7 recebe o bloqueio conhecido, sem workaround especulativo.

Nenhum `sleep`, `busy wait` ou timing hack foi adicionado. A única alteração
mantida em código é instrumentação de captura read-only e harness de
repetição/captura RGBA; knobs de A/B foram retirados da fonte final.

## Reproduzir análises e próximos experimentos

```powershell
$py = 'C:\Users\usuario\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe'
& $py quasar\scripts\analyze-p68-ib.py `
  data\devices\SM-S926B\2026-09-23-p68-raster-01\raw\cap `
  quasar\build-gfx-naming-20260922\src\amd\common\amdgfxregs.h `
  radv-xclipse\src\amd\common\ac_titan_kmap.h `
  data\devices\SM-S926B\2026-09-23-p68-raster-01\raw\bos `
  data\devices\SM-S926B\2026-09-23-p68-raster-01\analysis
```

`amdgfxregs.h` é produto de build Mesa local (não versionado); para
reprodução em outra máquina, gerar esse header do mesmo Mesa
`e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35`. Os TSVs e PNGs
resultantes já estão preservados neste diretório.

Próximo passo útil, sem presumir um “register mágico”: instrumentar snapshot
de contexto/BO e metadata imediatamente antes de **cada** reenvio do mesmo
CB, isolar criação de `VkDevice`/contexto no mesmo processo, e capturar
primitive export/PA input ou uma contraprova equivalente. Só então um A/B
de diferença estrutural restante pode aspirar a `PROVEN`.
