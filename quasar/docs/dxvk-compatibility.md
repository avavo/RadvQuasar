# DXVK and VKD3D compatibility — historical matrix and current probe

## Current capability evidence (13 December 2026)

On the exact v0.4.9M library, the recorded minimum capability gates passed
for DXVK 3.2.1 and VKD3D-Proton 3.2 with Quasar RADV selected by
`QUASAR_BCN=1` and `QUASAR_RAM=1`. The default BCnShim route failed those
gates because its wrapper exposes lower limits and fewer required extensions.
These probes only query capabilities and queues; they do not execute DXVK,
VKD3D, a game, CTS or the presentation path. See the
[device record](../../data/devices/SM-S926B/2026-12-13-dxvk-vkd3d-compatibility/README.md).

The matrices below describe earlier source profiles. Their PASS/FAIL results
remain tied to the recorded binary and are not current certification.

The October [Quasar parity package](../radv-integration/magellan-quasar4-parity/README.md)
exposed BC1–BC7, protected memory and additional extensions. Its synthetic
checks did not establish general DXVK/VKD3D compatibility or game materials.

## Historical snapshot: 4 October 2026

This matrix covers consolidated changes 0001–0022, the v0.2.3/visual5 package
and the v0.2.5-geom2 test package. Earlier narratives and matrices from the
P7.2 audit remain in the [archive](../../archive/documentation/module/dxvk-compatibility-through-2026-10-02.md);
they predate fixes0020/0022. Neither set of historical reports describes the
current Mesa 27 source profile.

## Separar os caminhos

ICD nativo, RADV+ACO, backend próprio compute e Wrapper têm capacidades e
contratos distintos. O Wrapper pode fornecer apresentação/BCn que o ICD
nativo não fornece diretamente. Versão de DXVK/feature anunciada não prova
execução correta de todos os shaders ou estabilidade do jogo.

| Área | Estado delimitado |
| --- | --- |
| Texturas/RT/depth/blending/MSAA/draws | Subconjunto Level1 funcional; [210/220 stock](graphics-evidence.md), não todos os formatos/combinações |
| Robust/null buffers, offsets dinâmicos, array SSBO não uniforme | Casos ACO da [auditoria P7.2](../../data/devices/SM-S926B/2026-10-01-p72-dxvk-audit-01/RESULTS.md) passaram |
| Robust/null image/texel em wave32 | Casos anteriores FAIL corrigidos por [VOPD0020](../../data/devices/SM-S926B/2026-10-02-vopd-fix-09/RESULTS.md) |
| Vertex prolog/GPL/dynamic input | Casos nativos específicos corrigidos por [0022](../../data/devices/SM-S926B/2026-10-02-vertex-prolog-11/RESULTS.md); não valida todo GPL/EDS |
| Descriptor buffers/imports | Cobertura do [probe0018](../../data/devices/SM-S926B/2026-10-01-gta-import-va32-03/RESULTS.md), não prova completa de descriptor indexing/update-after-bind |
| Transform feedback, DrawAuto, queries de XFB/estatística/primitives generated | Com o [0025](../radv-integration/mesa-26.3-devel/geometry-ngg-only-20261004/README.md): xfb, xfb_resume, gs_xfb, draw_auto, pipestats e primgen PASS; antes FAIL (VGT legado inexistente, BO de GDS falhava no submit) |
| GS/tessellation/geometry streams | Com o geom2: dez sondas PASS; dois streams em wave32 e tess + GS instanciado grande corrigidos por alinhamento LDS. [Resultados](../../data/devices/SM-S926B/2026-10-04-geometry-0025-closure-16/RESULTS.md) |
| WSI Android nativo/BCn completo | Sem aprovação geral; caminhos Wrapper são distintos |
| BCn sob o Wrapper do Winlator (DXVK 2.x) | BC1–BC3 nativos e idênticos ao stock com o 0024 (ID Samsung sob o Wrapper); BC4–BC7 seguem emulados pela camada do launcher, com o mesmo defeito de copy2 do stock |
| synchronization2/timeline/BDA/atomics gerais | Não promovidos a PASS por testes que não os exercitam |
| Estabilidade/FPS/CTS globais | OPEN |

## 0.2.5 / geom2 — alcance da validação

Sondas DXVK **9/9**, geometria **10/10**, regressão **220/220 contra Quasar
0019**. `primgen` usa gabarito nativo (Samsung SKIP); não são dez controles
stock positivos. Dois streams e tess+GS grande passam em wave32, com 20/20
repetições cada; corrigido o alinhamento da leitura de contagens em LDS.

Wave32 de geometria muda o caminho compartilhado dos desenhos; a ausência
de diferenças nas 220 imagens é evidência delimitada, não garantia para
DXVK 2.x ou outros jogos. **Jogos e FPS no S926B NOT TESTED nesta sessão.** Mesh/task,
DX12 e Vulkan gerais não foram validados. `RADV_XCLIPSE_GE_WAVE64=1` é
diagnóstico: pode restaurar o hang do GS comum, não é fallback recomendado.

Vulkan 1.4.363 medido no ICD e Wrapper. Contrato de 227 extensões OPEN:
223 no ICD, 209 no Wrapper Ludashi; versão anunciada não prova conformidade CTS.
RDR2/geom1 e geom2: relato externo em outro aparelho, `ERR_GFX_STATE` em
Vulkan nativo. Geom2 rodou por mais tempo, mas também falhou: **FAIL relatado,
causa OPEN**, sem log causal. Não é um teste positivo de DX12/Vulkan.
[Revisão estática do caminho GFX](../../docs/investigations/rdr2-vulkan/README.md),
sem dependência de logs externos; teste local posterior.

## Cuphead 0.2.3 — resolvido

A camada BCn (`VK_LAYER_BCN_BCnLayer`) e o Wrapper dos launchers Winlator escolhem a
emulação BCn só pelo driverID. Com o ID do RADV, emulavam BC1–BC3, e a camada distribuída
pelo Ludashi não intercepta `vkCmdCopyBufferToImage2`, que é o upload do DXVK 2.x: blocos
BC3 crus apareciam como RGBA8. O DXVK 1.10.3 escapava por usar o upload antigo, e o stock
pela exceção do ID Samsung. O 0024 faz o 940 reportar o ID Samsung sob o Wrapper.

Com o ID Samsung, o DXVK aplica as heurísticas do stock: sem lifetime tracking especial em
32 bits nem depth-stencil copy, descriptor buffer desligado por padrão no 2.7 e float
emulation não strict no D3D9. O VKD3D liga os workarounds de tiler e deixa de assumir
readback sincronizado/robustez de RADV. Nenhum deles é correção de bug do RADV.
`RADV_XCLIPSE_DRIVER_ID=radv` volta ao ID anterior.

[Investigação](../../docs/investigations/cuphead-0.2.3/README.md) ·
[resultados](../../data/devices/SM-S926B/2026-10-03-cuphead-bcn-layer-14/RESULTS.md) ·
[0024](../radv-integration/mesa-26.3-devel/wrapper-driver-id-20261003/README.md).

## Hang separado

Diag6 permitiu progresso em janelas registradas, mas muda sincronização/timing.
0023 é workaround validado pelo colaborador em GTA SA/S721B e no Cuphead/S926B com o
visual5 (6 min sem DEVICE_LOST, sem diag6). Custo de FPS ainda não medido; não
transformar isso em compatibilidade universal.
[Evidência0023](../../data/devices/SM-S721B/2026-10-03-gtasa-hang/RESULTS.md).
