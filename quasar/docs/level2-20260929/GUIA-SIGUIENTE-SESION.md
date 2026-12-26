# Guía para la siguiente sesión (nivel 2 — imagen en pantalla en Winlator Ludashi)

> **Estado (2026-10-01): guía histórica, ya cumplida.** El nivel 2 se alcanzó en
> GameNative con `icd_p71a` (parche 0014): DX9–DX12, Vulkan y OpenGL (Zink) en
> pantalla; luego `icd_p71b` (parche 0015, BC honesto). Ludashi cierra el test
> también con el driver Samsung (configuración de la app). Abierto: juegos x86
> de 32 bits lentos con memoria importada (p71d/p71e sin probar). Estado actual
> en [`PORT_STATUS.md`](../../../docs/status/PORT_STATUS.md) y
> [`RESULTS.md`](../../../data/devices/SM-S721B/2026-09-29-level2-gamenative/RESULTS.md);
> serie de parches en
> [`radv-integration/mesa-26.3-devel/README.md`](../../radv-integration/mesa-26.3-devel/README.md).

## Dónde estamos
- Nivel 1 terminado: driver `icd_p70n.so` (parche 0013), 210/220 escenas idénticas al driver
  Samsung en el S24 FE (SM-S721B, serial RZCXC011D1J). Detalles en `PORT_STATUS.md` y
  `data/devices/SM-S721B/2026-09-28-p70-level1/RESULTS.md`.
- App objetivo: **Winlator Ludashi** (github.com/StevenMXZ/Winlator-Ludashi, rama 4.1),
  descomprimido en `C:\Users\marik\ld`. Wrapper extraído en `C:\Users\marik\ldanal\wrapper`.
- Driver empaquetado para Ludashi: `C:\Users\marik\qbuild\out\quasar940-p70-ludashi.zip`
  (nombre en la app "Quasar940-P70", `vulkan.quasar.so` = p70n sin debug). Aún no está en el móvil.
- Análisis previos (subagentes): `quasar/docs/level2-20260929/informe-wrapper.md` y
  `informe-ahb-radv.md`. Pruebas por adb ya compiladas: `C:\Users\marik\wxanal\tools\ahb_probe` y
  `vk_ahb_probe` (fuentes copiadas en `quasar/docs/level2-20260929/tools/`).

## Qué sabemos del camino a pantalla
- El Wrapper carga nuestro `.so` con adrenotools como módulo HAL (`HMI`); ya verificado 220/220.
- El Wrapper reserva la imagen como AHardwareBuffer BGRA_8888, usage 0x333 (incluye CPU), la manda
  al servidor X por socket (DRI3), y el servidor X la bloquea con la CPU y la copia (`memcpy`).
- En modo "auto" el Wrapper importa dma-buf de `/dev/dma_heap/system-uncached` para TODA la
  memoria visible por CPU → nuestro driver debe importar dma-buf ajenos.
- Riesgos principales: stride/layout de gralloc Samsung al importar el AHB (parser medido en S22U),
  import de dma-buf de dma_heap en el kernel sgpu, coherencia de caché GPU→CPU, R/B cambiados en
  modo blit.

## Pasos (con el móvil conectado)
1. `adb push` del zip a `/sdcard/Download/` y de `ahb_probe`, `vk_ahb_probe` y
   `vulkan.quasar.so` a `/data/local/tmp/quasar-p69c/`.
2. Ejecutar `ahb_probe` (reserva AHB como el Wrapper, dma_heap, lock como el X server).
3. Ejecutar `vk_ahb_probe --system` (referencia Samsung), `--hal ./vulkan.quasar.so` y
   `--lib ./icd_p70n.so`: tests T0–T7 (extensiones, formatos AHB, import OPTIMAL, blit LINEAR,
   dma-buf, fd opaco, export AHB), barriendo 1366x768, 800x600, 1920x1080.
4. Arreglar en `C:\Users\marik\qbuild\mesa` lo que falle (build: `p70-level1-20260927\build-icd.ps1
   -Name <x>`), reempaquetar y volver a probar. Guardar base de comparación en `C:\Users\marik\qbuild\p69f-base`
   para generar parches (`quasar/scripts/make-patch.py`).
5. Prueba en Ludashi: el usuario importa el zip (menú de drivers adrenotools), elige Wrapper +
   "Quasar940-P70", desactiva BCN experimental. Primero con **"Use DRI3" desactivado** (WSI por
   software) para ver un primer fotograma; luego con DRI3. Variables útiles:
   `WRAPPER_LOG_LEVEL=info,error`, `WRAPPER_LOG_FILE=stdout`, `WRAPPER_RESOURCE_TYPE=ahb|dmabuf`,
   `WRAPPER_BLIT=1`. Capturar `adb logcat` mientras se abre el contenedor.
6. Comprobar con el HUD de DXVK que el dispositivo es "Quasar MAGELLAN Mesa 26.3.0-devel".

## Forma de trabajar
- Hablar en español, ir rápido, no empezar hasta que el usuario diga "empieza".
- Usar al menos 2 subagentes Sonnet 5.5 (`model: "sonnet"`) para trabajo sin móvil;
  las pruebas en el móvil siempre de una en una (el estado de la GPU pasa entre procesos).
- Al terminar cada paso, documentar en `data/devices/SM-S721B/...` y `PORT_STATUS.md`.
