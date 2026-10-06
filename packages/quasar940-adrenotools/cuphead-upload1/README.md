# cuphead-upload1 — diagnóstico, não fix

`AMD_RADV_Quasar_v0.2.5_cuphead-upload1.zip` =
[perf6-r2](../perf6-r2/README.md) +
[addon de captura](../../../quasar/radv-integration/mesa-26.3-devel/cuphead-upload-20261006/README.md).
Série de produção 0001–0039 inalterada; não existe patch de produção 0040.

O r2 ainda falha visualmente no Cuphead. Este ZIP captura até quatro origens
de upload BC3 1024×512 em BOs já mapeados, para reproduzir os mesmos bytes
em Quasar/Samsung. Não altera GPU/shader/espera nem instala nova layer.
Não usar para concluir ganho de FPS ou correção do hang: IO CPU muda timing.

Replay/build PASS. Captura conhecida de 524.288 bytes exata e output BC3
igual Samsung, guards/counters estáveis. [Evidência e limitações](../../../data/devices/SM-S926B/2026-10-06-cuphead-upload-36/RESULTS.md).
Foi enviado para Downloads PC e `/sdcard/Download/`, com hash conferido.
Dados do próprio jogo não são publicados no repositório.
