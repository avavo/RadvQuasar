# visual5 — 0022 + hang 0023 + BCn via driverID 0024

`AMD_RADV_Quasar_v0.2.3_visual5.zip`: `meta.json` e `vulkan.quasar.so` na raiz.

- SO sha256 `2e6548e059ee4e8810bfbd7325cd7558515e3e0e65d76db8532877ac05b4ea0c`
- ZIP sha256 `5720b07739b92734d721fa9747eea70955910d5dbb2869234e21d89ab5aad61a`

Conteúdo: série 0001–0022, mais
[0023](../../../quasar/radv-integration/mesa-26.3-devel/fix-hang-940-20261003/README.md) e
[0024](../../../quasar/radv-integration/mesa-26.3-devel/wrapper-driver-id-20261003/README.md).
Sem addons de diagnóstico.

- **0023:** partial flush VS+PS depois de cada draw e CS depois de cada dispatch, só no
  940. `RADV_XCLIPSE_HANG_WA=0` desliga.
- **0024:** sob o Wrapper do Winlator, reporta o driverID Samsung. A camada BCn e o
  Wrapper passam a deixar BC1–BC3 nativos, como fazem com o stock, e o Cuphead deixa de
  mostrar listras com DXVK 2.x sem precisar editar o launcher.
  `RADV_XCLIPSE_DRIVER_ID=radv` volta ao comportamento anterior.

Build: worktree limpo em `e1f3f372`, série reaplicada (replay de 24 patches PASS),
mesmas opções meson da produção, NDK r29, `llvm-strip --strip-unneeded`.

Testes e limites: [RESULTS](../../../data/devices/SM-S926B/2026-10-03-cuphead-bcn-layer-14/RESULTS.md).
