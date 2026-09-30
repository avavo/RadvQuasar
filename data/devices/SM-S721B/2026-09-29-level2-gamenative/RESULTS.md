# Nivel 2 — GameNative, 2026-09-29 (p71a, "Quasar940-P71")

App: GameNative (`app.gamenative`), contenedor Bionic, driver gráfico `wrapper-gamenative`,
Wine `proton-10.0-arm64ec`, DXVK `async-1.10.3`. Driver cargado por adrenotools desde
`files/contents/adrenotools/Quasar940-P71/vulkan.quasar.so`.

## AIO-Graphics-Test-64bit.exe

| Prueba | Quasar940-P71 | Notas |
| --- | --- | --- |
| DX9 | OK | 60 fps en pantalla (límite); sin fallos visuales según el usuario |
| DX10 | OK | idem |
| DX11 | OK | idem |
| Vulkan | OK | idem |
| OpenGL (Zink sobre nuestro Vulkan) | OK | idem |
| DX12 | OK | con DX Wrapper = vkd3d (vkd3d-proton). Con DXVK async 1.10.3 salía "Could not create the Direct3D swapchain": era configuración, no el driver |

PowerMetrics de GameNative (logcat) durante las pruebas: ~165 fps con GPU 50-94 %, y
216-279 fps en la prueba con contexto threaded de Mesa (OpenGL/Zink).

## Fallo corregido para llegar aquí (p70n → p71a)

Con p70n el Wrapper abortaba en `wsi_common.c:1877 wsi_select_memory_type: "No memory type
found"` (`logcat-gn-quasar-1.txt`). Ningún tipo de memoria era DEVICE_LOCAL porque el heap
GTT (único heap del 940) se creaba con flags 0. Patch 0014 lo etiqueta DEVICE_LOCAL.

## Regresión de p71a

- Nivel 1: p70n vs p71a 220/220 byte a byte (`report-p70n-vs-p71a.md`); stock vs p71a 210/220
  (`report-p71a.md`), igual que p70n.
- Compute: ABI 9/3/0 (`abi-matrix-p71a.log`), P6 35/2/0 (`p6-matrix-p71a.log`).
- `vk_ahb_probe` por HAL: 30/30 (`vk_ahb_probe_p71a_1366x768.txt`).

## Ludashi

Winlator Ludashi 4.1 (`com.ludashi.benchmark`) cierra el mismo test en
`vkGetPhysicalDeviceSurfaceFormatsKHR` también con el driver Samsung: problema de la app o
de su configuración, no del driver (`../2026-09-29-level2-ludashi/`).
