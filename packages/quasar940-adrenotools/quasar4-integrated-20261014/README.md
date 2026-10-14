# Quasar 4 Integrada — 2026-10-14

`Quasar-v0.2.6-integrated-AdrenoTools.zip` contém `meta.json` e `vulkan.quasar.so` na raiz, para importação por AdrenoTools. A Xclipse 940 passa de GPU discreta (`2`) para integrada (`1`).

O fonte é o [Compat 9 com a correção de classificação](../../../quasar/radv-integration/magellan-quasar4-integrated/README.md), correspondente ao binário pai `a620b260ed792891ea9ee772e4dd880fecdca6977ad8fe1814343ef032034811` do relatório fornecido. A correção altera somente a inicialização de `deviceType`; a política de memória, os heaps, as filas e as features permanecem iguais.

Build Android arm64 e replay passaram. O binário deste pacote foi consultado diretamente no SM-S926B: `vkGetPhysicalDeviceProperties` e `vkGetPhysicalDeviceProperties2` retornaram `1`, e `vkCreateDevice` passou. Filas, heaps e UUID do cache coincidiram com o pai; os contadores de falhas da GPU ficaram estáveis. O teste desta revisão cobre propriedades e criação do dispositivo.

SHA-256 do driver: `c7b3c3f343d64683c2df4117675735e0995538be6507f4975dc875e71091a33f`.

[Manifest do pacote](manifest.json) · [Validação](../../../data/devices/SM-S926B/2026-10-14-integrated-device-type/public/validation.json) · [Patch](../../../quasar/radv-integration/magellan-940/device-type-integrated-20261014.patch)
