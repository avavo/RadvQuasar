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

## 2026-09-30: p71b (BC honesto) y juegos de 32 bits

### NieR:Automata (vídeo de un compañero)

- **Configuración:** Proton 9 arm64ec, DXVK 2.3.1, driver p71a.
- **Qué se ve:** el logo Square Enix sale bien (el gris era el fundido a blanco
  250,247,238), pero luego aparecen bloques de basura y una pantalla negra a unos 19 fps.
- **Causa:** `textureCompressionBC=1` mientras BC4-BC7 tenían `sampled=0` (patch 0015).

### p71b

- **Caps:** `textureCompressionBC=0`, BC1-BC3 sampleables, BC4-BC7 no (igual que el stock).
- **Regresión:**
  - p71a vs p71b: 220/220 (`report-p71a-vs-p71b.md`).
  - stock vs p71b: 210/220 (`report-p71b.md`).
  - ABI 9/3/0, P6 35/2/0, `vk_ahb_probe` 30/30.
- **GameNative:** el AIO-Graphics-Test de 64 bits funciona.

### TestD3D.exe de GameNative (x86 32 bits, DX9, DXVK 2.7.1)

| Tipo de recurso de memoria | fps | GPU |
| --- | --- | --- |
| auto | 1,6 (p95 ~640 ms) | 0 % casi siempre |
| dmabuf | lento | — |
| ahb | lento | — |
| opaque | 60 (bajadas a 47-55 al mover el ratón) | 20-50 % |

- **Por qué:** bajo WoW64, Wine activa `map_memory_placed` y el Wrapper sustituye toda la
  memoria host-visible. En "auto" usa dma-heap (`system-uncached`), importado con el tipo que
  devuelve `vkGetMemoryFdPropertiesKHR`; si falla, AHB; y si falla, opaque. Solo opaque
  usa BOs nativos de RADV.
- **p71d:** no basta. Sigue a 1,6 fps en auto porque el import cae en el tipo DEVICE_LOCAL-only.
- **p71e:** rechaza dma-bufs cuyo exportador no es drm/amdgpu/sgpu, así que "auto" termina
  en opaque. Sin probar todavía.
- **Detalles:** `quasar/docs/level2-20260929/informe-opus-wrapper-auto.md`.
- **Logs del Wrapper:** los procesos gráficos de Wine mandan stdout a /dev/null; usar
  `WRAPPER_LOG_FILE=/proc/self/fd/2`.

## 2026-10-01: p71e — "auto" fluido (política principal portada en 0017)

**Alcance:** ICD p71e original, SM-S721B / Xclipse 940, GameNative/Bionic,
`wrapper-gamenative`, Proton 10.0 ARM64EC, DXVK 2.7.1, TestD3D x86/DX9.
La mejora se atribuye al fix de memoria portado en 0017; esta medición no
ejecutó el binario 0017 en el S926B ni GTA SA. El diff original es referencia
fuera de la serie, con diferencias de implementación documentadas en la
[revisión](../../../../quasar/docs/p71e-source-review-20261001.md).

La nota "sin probar todavía" del 30-09 es histórica y queda superada por
este resultado para p71e en esta configuración.

- **TestD3D, Quasar940-P71e, `WRAPPER_RESOURCE_TYPE=auto`:** 55-60 fps, p95 ~19 ms, GPU al
  22-48 %. Antes iba a 1,6 fps.
  - Log: `radv: Xclipse: refusing foreign dma-buf (exporter 'system-uncached') in
    vkGetMemoryFdPropertiesKHR; Wrapper 'auto' falls back to opaque fd.`
- **Regresión:**
  - p71b vs p71e: 220/220 (`report-p71b-vs-p71e.md`).
  - stock vs p71e: 210/220 (`report-p71e.md`).
  - ABI 9/3/0, P6 35/2/0.
  - `vk_ahb_probe`: 22 PASS / 3 FAIL, igual que el stock (T5 y T7 rechazados a propósito).

## Ludashi

Winlator Ludashi 4.1 (`com.ludashi.benchmark`) cierra el mismo test en
`vkGetPhysicalDeviceSurfaceFormatsKHR` también con el driver Samsung: problema de la app o
de su configuración, no del driver (`../2026-09-29-level2-ludashi/`).
