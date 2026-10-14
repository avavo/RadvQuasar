# Quasar 4 — classificação integrada

Perfil baseado no Compat 9, com `device-type-integrated-20261014.patch` aplicado ao final. A Xclipse 940 passa a anunciar `VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU` (`device_type: 1`). A alteração fica na inicialização das propriedades Vulkan; a política interna de VRAM, os heaps, as filas e as features permanecem iguais ao perfil pai.

`profile.json` fixa a série completa e os hashes dos fontes. Os perfis e pacotes anteriores são preservados. Para um checkout já preparado com o Compat 9, aplicar apenas o novo patch e verificar:

```powershell
$patch = (Resolve-Path quasar/radv-integration/magellan-940/device-type-integrated-20261014.patch).Path
git -C C:/work/mesa-src apply $patch
python quasar/scripts/verify-mesa-series.py C:/work/mesa-src C:/work/integrated-replay.json --profile quasar4-integrated
```

A compilação Android segue `quasar/scripts/build-radv-android.ps1`. O build ID e a ABI do cache do Compat 9 são preservados.

Build e replay passaram. No SM-S926B, as duas APIs de propriedades retornaram tipo 1 e a criação do dispositivo passou. Filas, heaps e UUID do cache coincidiram com o binário pai `a620b260ed79`. [Evidência](../../../data/devices/SM-S926B/2026-10-14-integrated-device-type/public/validation.json) · [Pacote](../../../packages/quasar940-adrenotools/quasar4-integrated-20261014/README.md).
