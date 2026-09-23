# Nome do device Vulkan: "Quasar <chip> Mesa <versão>" (2026-09-23)

`0005-quasar-device-name.patch` aplica sobre `0001-xclipse940-quasar.patch`
+ `0002-p63-ctxinit940-BREAKTHROUGH.patch` + `0003-p65-colorexp-fix.patch` +
`0004-p66-descgfxlevel-fix.patch` (nessa ordem). Um único arquivo,
`src/amd/vulkan/radv_physical_device.c`: muda o `deviceName` reportado por
`vkGetPhysicalDeviceProperties` de `"AMD Radeon Graphics (RADV MAGELLAN)"`
(formato upstream, `"<marketing name> (RADV <chip>)"`) para
`"Quasar MAGELLAN Mesa 26.3.0-devel"` (`"Quasar <chip> Mesa <versão>"`).

Puramente textual — mesma lógica já existente que escolhe o nome do chip
(`radv_xclipse_display_name()`, Magellan/Titan/Voyager/etc.), só muda o
`snprintf` que monta `pdev->marketing_name`. `pdev->name` (usado
internamente/em logs, não reportado pela API) não foi tocado. Sem efeito em
`info->family`, no compute, no gráfico ou em qualquer comportamento já
testado — verificado com o triângulo (`copy_mismatch=0`) e a regressão de
compute P5.2 (`PASS`) rodando uma vez cada após a mudança, sem diferença do
estado do P6.6.
