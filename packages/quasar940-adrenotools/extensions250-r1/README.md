# Quasar v0.2.5 extensions250-r1 — candidato

[extensions250](../extensions250/README.md) mais o
[0045](../../../quasar/radv-integration/mesa-26.3-devel/wrapper-bc-features-20261009/README.md):
com o Wrapper do Winlator, BC4–BC7 passam a ter no `VkFormatProperties3` os
mesmos recursos que o Wrapper anuncia. O DXVK 2.x deixa de recusar SRVs BC7 e
some o `createShaderResourceView failed` do Resident Evil 2 DX11.
**BC1–BC3 não mudam.** Perf-restored continua sendo o perfil ativo.

**Testado no jogo (2026-10-09):** RE2 abre e chega à primeira cutscene, mas
com texturas em listras e a cutscene branca. A causa é a camada BCn antiga do
Winlator vanilla, não o driver. Depois o Android matou o Winlator por falta de
RAM. Detalhes e a camada 0003 proposta: [resultados](../../../data/devices/SM-S926B/2026-10-09-re2-bc7-srv-38/RESULTS.md).
Desligar o 0045 sem trocar de pacote: `RADV_XCLIPSE_WRAPPER_BC_FEATURES=0`.

Arquivo em Downloads do PC e em `/sdcard/Download` do S926B:
`AMD_RADV_Quasar_v0.2.5_extensions250-r1.zip`, 4.185.457 bytes, SHA256
`683ad1203f60ec61b75fe8d7462119647e66f0730c1249840c3598bac149ceef`.
SO 18.275.472 bytes, SHA256
`fca484dbe80b1f8952c989777a57d6c829387cd976a43f3c11078a2cbb212c5a`.
Replay 42/121 PASS (`--profile extensions250-r1`).
