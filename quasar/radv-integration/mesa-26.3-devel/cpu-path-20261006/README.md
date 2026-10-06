# 0034 — revisão do lado CPU do driver e correções

Aplicar depois de 0001–0032 + [0033](../adpf-hints-20261006/README.md). Pacote:
[perf3](../../../../packages/quasar940-adrenotools/perf3/README.md).
**BUILT / NOT DEVICE-TESTED.** Compilação incremental 106/106 sem avisos nos arquivos tocados.

## Escopo da revisão

Tudo o que o Quasar acrescentou ao RADV/Mesa (diff `e1f3f372` → 0001–0033) nos caminhos que rodam
muitas vezes por quadro:

- gravação de draw: `radv_before_draw` / `radv_after_draw` / emissão de estado;
- escrita de registradores: `__ac_cmdbuf_set_reg_seq`;
- submit e submit vazio do winsys;
- guards de sincronização: `ac_linux_drm.c`, `vk_drm_syncobj.c`;
- fila (`radv_queue.c`) e alocação de BO;
- knobs lidos em caminho quente.

Os dados de frequência vêm do recorder do `rdr2-lt2` (18 min de RDR2):

- ~39 submits por segundo, cerca de um por quadro;
- 42.328 esperas de materialização;
- 78.194 zero-submits;
- 0 imports e 0 exports pelo runtime `vk_drm_syncobj`.

## Corrigido no 0034

| # | Problema | Onde | Frequência | Correção |
| --- | --- | --- | --- | --- |
| 1 | **O present esperava a GPU terminar o quadro.** O guard de materialização usava `WAIT_FOR_SUBMIT` (espera a fence **sinalizar**) antes de exportar fences no submit vazio que o WSI do Wrapper faz a cada present. A thread que apresenta ficava parada até a GPU acabar, sem sobreposição CPU/GPU entre quadros. | `ac_drm_syncobj_wait_materialized` ← `radv_amdgpu_cs_submit_zero` | 1–2 por quadro | Espera a fence **existir** (`WAIT_FOR_SUBMIT \| WAIT_AVAILABLE`, pelo ioctl de timeline com ponto 0), que é o que a proteção contra o hard-lock do sgpu exige. Timeout (5 s) e recusa do export mantidos; kernel sem suporte cai uma vez no caminho antigo. Evidência: A/B nativo ~790 ms → 0,2–0,3 ms; o lt2 usou esse guard por 18 min de RDR2 (42 mil exports, 0 timeouts, 0 erros de GPU) |
| 2 | **Log desligado custava em todo draw.** `RADV_LOGI` era uma chamada variádica comum: com o log no padrão (0), `[DRAW]` avaliava ~30 argumentos (promoções de float, leitura de imagem/viewport) e fazia a chamada em cada draw da thread de render. Idem `[EMIT_CS]`, `[P65_DIAG]`, `[ALLOC_MEM]` | `radv_logcat.h` | cada draw/dispatch | O macro checa o nível antes de avaliar os argumentos |
| 3 | **Disputa de cache no teste do nível de log.** `ac_xclipse_log_level()` incrementava um contador global compartilhado em toda checagem, escrito por todas as threads | `radv_log_helper.c` | cada checagem | Contador por thread (`__thread`) |
| 4 | **Disputa de cache em toda escrita de registrador remapeada.** O mapa MGFX2 está ativo no 940, e `ac_titan_regmap_hits++` era escrito por toda thread que grava command buffer, na mesma linha de cache de `ac_titan_regmap_active/level`, lidas em toda escrita. Ninguém lia o contador | `ac_titan_regmap.h` | várias por draw | Contador removido |

O item 1 é o único com efeito potencialmente grande no FPS: devolve à CPU a chance de preparar o quadro
seguinte enquanto a GPU desenha. Os itens 2–4 cortam trabalho desperdiçado na thread de render e
contenção entre núcleos; ganho menor, mas sem risco funcional.

## Revisado e mantido

- **Knobs** (`getenv`/propriedade): todos cacheados em `static` na primeira chamada. Ok.
- **Espera de idle antes de liberar preâmbulo (0028):** só quando os rings crescem (raro). Ok.
- **Import de sync file com `sync_wait` de até 3 s** (`vk_drm_syncobj_import_sync_file`, proteção do 920) e
  **export com espera de sinal** no runtime: 0 chamadas no RDR2 sob o Wrapper. Não mexido; anotado para
  outros apps.
- **Contadores atômicos por alocação de BO e cache de IB com mutex:** ~10 alocações/s no RDR2. Irrelevante.
- **Cache de leitura MMIO:** só na criação do device. Ok.

## Achados de GPU vistos na revisão (não mudados aqui)

Não são custo de CPU, mas aparecem no mesmo caminho de draw e serializam a GPU:

- **Flush + invalidação do cache de cor após cada draw** (`FLUSH_AND_INV_CB_META` e
  `FLUSH_AND_INV_CB_PIXEL_DATA`, em `radv_after_draw`). Foi posto no bring-up ("conservador até modelar a
  fronteira do meta-draw"). Já existe o knob de A/B: `RADV_XCLIPSE_CBFLUSH_SKIP=1`.
- **Dreno VS/PS após cada draw** (0023 modo 1). O modo 2 não funciona com PWS: ver a seção 4.2b do
  [RESULTS do perf1](../../../../data/devices/SM-S926B/2026-10-05-rdr2-benchmark-geom8-perf1-30/RESULTS.md).

Os dois são candidatos a teste de GPU separado. Não foram alterados porque mexem em correção, não só em
custo.
