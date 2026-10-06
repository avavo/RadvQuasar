# cuphead-upload2 — estado de imagens/views, não fix

`AMD_RADV_Quasar_v0.2.5_cuphead-upload2.zip` = perf6-r2 + addon completo
`cuphead-upload-20261006/upload-state.patch`. Produção 0001–0039 inalterada;
não aplicar junto do upload1, que já está contido neste addon.

Além das quatro capturas privadas de origem BC3, registra flags/usage,
mips/layers/sharing/VA/swizzle da imagem e até 160 views BC3 1024×512:
formato, componentes, range e oito palavras do descriptor. Não altera esses
valores, shaders, submits ou sincronização. Não é pacote para benchmark.

Motivo: quatro uploads reais do Cuphead já saíram byte-exatos Samsung,
inclusive por compute nos offsets reais; A8/R8 também passam, mas o jogo
continua corrompido. Falta reproduzir estado de imagem/view ligado no draw.
Os registros ainda não identificam qual view o draw consumiu.

Replay/build PASS; captura de teste por compute exata, pixels/guards/counters
corretos. [Resultados e limites](../../../data/devices/SM-S926B/2026-10-06-cuphead-upload-36/RESULTS.md).
Enviado para Downloads PC e telefone. Não publicar texturas/blocos do jogo.
