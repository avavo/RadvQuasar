# 0037 — revisão da parte de memória do driver

Aplicar depois de 0001–0032 + 0033–0036. Pacote: [perf6](../../../../packages/quasar940-adrenotools/perf6/README.md).
**BUILT / NOT DEVICE-TESTED.** A pasta do cache foi verificada no aparelho só por listagem, sem rodar nada.

## Escopo

Heaps e orçamento anunciados; tipos de memória; criação, importação e mapeamento de BOs (MTYPE); listas de
BO por submit; caches de BO/IB; guard de memória (MEMGUARD); cache de shader em disco. O 940 não tem VRAM:
tudo é RAM do sistema (GTT), anunciada como `DEVICE_LOCAL` (0014), e o kernel sgpu fixa (popula) todas as
páginas na alocação. No lt2 isso foram 4,37 GB.

## Achados

| # | Achado | Efeito | Ação no 0037 |
| --- | --- | --- | --- |
| 1 | **O cache de shader em disco era apagado a cada abertura.** No Android o upstream não tem cache; o Quasar o põe em `$TMPDIR`, que no Winlator é `imagefs/usr/tmp`. No aparelho (Winlator vanilla), `.X11-unix`, `.sound` e `.sysvshm` foram recriados às 14:45:24, no instante da abertura, e o `mesa_shader_cache` só tinha arquivos a partir de 14:46 (3.741 arquivos, 19 MB). O `usr/tmp` é refeito a cada início do container | Todo pipeline e todo shader interno do driver (`radv_builtin_shaders`: clears, blits, decoders BCn) recompilavam em toda abertura, no carregamento e em travadas durante o jogo | Ordem nova: `MESA_SHADER_CACHE_DIR` > `$XDG_CACHE_HOME` > **`$HOME/.cache`** (`imagefs/home/<usuário>/.cache`, onde o DXVK já guarda o cache dele) > `$TMPDIR`. Uma linha no log: `radv: Xclipse shader cache dir=...` |
| 2 | **Recusas do MEMGUARD invisíveis.** Para não travar o kernel, o driver recusa alocações ≥ 2 MB quando a memória de GPU **do sistema todo** passaria de 8 GB. A recusa chega ao jogo como `VK_ERROR_OUT_OF_DEVICE_MEMORY`, sem mexer em contador de GPU; o RDR2 mostra `ERR_GFX_STATE`. O aviso só saía com log nível 2 | Um `ERR_GFX_STATE` por memória ficava indistinguível de problema de GPU, que é o perfil do erro do perf1 | Recusa sempre no log do launcher: `radv: Xclipse MEMGUARD refused ...` (primeiras 8, depois 1 a cada 64) |
| 3 | **Wrapper com `maxDeviceMemory` acima de 8192** (o 12288 testado em 06/10) anuncia ao jogo um heap maior que o limite do MEMGUARD (8 GB no sistema todo) | O jogo dimensiona o streaming para 12 GiB e recebe recusas antes disso | Recomendação: `maxDeviceMemory` ≤ 8192 (ou 0, padrão do driver) |
| 4 | Orçamento (`VK_EXT_memory_budget`) limitado pela `MemAvailable` real, lida de `/proc/meminfo` com cache de 500 ms | Correto: o jogo vê a RAM livre de verdade | Mantido |
| 5 | Alocações do app sem export/import usam BOs sempre residentes (`VM_ALWAYS_VALID`); imports são marcados residentes no 940 | Listas de BO por submit pequenas | Mantido |
| 6 | MTYPE dos mapeamentos: padrão "PAL" (sem MTYPE explícito, como o driver Samsung) | Igual ao vendor | Mantido; `RADV_XCLIPSE_MTYPE` existe para A/B |
| 7 | Cache de IB: BOs de command buffer reaproveitados em vez de desmapeados e remapeados (cada bind/unbind de GART custa um flush de TLB) | Bom | Mantido |
| 8 | MEMGUARD lê `mem_info_gtt_used` do sysfs a cada alocação ≥ 2 MB (~10 alocações/s no RDR2) | Custo de CPU pequeno | Mantido |
| 9 | Páginas fixadas na alocação (sgpu), sem paginação sob demanda da GPU | Comportamento do kernel; o driver não controla | — |

## O que o 0037 não faz

Não muda tamanho de heap, orçamento, limite do MEMGUARD (8 GB, proteção contra travamento do kernel), tipos de
memória nem MTYPE. Só muda onde o cache de shader mora e torna a recusa de memória visível.

## Primeira abertura com o perf6

O cache novo começa vazio em `$HOME/.cache/mesa_shader_cache`, então a primeira abertura compila tudo. A partir da
segunda, os pipelines e shaders internos já compilados são reaproveitados. O cache antigo em `usr/tmp` não serve:
ele seria apagado de qualquer jeito.
