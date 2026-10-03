# Compatibilidade DXVK — matriz de continuidade

Atualizado em 2026-10-03. Série consolidada 0001–0022; pacote atual v0.2.3/visual5
(0022 + 0023 + 0024 propostos). Narrativas e matrizes
datadas da auditoria P7.2 permanecem no
[histórico](../../archive/documentation/module/dxvk-compatibility-through-2026-10-02.md).
Não interpretá-las como estado posterior aos fixes0020/0022.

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
| Transform feedback | FAIL de execução; controle stock passa, não revalidado como corrigido |
| GS/tessellation/geometry streams | Não comprovados integralmente nos controles citados |
| WSI Android nativo/BCn completo | Sem aprovação geral; caminhos Wrapper são distintos |
| BCn sob o Wrapper do Winlator (DXVK 2.x) | BC1–BC3 nativos e idênticos ao stock com o 0024 (ID Samsung sob o Wrapper); BC4–BC7 seguem emulados pela camada do launcher, com o mesmo defeito de copy2 do stock |
| synchronization2/timeline/BDA/atomics gerais | Não promovidos a PASS por testes que não os exercitam |
| Estabilidade/FPS/CTS globais | OPEN |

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
