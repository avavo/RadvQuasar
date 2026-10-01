# wrapper-gamenative: por qué "auto" va a 1,6 fps con juegos de 32 bits y arreglo en el driver

Fecha: 2026-09-30. Solo análisis en el PC (sin adb). [C] = comprobado en el binario o en el fuente; [S] = hipótesis.

## 1. Binario analizado

- `wrapper-gamenative.tzst` del zip (`app/src/legacy/assets/graphics_driver/`) y `wrapper-gamenative-20260724.tzst` descargado de `downloads.gamenative.app` son **idénticos** (SHA-256 `1A546621…6D37`, 747 871 B). Extraídos en `C:\Users\marik\gnwrap\ex\wrapper-gamenative-20260724\usr\lib\` (`libvulkan_wrapper.so`, 2 710 376 B, sin `.symtab`, clang 21 / LLD 21.1.8).
- `libvulkan_wrapper.tar.xz` (18 MB, con símbolos) es una versión antigua **sin** backends de memoria: no sirve.
- Fuente: repo `GameNative/mesa`, rama `wrapper-25`, `src/vulkan/wrapper/wrapper_device_memory.c` (copia en el scratchpad de la sesión). La HEAD es algo más nueva que el binario (p. ej. el binario no tiene `WRAPPER_NATIVE_BCN`), así que las partes clave se verificaron en el desensamblado: `C:\Users\marik\gnwrap\dis-gn-annot.txt` (anotado con cadenas; script `C:\Users\marik\gnwrap\xref.ps1`).

Direcciones (binario 20260724): `wrapper_AllocateMemory` ≈ 0xebd00–0xec2e0 (lectura única de `resource_type` en **0xec024**), backend dmaheap 0xec680, backend AHB 0xec484, backend opaque 0xecd44, apertura de `/dev/dma_heap/*` y lectura de `WRAPPER_RESOURCE_TYPE` en 0xf6dac/0xf7658.

## 2. Cómo decide y ejecuta "auto" [C]

- La decisión es **por asignación**, no al crear el dispositivo. Al enumerar el dispositivo físico solo se guarda `resource_type = getenv("WRAPPER_RESOURCE_TYPE") ?: "auto"` y se abre `/dev/dma_heap/system-uncached` (o `/dev/dma_heap/system` con `WRAPPER_DMAHEAP_CACHED=1`; si falla, `/dev/ion`).
- `wrapper_AllocateMemory` emula la asignación solo si: el tipo pedido es HOST_VISIBLE, **y** la app activó `VK_EXT_map_memory_placed` + `memoryMapPlaced` (Wine solo lo hace en WoW64/32 bits; por eso el AIO de 64 bits no se ve afectado), **y** no hay en la cadena import AHB, import fd ni export. Si no, llama directamente al driver.
- `strstr(resource_type, …)`: `"ahb"` → AHB; `"dmabuf"` → dmaheap; `"opaque"` → opaque; cualquier otra cosa → **auto = dmaheap → AHB → opaque**, pasando al siguiente solo si el anterior devuelve error.
- **dmaheap**: `ioctl(DMA_HEAP_IOCTL_ALLOC)` del tamaño completo → `vkGetMemoryFdPropertiesKHR(DMA_BUF)` → elige el **primer tipo de `memoryTypeBits` con cualquiera de DEVICE_LOCAL|HOST_VISIBLE|HOST_COHERENT** (`tst w11,#0x7` en 0xecb20), **ignorando el tipo que pidió la app** → `vkAllocateMemory` con `VkImportMemoryFdInfoKHR{DMA_BUF, dup(fd)}`. El mapeo posterior es `mmap(MAP_SHARED|MAP_FIXED)` del fd del heap.
- **AHB**: copia el `VkMemoryAllocateInfo` de la app (mismo `memoryTypeIndex`) + `VkExportMemoryAllocateInfo{AHB}` + `vkGetMemoryAndroidHardwareBufferANDROID`.
- **opaque**: igual con `OPAQUE_FD` + `vkGetMemoryFdKHR`; memoria nativa del driver.
- Diferencia auto/opaque: **solo** esa rama. No hay host pointer (`VK_EXT_external_memory_host` solo lo usa la WSI en modo `sw`), ni copias, ni esperas, ni BCn distinto, ni timeouts propios de "auto". La WSI, el BCn y el resto son idénticos en ambos modos.

## 3. Por qué p71d no cambió nada [C]

p71d hace que `vkGetMemoryFdPropertiesKHR(DMA_BUF)` devuelva solo tipos **no** host-visible, con un respaldo que garantiza que nunca queden vacíos. El Wrapper toma el primero con DEVICE_LOCAL (el **tipo 3**, solo DEVICE_LOCAL) e importa ahí. El rechazo de p71d en `radv_alloc_memory` solo mira si el tipo es host-visible, así que **el import se acepta** y "auto" sigue siendo dmaheap. Resultado: toda la memoria host-visible del juego es un dma-buf ajeno de `system-uncached` importado en RADV. El rechazo del export AHB sí funciona, porque ahí el Wrapper usa el tipo de la app.

Causa física de la lentitud [S] (el arreglo no depende de ella): dmabuf y ahb, que son imports ajenos, van lentos; opaque, que usa BOs nativos, va rápido. Candidatos:
- mapeo CPU no cacheable también para los tipos HOST_CACHED, con los accesos TSO de FEX sobre memoria NC;
- BOs importados marcados `is_local` que nunca van en la lista por envío (`winsys/amdgpu/radv_amdgpu_bo.c:1325-1329`): enlace o fallos de página en el kernel sgpu;
- PTE snooped.

Sirve para perfilar más adelante (GPU al 0 % y ~640 ms por fotograma).

## 4. Arreglo (driver)

**Archivo cambiado: `C:\Users\marik\qbuild\mesa\src\amd\vulkan\radv_device.c`** (nada más):
- includes `<stdio.h>` y, bajo `__linux__`, `<unistd.h>`;
- nueva `static bool radv_xclipse_dmabuf_is_foreign(int fd, char *exp_name, size_t)`, que lee `exp_name:` de `/proc/self/fdinfo/<fd>`. Cuenta como propio `drm*`, `amdgpu*` o `sgpu*`; todo lo demás es ajeno (dma-heap, ION, gralloc, o fdinfo ilegible);
- en `radv_GetMemoryFdPropertiesKHR` (DMA_BUF), cuando `pdev->memory_types_import != ~0u` (Xclipse y sin `RADV_XCLIPSE_IMPORT_HOST_VISIBLE=1`), un dma-buf ajeno devuelve `VK_ERROR_INVALID_EXTERNAL_HANDLE`. Se comprueba antes de `buffer_get_flags_from_fd` para no hacer un import PRIME del buffer entero. Imprime una sola vez en stderr: `radv: Xclipse: refusing foreign dma-buf (exporter '…') in vkGetMemoryFdPropertiesKHR; Wrapper 'auto' falls back to opaque fd.`

Cadena resultante en "auto": dmaheap falla en `GetMemoryFdProperties` → AHB falla (rechazo p71d, `OUT_OF_DEVICE_MEMORY`) → **opaque**, con las mismas asignaciones que "opaque" explícito.

**p71d: no hay que revertir nada.** El rechazo de export AHB en `radv_alloc_memory` es necesario, y el filtro de `vkGetAndroidHardwareBufferPropertiesANDROID` va emparejado con él (la WSI elige de esos bits el tipo del AHB del swapchain). El filtro de bits en `GetMemoryFdProperties` queda solo para dma-bufs propios. El comentario de `radv_physical_device.c:948` sigue siendo válido en espíritu.

Efectos secundarios:
- forzar `dmabuf` ahora falla igual que `ahb`, como con Samsung;
- en "auto" cada asignación emulada sigue haciendo una reserva y liberación del dma-heap antes de fallar (coste solo al reservar; con Samsung pasa lo mismo).

**Alternativa sin driver:** Gráficos → "Tipo de recurso de memoria" = **opaque** (`WRAPPER_RESOURCE_TYPE=opaque`), que además evita esa reserva extra.

## 5. Logs del Wrapper y verificación

- Variables: `WRAPPER_LOG_LEVEL` = lista separada por comas (`info,error,shader,validation,bcn,apidump`). `WRAPPER_LOG_FILE` = `stdout` o una ruta; por defecto `/sdcard/wrapper/logs/<exe>_<fecha>`. `WRAPPER_DIAG=1` duplica cada línea en stderr, pero en procesos D3D redirige stdout y stderr a `/data/data/app.gamenative/files/imagefs/usr/tmp/wrapper_diag_<app>.txt`.
- **Por qué solo salían `is_win32`/`GPU Name`/`Driver Version`**: Wine pone stdin y stdout de los procesos GUI sin consola en `/dev/null` (`set_stdio_fd(-1,-1)` en `spawn_process`). Solo se conserva stderr, que es donde escribe DXVK. Esas 3 líneas son de un proceso de 64 bits anterior (explorer/wfm, 19:21:22, antes de que arrancara TestD3D a las 19:21:30). Las de TestD3D se perdían en `/dev/null`. Además el log tenía solo `info`, y los mensajes de fallo son de nivel `error`.
- `is_win32=0`: sale de `WINEPRELOADRESERVE=140000000-…`, que es la reserva de un exe de 64 bits heredada por los hijos. Solo decide la emulación BGRA8 en Mali; es irrelevante para RADV.
- **Usar: `WRAPPER_LOG_LEVEL=info,error` y `WRAPPER_LOG_FILE=/proc/self/fd/2`**. Si no aparece nada, usar una ruta de fichero, p. ej. `/data/data/app.gamenative/files/imagefs/usr/tmp/wrapper.log`.
- Qué esperar en TestD3D, en System.out:
  - antes (p71d): `[info]: Emulating vkAllocateMemory` + `[info]: Using auto memory backend`, sin errores (dmaheap aceptado);
  - con el arreglo: la línea `radv: Xclipse: refusing foreign dma-buf (exporter 'system-uncached' …)` y, por asignación, `[info]: Using auto memory backend`, `[error]: Failed to get memory fd properties, res -1000072003` y `[error]: Failed to allocate ahb memory, res -2`. El opaque que tiene éxito dentro de "auto" **no** imprime nada;
  - `Emulating vkMapMemory2KHR` y `Mapping memory …` aparecen en ambos modos.
- Cadenas útiles: `Using {AHardwareBuffer|DMABUF|opaque fd|auto} memory backend`, `Failed to import dmaheap memory`, `No compatible memory type found for fd`, `Failed to allocate opaque fd memory`, `Bypassing EXT_map_memory_placed emulation for swapchain image` (solo con `WRAPPER_BYPASS_SWAPCHAIN_PLACED=1`), `Disabling VK_EXT_map_memory_placed` (con `WRAPPER_DISABLE_PLACED=1`). `Picking ion interface` nunca se imprime por un bug del Wrapper (nivel `"\"info\""`).

## 6. Otros hallazgos (no explican auto vs opaque)

- BCn: con `WRAPPER_EMULATE_BCN=3` y driverID RADV (no Samsung), el binario deja `emulate_bcn=3` y emula **BC1-BC3 por CPU**, aunque RADV los soporta de forma nativa. Para Quasar conviene "Emulación BCn" = **none** (`WRAPPER_EMULATE_BCN=0`). Solo cuesta al subir texturas.
- `WRAPPER_DISABLE_PLACED=1` no es solución para 32 bits: sin `map_memory_placed`, Wine WoW64 no puede mapear por debajo de 4 GB.
