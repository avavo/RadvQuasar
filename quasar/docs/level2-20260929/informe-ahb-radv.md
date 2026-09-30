# Informe: AHardwareBuffer / gralloc / buffers compartidos en Quasar (RADV 26.3-devel) para Xclipse 940

Fecha del análisis: 2026-09-29. Solo análisis de código: no se ha tocado el teléfono, ni adb, ni el árbol Mesa (`C:\Users\marik\qbuild\mesa`), ni el build (`C:\Users\marik\qbuild\build`).

Convención de etiquetas en todo el documento:

- **[COMPROBADO]** = leído directamente en el código o en un binario, con ruta y línea.
- **[SUPUESTO]** = inferencia razonable que NO se ha podido verificar sin el teléfono.
- Rutas abreviadas: `M:` = `C:\Users\marik\qbuild\mesa\src`, `B:` = `C:\Users\marik\qbuild\build`, `WX:` = `C:\Users\marik\wx\WinXclipse-main\app\src\main`.

---

## 0. Resumen ejecutivo

1. **[COMPROBADO]** Con `-Dandroid-stub=true` no se compila ni imapper4 ni imapper5: `dep_android_mapper4` y `dep_android_ui` quedan como `null_dep` (`mesa/meson.build:1133-1134`, solo se reasignan dentro de `if not with_android_stub`, líneas 1135-1154). Backends compilados: `cros`, `libdrm`, `qcom`, `fallback` (`M:util/u_gralloc/meson.build:11-18`), más el parche propio `-DHAS_SAMSUNG_GRALLOC` (líneas 38-41). Orden de prueba: CROS -> LIBDRM -> QCOM -> FALLBACK (`u_gralloc.c:22-34`).
2. **[SUPUESTO, muy probable]** En un Samsung con Android 16 no hay HAL gralloc0/1 (`hw_get_module("gralloc")` falla), así que los tres primeros fallan y se usa **FALLBACK**. Dentro del fallback el primer intento es un parser propio de `private_handle_t` de Samsung (`u_gralloc_fallback.c:45-124, 194-198`), **hard-codea `DRM_FORMAT_MOD_LINEAR`** (línea 116) y sus índices fueron "measured on SM-S908B" (S22 Ultra, Xclipse 920; línea 46), no en el S24 FE.
3. **[COMPROBADO]** El layout de un AHB/ANB importado sale **del handle privado de gralloc** (stride en bytes, offset, formato realmente asignado), no de metadatos del BO. Los metadatos del BO (`AMDGPU_GEM_METADATA`) solo deciden lineal-vs-2D si no hay modificador. DCC/FMASK/HTILE se desactivan siempre en imágenes importadas (`no_metadata_planes`, `radv_image.c:1232-1234`).
4. **[COMPROBADO]** Restricción dura: en GFX10_3+ el pitch lineal debe ser múltiplo de 256 B (`ac_surface.c:4688-4698` y `ac_descriptors.c:707-727, 1469-1484`). Si el stride de Samsung no lo cumple, la importación falla de forma ruidosa (`VK_ERROR_INVALID_DRM_FORMAT_MODIFIER_PLANE_LAYOUT_EXT`).
5. **[COMPROBADO]** Hay un **fallo silencioso** en la importación AHB: si el parser de gralloc falla, `radv_import_ahb_memory` ignora el error y crea un layout lineal por defecto sin sobrescribir el stride (`radv_android.c:506-514`). Resultado posible: imagen "cizallada" sin ningún error de Vulkan. En la ruta ANB sí hay red de seguridad (`radv_android.c:145-162` y `:184`).
6. **[COMPROBADO en la fuente 0.9.6 de WinXclipse]** El X server de Winlator **no compone el AHB con el GLES de Samsung**: crea `GPUImage(fd)`, hace `AHardwareBuffer_lock(CPU_WRITE_OFTEN)` de forma permanente y en cada Present hace un `memcpy` CPU (`copyArea`) desde ese mapeo hacia el contenido de la ventana, que luego sube con `glTexSubImage2D`. Esto cambia el orden de riesgos: **coherencia de caché CPU/GPU y usos CPU del AHB** pasan a ser críticos (sección 6).
7. **[COMPROBADO en el ELF del wrapper]** `libvulkan_wrapper.so` tiene tres estrategias de reserva (`wrapper_allocate_memory_ahardware_buffer / _dmabuf / _dmaheap`), importa `AHardwareBuffer_allocate` y `AHardwareBuffer_sendHandleToUnixSocket`, y consulta `VkAndroidHardwareBufferUsageANDROID` (variable `ahardware_buffer_usage`). Cuál se elige en ejecución **no** está determinado: hay que capturarlo (sección 8).
8. Lo primero que comprobar (sección 8): (a) instrumentar 4 puntos del driver con logs (coste casi cero) y (b) un programa nativo `ahbprobe` por adb que reserve AHBs con varios usos/tamaños, vuelque el `native_handle_t`, compare stride real vs parser, importe en nuestro driver, renderice y lea por CPU/Samsung GLES.

---

## 1. Cómo compila Android este RADV

### 1.1 Opciones de build [COMPROBADO]

`B:meson-logs/meson-setup.txt:424-474` y `B:meson-info/intro-buildoptions.json`: `platforms=android`, `platform-sdk-version=34`, `android-stub=true`, `android-strict=false`, `vulkan-drivers=amd`, `llvm=disabled`, `buildtype=debugoptimized`, **`b_ndebug=true`** (todos los `assert()` están compilados fuera), `c_args=-march=armv8.2-a`.

Consecuencias:

- `ANDROID_API_LEVEL=34` (`mesa/meson.build:1160`). Por tanto `RADV_SUPPORT_ANDROID_HARDWARE_BUFFER=1` (`M:amd/vulkan/radv_android.h:29-30`, exige API>=26) y `VK_USE_PLATFORM_ANDROID_KHR` está definido (202 apariciones en `B:compile_commands.json`).
- API 34 < 35 y `android-stub=true`: no se busca `libui`/`mapper4`.
- Con `android-stub` se enlazan stubs de `libhardware/liblog/libnativewindow/libsync` que **no se instalan** (`M:android_stub/meson.build`, `README.md`). En el `.so` final: NEEDED `libhardware.so, liblog.so, libnativewindow.so, libsync.so` y símbolos indefinidos `AHardwareBuffer_{describe,getNativeHandle,acquire,release,allocate}`, `hw_get_module`, `sync_merge`, `sync_wait` (verificado con `llvm-readelf --dyn-syms` sobre `B:src/amd/vulkan/libvulkan_radeon.so`; solo lectura). Exporta `HMI`, `vk_icdGetInstanceProcAddr`, `vk_icdNegotiateLoaderICDInterfaceVersion`.
- `hardware_stub.cpp:5-8` hace que `hw_get_module` devuelva 0 **solo en tiempo de enlazado**; en el teléfono se usa la `libhardware.so` real.
- No importa `AHardwareBuffer_isSupported` (solo lo usa `vk_ahb_probe_format`, que RADV no llama).

### 1.2 Backends de `u_gralloc` [COMPROBADO]

| Backend | ¿Compilado? | Evidencia | Condición para "ganar" |
|---|---|---|---|
| imapper5 (`u_gralloc_imapper5_api.cpp`) | No | `u_gralloc/meson.build:20-25` requiere `dep_android_ui.found()`; con stub es `null_dep` | - |
| imapper4 (`..._imapper4_api.cpp`) | No | `meson.build:26-31` requiere `dep_android_mapper4.found()`; además `u_gralloc.c:28-30` está bajo `#ifdef USE_IMAPPER4_METADATA_API` (no definido) | - |
| CrOS (`..._cros_api.c`) | Sí | `meson.build:12-15`; `u_gralloc.c:27` | `hw_get_module` OK **y** `common.name == "CrOS Gralloc"` y `perform` (`u_gralloc_cros_api.c:222-231`) |
| libdrm/gbm_gralloc | Sí | `u_gralloc.c:31` | módulo con nombre `"GBM Memory Allocator"` (`u_gralloc_libdrm.c:82-89`) |
| QCOM | Sí | `u_gralloc.c:32` | nombre/autor `"Graphics Memory Allocator Module"/"The Android Open Source Project"` o CAF **y** `perform(GET_STRIDE)` funciona (`u_gralloc_qcom.c:161-212`) |
| Fallback | Sí (siempre crea algo) | `u_gralloc.c:33`, `u_gralloc_fallback.c:263-286` | siempre; avisa "No gralloc hwmodule detected" si `hw_get_module` falla (líneas 269-278) |
| `HAS_FREEDRENO` | No definido (`with_freedreno_vk` falso) | `meson.build:34-36` | el bloque "gmsm" de `u_gralloc_fallback.c:238-245` no existe en este build |
| `HAS_SAMSUNG_GRALLOC` | **Sí** (parche del proyecto) | `meson.build:38-41`; comentario "XCLIPSE: read Samsung gralloc handles directly" | se ejecuta al inicio de `fallback_gralloc_get_buffer_info` (`u_gralloc_fallback.c:194-198`) |

La instancia se crea de forma perezosa con `u_gralloc_create(U_GRALLOC_TYPE_AUTO)` en `M:vulkan/runtime/vk_android.c:56-70`. Se registra como `mesa_logi("Using fallback gralloc implementation")` (tag logcat `MESA`, `util/log.h:36-37`).

**Backend seleccionado en un Samsung Exynos [SUPUESTO, verificable con logcat]:** FALLBACK. Razones: (i) Samsung con Android 16 usa gralloc4 (allocator/mapper AIDL o HIDL), sin módulo legacy `gralloc.*.so` que `hw_get_module` pueda encontrar; (ii) desde un proceso de app, los `.so` de `/vendor/lib64/hw` normalmente no son cargables por SELinux. Confirmación: línea `Using fallback gralloc implementation` y `No gralloc hwmodule detected` en `logcat -s MESA`.

Consecuencia importante: **nunca se consultan los metadatos estándar de gralloc4** (`PixelFormatFourCC`, `PixelFormatModifier`, `PlaneLayouts`, `Compression`), porque imapper4 no está compilado. Esa información, si Samsung la publica, se ignora; el parser Samsung y el cálculo genérico son las únicas fuentes.

### 1.3 Parser propio de Samsung [COMPROBADO]

`M:util/u_gralloc/u_gralloc_fallback.c:45-124`. Índices sobre `native_handle_t::data[]` (líneas 49-57):

| Campo | Índice `data[]` |
|---|---|
| magic (`0x59700795`) | 5 |
| width / height | 30 / 31 |
| stride en píxeles | 35 |
| formato HAL realmente asignado | 37 |
| nº de planos | 39 |
| plano 0: size(u64), offset(u64), stride en bytes(u64), alloc_w(u64), alloc_h(u64) | 41..50 (pares low/high) |

Comportamiento:

- Exige `numFds + numInts >= 51` y magic exacto; si no, devuelve `-ENOENT` y se cae al camino genérico (líneas 73-75, 194-198).
- Rechaza `num_planes != 1` o formato YUV (líneas 77-82) con `mesa_loge` (visible siempre).
- El formato usado es el **realmente asignado** (data[37]), no el pedido: esto resuelve `IMPLEMENTATION_DEFINED`.
- Si el stride en bytes es 0 (caso "scanout") lo deriva de `pixel_stride * bpp` (líneas 99-104).
- Validación de coherencia: `pixel_stride >= width`, `stride > 0`, `offset <= INT32_MAX`, `plane_size >= stride*height` (líneas 107-113).
- Salida: 1 plano, `modifier = DRM_FORMAT_MOD_LINEAR` **fijo**, `fds[0]=data[0]`, offset y stride del handle (líneas 115-121).

Formatos que `get_fourcc_from_hal_format` sabe traducir (`u_gralloc_internal.c:111-152`): RGB_565, BGRA_8888 (->ARGB8888), RGBA_8888 (->ABGR8888), IMPLEMENTATION_DEFINED/RGBX_8888 (->XBGR8888), RGBA_FP16, RGBA_1010102, y marcadores para depth/stencil. **No traduce** `RGB_888` (HAL 3), `R_8` (0x38), `Y8`, `BLOB`: un AHB `R8G8B8_UNORM` o `R8_UNORM` no puede importarse por esta ruta (`mesa_logw("unsupported native buffer format")` + `-EINVAL`).

Ruta genérica (no Samsung, `u_gralloc_fallback.c:200-248`): 1 plano, `stride = pixel_stride * bpp(formato)`, `modifier = DRM_FORMAT_MOD_INVALID`, offset 0 (la estructura se pone a cero en `u_gralloc.c:111`). Para YUV llama a `lock_ycbcr`, pero con `gralloc_module == NULL` devuelve `-EINVAL` (líneas 142-144), así que **YUV/`IMPLEMENTATION_DEFINED` no resueltos por el parser Samsung no funcionan**.

---

## 2. Soporte Android en RADV

### 2.1 Extensiones anunciadas [COMPROBADO]

`M:amd/vulkan/radv_physical_device.c:1250-1253`: `ANDROID_external_memory_android_hardware_buffer = RADV_SUPPORT_ANDROID_HARDWARE_BUFFER` (=1) y `ANDROID_native_buffer = true`. Además (mismo fichero): `KHR_external_memory_fd` (1001), `EXT_external_memory_dma_buf` (1149), `EXT_image_drm_format_modifier` (1163), `EXT_queue_family_foreign` (1200), `KHR_external_semaphore_fd` (1003), `KHR_external_fence_fd` (999), `KHR_sampler_ycbcr_conversion` (1049), `KHR_swapchain` (1075).

Nota: en este build solo se compilan `wsi_common.c`, `wsi_common_drm.c` y `wsi_common_headless.c` (`M:vulkan/wsi/meson.build:4-35`; sin X11/Wayland/display porque `platforms=android`). La presentación X11/DRI3 en Winlator la pone el wrapper, no este `.so`.

`vk.xml:21929` declara `VK_ANDROID_native_buffer` con `SPEC_VERSION 8`, mientras el header del árbol es versión 11 (`include/vulkan/vk_android_native_buffer.h:101`). Con v8 el loader de Android llama a `vkGetSwapchainGrallocUsage2ANDROID` y usa `usage2` (consumer/producer 64 bit); los campos `usage3` y `ahb` de v9/v11 no se usan.

### 2.2 VK_ANDROID_native_buffer (swapchain del loader de Android) [COMPROBADO]

No es la ruta de Winlator (el wrapper hace su propio WSI), pero está implementada:

- `vkGetSwapchainGrallocUsage(2)ANDROID`: `vk_common_*` en `M:vulkan/runtime/vk_android.c:460-466, 643-666`. `setup_gralloc0_usage` (433-458) acepta solo `TRANSFER_SRC|TRANSFER_DST|SAMPLED|STORAGE|INPUT_ATTACHMENT|COLOR_ATTACHMENT` (si no, `VK_ERROR_FORMAT_NOT_SUPPORTED`); render -> `GRALLOC1_PRODUCER_USAGE_GPU_RENDER_TARGET`, textura -> `GRALLOC1_CONSUMER_USAGE_GPU_TEXTURE`. Front-buffer: `vk_android_get_front_buffer_usage()` devuelve 0 con el fallback (`-ENOTSUP`).
- `vkAcquireImageANDROID`: `vk_common_AcquireImageANDROID` (`vk_android.c:469-545`); importa el fence fd como semáforo/fence temporal (sync_fd).
- `vkQueueSignalReleaseImageANDROID`: wrapper RADV `radv_android.c:203-214` -> `vk_common_QueueSignalReleaseImageANDROID` (`vk_android.c:566-626`): submit con esperas, semáforo exportable `SYNC_FD`, `vkGetSemaphoreFdKHR`.
- Creación de imagen con `VkNativeBufferANDROID`: `radv_CreateImage` desvía a `radv_image_from_gralloc` (`M:amd/vulkan/radv_image.c:1774-1779` -> `radv_android.c:68-201`):
  1. fd = `handle->data[0]` (línea 89), `os_dupfd_cloexec` y se importa con `VkImportMemoryFdInfoKHR{OPAQUE_FD}` (94-98) sobre el primer tipo de memoria DEVICE_LOCAL no 32-bit (100-113), `allocationSize=0x7FFFFFFF` (120).
  2. Lee metadatos del BO (`buffer_get_metadata`, 127-128) en una `struct radeon_bo_metadata md;` **sin inicializar**.
  3. Pide el layout a gralloc (`vk_android_get_anb_layout`, 143). Si falla, intenta **sintetizar** un layout LINEAR desde el handle privado con `radv_anb_derive_stride_bytes` (33-66, 145-162; heurística que busca w,h,stride,vstride y un total corroborado dentro de los ints del handle). Si tampoco, "non-modifier path" (163-169).
  4. Con layout: `tiling = DRM_FORMAT_MODIFIER_EXT` + `VkImageDrmFormatModifierExplicitCreateInfoEXT` (140-166).
  5. `radv_image_create(... .no_metadata_planes = true, .bo_metadata = &md)` (171-177) y luego `radv_image_override_offset_stride(..., gralloc_info->stride)` (184; stride en **píxeles**, resultado ignorado) y `BindImageMemory2` (186-190; resultado ignorado).
  6. La memoria queda como `image->owned_memory` (192; `radv_image.h:73`).

### 2.3 VK_ANDROID_external_memory_android_hardware_buffer (AHB) [COMPROBADO]

Toda la lógica de RADV vive en `radv_android.c` (líneas 218-586); solo se reutilizan del runtime común: `vk_ahb_format_to_image_format`, `vk_image_format_to_ahb_format`, `vk_image_usage_to_ahb_usage`, `vk_android_get_ahb_layout`, `vk_alloc_ahardware_buffer`, `vk_android_get_anb_layout`. **No** se usan `vk_common_GetAndroidHardwareBufferPropertiesANDROID`, `vk_android_get_ahb_image_properties`, `vk_android_get_ahb_buffer_properties` ni `vk_android_init_deferred_image` (grep sin coincidencias en `M:amd/vulkan`). Consecuencia: el uso AHB "afinado" (`vk_image_info_to_ahb_usage`, `vk_android.c:828-885`, con `CPU_WRITE_RARELY` para forzar lineal) no se aplica; RADV usa la versión simple.

**Propiedades de imagen** (`radv_formats.c:1315-1333`): solo 2D, `maxMipLevels=1`, `maxArrayLayers=1`, `sampleCounts=1`; features `DEDICATED_ONLY | IMPORTABLE` y `EXPORTABLE` solo si el formato tiene equivalente AHB (`radv_android_gralloc_supports_format`, `radv_android.c:572-586`). El uso sugerido `androidHardwareBufferUsage` sale de `vk_image_usage_to_ahb_usage` (`radv_formats.c:1409-1412`).

**`vkGetAndroidHardwareBufferPropertiesANDROID`** (`radv_android.c:395-431`): rellena formato/features/YCbCr sugeridos; `allocationSize = lseek(fd, 0, SEEK_END)`; `memoryTypeBits` = todos menos 32-bit. Defecto: **ignora el valor de retorno** de `get_ahb_buffer_format_properties(2)` (líneas 406-412), así que para un AHB sin usos GPU devuelve éxito con la estructura sin rellenar. `externalFormat = (uint64_t)format` (líneas 272, 346).

**Importación** (`radv_import_ahb_memory`, `radv_android.c:475-546`, llamada desde `radv_device_memory.c:161-166`):

1. `fd = handle->data[0]` (488-490); `radv_bo_from_fd` -> `radv_amdgpu_winsys_bo_from_fd` (`M:amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c:1252-1360`): `amdgpu_bo_import(dma_buf_fd)` (libdrm 2.4.133), `ac_drm_bo_query_info` (ioctls `DRM_AMDGPU_GEM_METADATA` + `DRM_AMDGPU_GEM_OP/GET_GEM_CREATE_INFO`, `ac_linux_drm.c:132-180`), VA map. Cualquier fallo devuelve `VK_ERROR_INVALID_EXTERNAL_HANDLE` / `VK_ERROR_UNKNOWN`.
2. Si la memoria es dedicada a una imagen: `buffer_get_metadata` (metadata **sin inicializar**, 497-499), luego `vk_android_get_ahb_layout` (506) y, **solo si tuvo éxito**, se fija `surface.modifier` y se pasa el `mod_info` (507-512). Luego `radv_image_create_layout` (514) con `no_metadata_planes=true`.
3. Comprueba `alloc_size >= mem->image->size` (521-525).
4. `AHardwareBuffer_acquire` (539).

**Exportación** (`radv_create_ahb_memory`, 548-570): `vk_alloc_ahardware_buffer` (`vk_android.c:930-996`) reserva con `AHardwareBuffer_allocate` (ancho/alto/capas/formato de la imagen, usage = mapeo GPU sin CPU), y se re-importa por el mismo camino. Las imágenes con `handleTypes` AHB difieren el layout (`radv_image.c:1487-1495`), por lo que `vkGetImageMemoryRequirements2` devuelve `size=0` hasta la importación (`radv_device.c:1793-1808`).

`vkGetMemoryAndroidHardwareBufferANDROID` (433-457) devuelve el AHB guardado y hace `acquire`.

**Buffers (BLOB)**: `radv_GetPhysicalDeviceExternalBufferProperties` (`radv_formats.c:1667-1694`) no maneja el tipo AHB (cae en `default`, features 0). Es un hueco (bajo impacto para presentación).

### 2.4 Formatos y usos AHB [COMPROBADO]

AHB -> Vulkan (`vk_android.c:713-751`, más el override de RADV `radv_android.c:220-234`):

| AHB | VkFormat |
|---|---|
| R8G8B8A8_UNORM, R8G8B8X8_UNORM | R8G8B8A8_UNORM |
| R8G8B8_UNORM | R8G8B8_UNORM |
| R5G6B5_UNORM | R5G6B5_UNORM_PACK16 |
| R16G16B16A16_FLOAT | R16G16B16A16_SFLOAT |
| R10G10B10A2_UNORM | A2B10G10R10_UNORM_PACK32 |
| D16 / D24 / D24_S8 / D32F / D32F_S8 / S8 | D16_UNORM / X8_D24_UNORM_PACK32 / D24_UNORM_S8_UINT / D32_SFLOAT / D32_SFLOAT_S8_UINT / S8_UINT |
| R8_UNORM (API>=33), Y8 | R8_UNORM |
| B8G8R8A8_UNORM | B8G8R8A8_UNORM |
| Y8Cb8Cr8_420 | G8_B8R8_2PLANE_420_UNORM (RADV) |
| IMPLEMENTATION_DEFINED | NV12 si uso CAMERA; **R8G8B8_UNORM** si no (`radv_android.c:226-230`; dudoso para Samsung, donde el buffer real es 4 bpp) |

Vulkan -> AHB (`vk_android.c:759-794`, `radv_android.c:236-245`): la inversa; **no existen equivalentes sRGB** (`R8G8B8A8_SRGB`, `B8G8R8A8_SRGB` -> 0). `image->vk.ahb_format = 0` y `radv_android_gralloc_supports_format` devuelve falso: no se anuncia EXPORTABLE y `vk_alloc_ahardware_buffer` falla con "image->ahb_format must not be UNDEFINED" (`vk_android.c:947-950`).

Usos (`vk_image_usage_to_ahb_usage`, `vk_android.c:799-826`): `SAMPLED|INPUT_ATTACHMENT` -> `GPU_SAMPLED_IMAGE`; `COLOR_ATTACHMENT|DEPTH_STENCIL_ATTACHMENT` -> `GPU_FRAMEBUFFER` (=`GPU_COLOR_OUTPUT`); `STORAGE` -> `GPU_DATA_BUFFER`; `CUBE_COMPATIBLE` -> `GPU_CUBE_MAP`; `PROTECTED` -> `PROTECTED_CONTENT`; ninguno -> `GPU_SAMPLED_IMAGE`. **Nunca añade usos CPU** (salvo `CPU_WRITE_RARELY` si `VK_IMAGE_COMPRESSION_DISABLED_EXT`, `vk_android.c:966-968`).

---

## 3. De dónde saca RADV el layout de un buffer importado

### 3.1 Tabla por dato [COMPROBADO]

| Dato | Fuente en la ruta ANB/AHB | Evidencia |
|---|---|---|
| **fd / offset base** | `handle->data[0]`; offset del plano 0 desde el handle privado (`data[43..44]`), 0 en el camino genérico | `radv_android.c:89, 488`; `u_gralloc_fallback.c:92, 119` |
| **Stride** | Samsung: stride en bytes del handle (`data[45..46]`) o `pixel_stride*bpp`; genérico: `pixel_stride*bpp` con `pixel_stride` de `AHardwareBuffer_describe().stride` (AHB) o `VkNativeBufferANDROID.stride` (ANB). RADV lo convierte a píxeles (`rowPitch / bpe`, exige múltiplo de `bpe`) y lo aplica con `ac_surface_override_offset_stride` | `vk_android.c:139-208, 668-688`; `radv_image.c:1268-1282`; `ac_surface.c:4781-4847` |
| **Tiling/swizzle** | Con modificador LINEAR (Samsung): swizzle lineal. Sin modificador (`INVALID`): modo lineal-vs-2D según `swizzle_mode` de los metadatos del BO (0 -> lineal); si sale 2D, addrlib elige su propio swizzle (el del BO no se respeta salvo `RADEON_SURF_IMPORTED`, que RADV nunca fija) | `radv_image.c:418-454, 1483-1485`; `ac_surface.c:3211-3257, 3948`; grep `RADEON_SURF_IMPORTED` solo en `ac_surface.c` |
| **Modificador DRM** | Samsung: `LINEAR` fijo. Genérico: `INVALID`. En AHB solo se copia a `surface.modifier` si el parser tuvo éxito; `image->vk.tiling` sigue siendo el del app (OPTIMAL) | `u_gralloc_fallback.c:116, 233`; `radv_android.c:507-512` |
| **DCC/FMASK/HTILE** | No se leen. Se fuerzan a desactivar (`RADEON_SURF_DISABLE_DCC | NO_FMASK | NO_HTILE`) y no se reserva memoria de metadatos. `ac_surface_apply_umd_metadata` solo corre si NO hay `mod_info` y, con `size_metadata<40`, pone a cero los campos DCC | `radv_image.c:1232-1234, 1259-1263`; `ac_surface.c:4493-4519` |
| **Tamaño mínimo** | `alloc_size` del BO (`GET_GEM_CREATE_INFO`) debe ser >= `image->size` (AHB) | `radv_android.c:521-525` |

### 3.2 Qué asume si gralloc no da modificador [COMPROBADO]

- Ruta genérica (`DRM_FORMAT_MOD_INVALID`): `vk_gralloc_to_drm_explicit_layout` igualmente devuelve un `VkImageDrmFormatModifierExplicitCreateInfoEXT` con 1 plano, `rowPitch = pixel_stride*bpp`, offset 0 (`vk_android.c:174-186`). En `radv_image_create_layout` el `mod_info` no nulo hace que se aplique ese stride/offset (`radv_image.c:1268-1282`) aunque el modificador sea INVALID, y se salta `ac_surface_apply_umd_metadata` (1259). El **tiling** se decide entonces con los metadatos del BO: `swizzle_mode==0` -> lineal (caso esperable para BO de dma-heap sin metadatos), `!=0` -> 2D y `ac_surface_override_offset_stride` exige pitch idéntico para no lineales en gfx9+ (`ac_surface.c:4792-4796`) -> normalmente `VK_ERROR_INVALID_DRM_FORMAT_MODIFIER_PLANE_LAYOUT_EXT`.
- Si el parser **falla del todo** (p. ej. `-EINVAL` por formato no traducible): ANB intenta sintetizar (ver 2.2 punto 3); **AHB no**, y sigue con layout por defecto sin stride (`radv_android.c:506-514`).

---

## 4. Cambios específicos de Xclipse / Titan / Magellan que tocan buffers compartidos

Búsqueda: `xclipse|titan|magellan|gfx11_shader_core|AC_XCLIPSE` sobre `M:`. Resultado relevante para memoria/imágenes compartidas:

1. **Parser Samsung** (arriba). Riesgo directo: calibrado en SM-S908B; asume LINEAR y 1 plano.
2. **`radv_anb_derive_stride_bytes`** (`radv_android.c:33-66`): heurística solo ANB.
3. **BOs importados** (`radv_amdgpu_bo.c:1325-1329`): en `pci_id==0x73a0` se marcan `is_local` y **no se listan en cada submit** (el kernel los bindea en frío y "resetea el teléfono"). Consecuencia: no hay sincronización implícita del kernel (dma_resv) con el productor/consumidor del buffer; hace falta sincronización explícita (sync_file / CPU wait). Además el VA map de importados es `R|X|W` sin MTYPE (`radv_amdgpu_bo.c:207-222`); `radv_xclipse_mtype()` y `RADV_XCLIPSE_VA_MTYPE_DEFAULT` (líneas 164-205) son código muerto (sin llamadas).
4. **VRAM -> GTT**: `vram_size_kb==0` fuerza dominio GTT en BOs creados por RADV (`radv_amdgpu_bo.c:927-933`); `has_dedicated_vram` y `max_heap_size` ajustados (`ac_gpu_info.c:904-921`). Los BOs que RADV exporte (dma-buf) viven en GTT, con `CPU_GTT_USWC` si `RADEON_FLAG_GTT_WC` (`radv_device_memory.c:218-226`).
5. **TMZ apagado**: `ac_gpu_info.c:1635-1638` (una asignación cifrada hace panic en sgpu). Un AHB `PROTECTED_CONTENT` no es viable.
6. **Sincronización sgpu**: importar un sync_file ajeno primero hace `sync_wait(fd, 3000 ms)` (`M:vulkan/runtime/vk_drm_syncobj.c:405-422`); exportar espera hasta 5 s a que el fence exista y se **rechaza** si no (`vk_drm_syncobj.c:427-447`, `M:amd/common/ac_linux_drm.c:477-495`). Afecta a `QueueSignalReleaseImageANDROID` y a la conversión de semáforos del wrapper. Los comentarios citan "Xclipse 920"; en 940 no se ha medido.
7. **Superficie GFX10_3 + núcleo GFX11**: `gfx_level=GFX10_3`, `desc_gfx_level=GFX11`, `gfx11_shader_core=true` (`ac_gpu_info.c:1283-1321`). addrlib usa el nivel GFX10_3 para calcular swizzles y tamaños; los descriptores T# se codifican como GFX11. Pitch lineal personalizado: `ac_descriptors.c:707-727` (T#) y `1469-1484` (CB, `MIP0_WIDTH=pitch`) con `assert` de múltiplo de 256 B **desactivado por `b_ndebug`**.
8. **Sin FMASK en 940** (`ac_gpu_info.c:673`) y MSAA con modificadores/AHB no soportado (`radv_formats.c:1324`, `1003-1004`). No afecta a swapchains 1x.
9. **Políticas de caché del CB** (`M:amd/common/ac_cmdbuf.c:486-670`): `COLOR_WR_POLICY = STREAM` por defecto y experimentos abiertos P6.9/P6.9c sobre la codificación de `CB_RMI_GL2_CACHE_CONTROL` en el 940. La coherencia de las escrituras del CB con un lector CPU/otro cliente no está validada.
10. **Titan/Magellan (`ac_titan_regmap.h`, `ac_magellan_regmap.h`)**: son tablas de remapeo de registros (Magellan = identidad; `ac_gpu_info.c:1188-1256`; el 940 reutiliza el mapa TITAN/MGFX1 con `RADV_XCLIPSE_MGFX2`, líneas 1240-1256). No tocan tiling, DCC ni modificadores: las 5 coincidencias de texto en Titan son comentarios sobre registros de direcciones base de CB/DB (`ac_titan_regmap.h:65, 290, 300, 304, 320`) y hay 0 en Magellan.
11. **Modificadores anunciados** (`ac_get_supported_modifiers`, `ac_surface.c:621-981`; usado en `radv_formats.c:796-907`): se listan modificadores AMD (incl. DCC) con `TILE_VERSION` de GFX10_RBPLUS, y `LINEAR` al final. No hay ningún modificador Samsung. Un consumidor Samsung (GLES/HWC) no sabe interpretar los modificadores AMD; solo `LINEAR` es interoperable.
12. **Exportación de metadatos**: `radv_GetMemoryFdKHR` escribe metadatos de tiling/DCC en el BO de imágenes dedicadas (`radv_device.c:1887-1894`, `radv_image.c:742-815`). Para un consumidor CPU/Samsung solo sirve si la imagen fue lineal y sin DCC.

### Posibles choques con buffers de gralloc de Samsung

- **Modo de swizzle/compresión propio de Samsung**: el código no puede detectarlo. Si gralloc asigna un buffer con compresión/tiling para usos `GPU_FRAMEBUFFER|GPU_SAMPLED_IMAGE` sin CPU, el parser lo rechaza solo si `num_planes != 1`; con 1 plano lo tratará como LINEAR. [SUPUESTO] Los buffers con usos CPU deben ser lineales (el X server de Winlator los lee por CPU), así que ese caso queda cubierto por construcción.
- **El GLES de Samsung espera lineal**: [SUPUESTO] para AHBs con `CPU_WRITE_*` sí; para AHBs solo-GPU no se sabe. Se resuelve con el programa de prueba (sección 8, paso C-D).
- **DCC en buffers que reserva nuestro driver** (ruta dma-buf/`radv_GetMemoryFdKHR` con imágenes OPTIMAL): ilegibles para CPU/Samsung. Forzar `LINEAR` (o `RADV_DEBUG=nodcc`, `radv_physical_device.c:356-361`) en cualquier imagen que salga hacia Samsung.

---

## 5. Cómo llega el frame a pantalla en WinXclipse (contexto que reordena los riesgos)

Fuente inspeccionada: `C:\Users\marik\wx\WinXclipse-main` (**versión 0.9.6**; la app instalada es 0.9.1 según la memoria del proyecto: hay que confirmar con logcat que el comportamiento es el mismo).

**[COMPROBADO en la fuente]**

- `WX:java/com/winlator/cmod/xserver/extensions/DRI3Extension.java:95-157` (`PixmapFromBuffers`): lee `modifiers`; **1255** -> `pixmapFromHardwareBuffer` (145-148, 159-169); **1274** -> `pixmapFromFd` (149-152, 171-187); otro -> `BadMatch`. Los valores 1255/1274 son etiquetas propias de este X server, no modificadores DRM reales.
- `GPUImage(int socketFd)` (`WX:java/.../renderer/GPUImage.java:32-44`): `AHardwareBuffer_recvHandleFromUnixSocket` (`WX:cpp/winlator/gpu_image.c:104-121`) y **acto seguido `lockHardwareBuffer`**: `AHardwareBuffer_lock(hb, AHARDWAREBUFFER_USAGE_CPU_WRITE_OFTEN, -1, NULL, &addr)` (`gpu_image.c:165`). Si el AHB no tiene ese uso CPU el lock falla ("Failed to lock hardware buffer"), el `GPUImage` se destruye y el pixmap no se crea. El stride que usa es `AHardwareBuffer_describe().stride` y asume **4 bytes por píxel** (`gpu_image.c:187-189`).
- `Drawable.setTexture` enlaza `data = gpuImage.getVirtualData()` (el mapeo CPU) (`WX:java/.../xserver/Drawable.java:67-70`).
- `PresentExtension.presentPixmap` -> `content.copyArea(...)` (`PresentExtension.java:135-165`) -> `Drawable.copyArea` -> memcpy nativo entre `ByteBuffer` (`Drawable.java:143-164`); el contenido de la ventana es un `Texture` normal que se sube con `glTexImage2D/glTexSubImage2D` con formato `GL_BGRA` (`Texture.java:18, 35`). Comentario explícito en `PresentExtension.java:172-179` sobre una optimización anterior con AHB mapeado que se eliminó por tearing.
- `createHardwareBuffer` propio de Winlator (`gpu_image.c:86-101`): `BGRA_8888`, uso `GPU_SAMPLED_IMAGE | CPU_WRITE_OFTEN`.
- Ruta 1274: `SysVSharedMemory.mapSHMSegment(fd, size, offset, true)` (mmap del dma-buf) con `stridePixels = stride/4` (`DRI3Extension.java:171-187`).

**[COMPROBADO en el binario]** `libvulkan_wrapper.so` (extraído de `WX:assets/graphics_driver/libvulkan_wrapper.tar.xz` a una copia en el scratchpad, solo strings; hay otros wrappers empaquetados, este es solo uno):

- Símbolos/nombres: `wrapper_allocate_memory_ahardware_buffer` (offset 0xB0C21E), `wrapper_allocate_memory_dmabuf` (0xAB8D23 y 0x1150C1F), `wrapper_allocate_memory_dmaheap` (0xAE2944), rutas `/dev/dma_heap/system` (0x57D8E) y `/dev/ion` (0x557B9), estructuras `dma_heap_allocation_data`, `ion_allocation_data`.
- Imports/uso: `AHardwareBuffer_allocate` (0x2DC0), `AHardwareBuffer_getNativeHandle`, `AHardwareBuffer_release`, **`AHardwareBuffer_sendHandleToUnixSocket`** (0x338F, junto a `socketpair` 0x3384 y `xcb_dri3_pixmap_from_buffers_checked` 0x33B6), `x11_image_init`.
- Variables de depuración de la reserva AHB: `ahardware_buffer_desc`, `ahardware_buffer_props`, **`ahardware_buffer_usage`**, `ahardware_buffer_format_props`; mensaje "Failed to allocate ahardware_buffer".
- Reenvía `vkGetAndroidHardwareBufferPropertiesANDROID`, `vkGetMemoryAndroidHardwareBufferANDROID`, `vkGetSwapchainGrallocUsage(2)ANDROID`.

**[SUPUESTO]** Que nuestro driver, al anunciar `VK_ANDROID_external_memory_android_hardware_buffer`, empuje al wrapper hacia su ruta AHB (en vez de dmaheap/dmabuf); que el wrapper consulte `androidHardwareBufferUsage` de nuestro driver y añada usos CPU. Ambos deben verificarse (sección 8). Si el wrapper usa exactamente el `usage` que devuelve nuestro driver, el `lock(CPU_WRITE_OFTEN)` del X server fallará porque `vk_image_usage_to_ahb_usage` no añade usos CPU.

Implicaciones:

- El "consumidor" real es la **CPU** (memcpy) más el GLES de Samsung solo después, sobre un `Texture` subido por `glTexSubImage2D`. El `eglCreateImageKHR` de `createImageKHR` solo se usa si se llama a `allocateTexture` del `GPUImage`.
- Los requisitos para nuestro driver son: layout **lineal, 4 bytes/píxel, stride = `desc.stride`**, y **visibilidad CPU de las escrituras de la GPU** sin sincronización explícita más allá del fence.

---

## 6. Riesgos concretos ordenados por probabilidad

Probabilidad = estimación cualitativa de que el riesgo se manifieste en la primera prueba de extremo a extremo.

| # | Prob. | Riesgo | Evidencia | Síntoma | Cómo detectarlo |
|---|---|---|---|---|---|
| R1 | Alta | El `AHardwareBuffer` reservado por el wrapper no tiene los usos CPU que exige el X server (`CPU_WRITE_OFTEN`), porque el usage viene de `androidHardwareBufferUsage` de nuestro driver (sin CPU) | `vk_android.c:799-826`; `radv_formats.c:1411`; `gpu_image.c:165`; strings `ahardware_buffer_usage` en el wrapper | `Failed to lock hardware buffer`, pixmap sin datos, ventana negra | Log en `radv_GetPhysicalDeviceImageFormatProperties2`/`radv_import_ahb_memory` con `AHardwareBuffer_describe().usage`; `logcat -s System.out Dri3` |
| R2 | Alta | Índices/constantes del handle privado de Samsung medidos en S22 Ultra no valen en S24 FE/Android 16: parser devuelve `-ENOENT` (magic) o valores incoherentes | `u_gralloc_fallback.c:46-58, 73-75` | Sin log de error: camino genérico (MOD_INVALID, stride = pixel_stride*bpp). Si stride real != ese cálculo, imagen cizallada sin error (AHB) | Volcar `native_handle_t` (numFds/numInts/data[]) y comparar con `SEC_HND_*`; log de qué rama tomó el parser |
| R3 | Alta | Coherencia de caché CPU/GPU: el X server lee por CPU un mapeo persistente de un dma-buf que la GPU escribe; BO importados no listados por submit; política `COLOR_WR=STREAM` sin validar; mtype 0 | `Drawable.java:67-70`; `radv_amdgpu_bo.c:1325-1329`; `ac_cmdbuf.c:486-670` | Frames viejos, mitades de frame, tearing, datos a cero en la primera lectura | Prueba: escribir patrón con GPU, esperar fence, leer con CPU por mapeo persistente y por `AHardwareBuffer_lock`; con dma-buf `DMA_BUF_IOCTL_SYNC` y sin él; probar heap `system` vs `system-uncached` |
| R4 | Media-alta | Stride no múltiplo de 256 B (64 px en 4 bpp) que exige GFX10_3+ para pitch lineal | `ac_surface.c:4688-4698, 4785`; `ac_descriptors.c:707-727, 1469-1484` | `VK_ERROR_INVALID_DRM_FORMAT_MODIFIER_PLANE_LAYOUT_EXT` al importar (ruidoso) | Medir `stride*4 % 256` para anchos típicos (640, 800, 1024, 1280, 1366, 1920, 1080, 2340); si no cumple hará falta ruta de copia (imagen interna + copy a buffer con pitch arbitrario) |
| R5 | Media | La importación del dma-buf de gralloc falla en el winsys: `amdgpu_bo_import`, `GET_GEM_CREATE_INFO` sobre BO ajeno, VA map, heap no mapeable por la GPU | `radv_amdgpu_bo.c:1275-1306`; `ac_linux_drm.c:132-180`; el bring-up de la otra carpeta solo probó `drmPrimeFDToHandle` + VA map con heaps `system`/`system-uncached` (`data/devices/SM-S926B/2026-09-06-bringup/RESULTS.md:19-26`) | `VK_ERROR_INVALID_EXTERNAL_HANDLE` / `VK_ERROR_UNKNOWN` en `vkAllocateMemory` | Paso A del plan: importar el fd de un AHB de gralloc con y sin `query_info`; log `errno` |
| R6 | Media | Gralloc asigna un layout no lineal/comprimido para usos solo-GPU (`GPU_FRAMEBUFFER`) y nuestro código lo trata como LINEAR sin poder detectarlo | `u_gralloc_fallback.c:116` | Imagen con bloques/ruido en Samsung GLES o al leer por CPU | mmap directo del dma-buf tras render de Samsung y comparar tamaño (`lseek`) vs `stride*height`, patrón de bytes; `num_planes` (data[39]) |
| R7 | Media | Formato/mapeo: sRGB sin equivalente AHB; `R8G8B8_UNORM`/`R8_UNORM` no traducibles por el parser; `IMPLEMENTATION_DEFINED` -> R8G8B8 (3 bpp) en RADV; orden BGRA vs RGBA entre wrapper, driver y X server (`GL_BGRA`) | `vk_android.c:713-794`; `radv_android.c:226-230`; `u_gralloc_internal.c:111-152`; `Texture.java:18` | Azul/rojo intercambiados; `vkAllocateMemory` falla para sRGB | Tabla de formatos en `ahbprobe` (paso B) y `logcat` del wrapper |
| R8 | Media | Sincronización: espera de sync_file de 3 s al importar y rechazo de export tras 5 s | `vk_drm_syncobj.c:405-447`; `ac_linux_drm.c:477-495` | Stalls periódicos, `VK_ERROR_DEVICE_LOST`/fallo en `vkGetSemaphoreFdKHR`, FPS bajos | Medir latencia de `vkGetSemaphoreFdKHR` + `sync_wait` en `ahbprobe`; log con tag `MESA` |
| R9 | Baja-media | Fallo silencioso en importación AHB sin stride override cuando el parser falla | `radv_android.c:506-514` | Imagen cizallada sin error | Log en la rama `result != VK_SUCCESS` de `vk_android_get_ahb_layout` |
| R10 | Baja-media | `radeon_bo_metadata` sin inicializar en `radv_image_from_gralloc`/`radv_import_ahb_memory` si `ac_drm_bo_query_info` falla; `radv_GetAndroidHardwareBufferPropertiesANDROID` ignora errores | `radv_android.c:127-128, 406-412, 497-499`; `radv_amdgpu_bo.c:1545-1588` | Comportamiento errático/no determinista | Inicializar `= {0}` y propagar errores (parche propuesto) |
| R11 | Baja | Imágenes propias exportadas por dma-buf con OPTIMAL/DCC (ruta modificador/1274) ilegibles para CPU/Samsung | `radv_device.c:1887-1894` | Basura | Forzar LINEAR/`nodcc`; log de `tiling`/`modifier` recibidos por `vkCreateImage` |
| R12 | Baja | `libhardware.so`/`libnativewindow.so` no visibles en el namespace de adrenotools | NEEDED en `libvulkan_radeon.so`; los Turnip para Winlator se construyen igual con `android-stub` | El `.so` no carga | `Using fallback gralloc implementation` en logcat; si carga, este riesgo desaparece |
| R13 | Baja | Buffers protegidos (TMZ off) | `ac_gpu_info.c:1635-1638` | `PROTECTED_CONTENT` inutilizable | Irrelevante para Winlator |

---

## 7. Lo que NO se ha podido verificar (supuestos abiertos)

1. Que en el S24 FE (SM-S721B, Android 16) `hw_get_module("gralloc")` falle y se use el fallback.
2. Que el layout de `private_handle_t` de Samsung (índices 5/30/31/35/37/39/41..50) sea el mismo que en SM-S908B.
3. Que los buffers de gralloc con `GPU_FRAMEBUFFER|GPU_SAMPLED_IMAGE` sean lineales y sin compresión.
4. Qué ruta de reserva elige el wrapper y con qué `usage`.
5. Que la app instalada (0.9.1) se comporte como la fuente 0.9.6.
6. Coherencia CPU/GPU y comportamiento de `GET_GEM_CREATE_INFO`/`GEM_METADATA` en BOs importados de gralloc en sgpu.
7. Ruta concreta del wrapper para sRGB/`MUTABLE_FORMAT`.

---

## 8. Qué comprobar primero y cómo

Orden recomendado (de menor a mayor coste):

### Paso 0 (sin teléfono): instrumentación del driver (cambio propuesto, NO aplicado)

Añadir logs (por ejemplo `AC_XCLIPSE_LOGP(ANDROID_LOG_INFO, "RADV_AHB", ...)`, activos con `debug.radv_xclipse_log 1`, sin activar el nivel 2, que hace un trazado masivo por draw según `ac_xclipse_log.h:9-13`; además `radv_device_memory.c:279-280` advierte de que el log en el lado de liberación coincidió con cuelgues del teléfono en el arranque del compositor de Winlator: solo loguear en rutas de alta/importación) en:

1. `radv_GetPhysicalDeviceImageFormatProperties2` (`radv_formats.c:1409-1412`): formato Vulkan, usos, `androidHardwareBufferUsage` devuelto.
2. `radv_import_ahb_memory` (`radv_android.c:475`): `AHardwareBuffer_describe` (w, h, layers, format, usage, stride), `numFds/numInts` y los `data[]` completos, resultado y modificador/stride de `vk_android_get_ahb_layout`, `alloc_size` vs `image->size`, y si el resultado del layout fue `VK_SUCCESS`.
3. `radv_bo_from_fd`/`radv_amdgpu_winsys_bo_from_fd`: `errno`/resultado de `ac_drm_bo_import` y de `ac_drm_bo_query_info`, dominios/flags del BO.
4. `radv_CreateImage`/`radv_GetMemoryFdKHR`/`radv_create_ahb_memory`: `tiling`, `modifier`, `handleTypes`, para saber si el wrapper usa AHB, dma-buf o dmaheap.

Filtrar con `logcat -s MESA RADV_AHB` (los `mesa_loge/mesa_logw` de `u_gralloc` ya salen con tag `MESA`).

### Paso A: `ahbprobe` nativo por adb (programa a escribir; C/C++ con el NDK r29, como el resto de pruebas)

Ejecutable en `/data/local/tmp`, uid shell. Carga el driver con `dlopen(<ruta>/vulkan.quasar.so)` y `vk_icdGetInstanceProcAddr`, como en el harness de las 220 escenas.

**A1. Verdad de terreno de gralloc (sin Vulkan).** Para cada combinación de:

- formatos AHB: `R8G8B8A8_UNORM(1)`, `B8G8R8A8_UNORM(5)`, `R5G6B5(4)`, `R10G10B10A2(0x2b)`, `R16G16B16A16_FLOAT(0x16)`;
- tamaños: 64x64, 640x480, 801x601, 1024x768, 1280x720, 1366x768, 1920x1080, 1080x2340;
- usos: (a) `GPU_COLOR_OUTPUT|GPU_SAMPLED_IMAGE` (el pedido en la tarea), (b) (a)+`CPU_READ_OFTEN|CPU_WRITE_OFTEN`, (c) (a)+`CPU_WRITE_RARELY`, (d) exactamente el que devuelve nuestro driver en `androidHardwareBufferUsage` (dato del paso 0);

hacer: `AHardwareBuffer_allocate`, `AHardwareBuffer_describe`, `AHardwareBuffer_getNativeHandle` (vía `dlsym` en `libnativewindow.so`; es símbolo VNDK) y **volcar** `numFds/numInts/data[]`. Comprobar: `data[5]==0x59700795`, `data[30]/[31]` = w/h, `data[35]` = `desc.stride`, `data[37]` = formato, `data[39]` = 1, y stride en bytes (`data[45..46]`) = `desc.stride*bpp`. Para los casos con uso CPU, `AHardwareBuffer_lockPlanes` (API 29, API pública) da `rowStride`/`pixelStride` independientes del handle. Medir `lseek(fd,0,SEEK_END)` y `fstat`; leer `/sys/kernel/dmabuf/buffers/<inode>/exporter_name` si es accesible desde shell. Criterio: `stride_bytes % 256 == 0` (R4) y `size == stride*height` (indicio de lineal, R6).

**A2. Layout que verá nuestro driver.** Replicar en el propio `ahbprobe` (o simplemente ejecutar `vkAllocateMemory` con la importación) y anotar qué rama toma `u_gralloc` (Samsung/genérica) y el `rowPitch`/`modifier` resultantes; comparar con A1.

### Paso B: nuestro driver importa el AHB de gralloc y renderiza

Extensiones de dispositivo a habilitar (todas anunciadas por el driver): `VK_ANDROID_external_memory_android_hardware_buffer`, `VK_KHR_sampler_ycbcr_conversion`, `VK_KHR_external_memory`, `VK_KHR_dedicated_allocation`, `VK_EXT_queue_family_foreign`, `VK_KHR_bind_memory2`, `VK_KHR_get_memory_requirements2`, `VK_KHR_external_memory_fd`, `VK_EXT_external_memory_dma_buf`, `VK_EXT_image_drm_format_modifier` (+ `VK_KHR_image_format_list`), `VK_KHR_external_semaphore_fd`, `VK_KHR_external_fence_fd`, `VK_KHR_synchronization2`. Instancia Vulkan 1.1 o superior (memoria/semáforos externos son core).

Secuencia y structs:

1. `vkGetPhysicalDeviceImageFormatProperties2` con `VkPhysicalDeviceExternalImageFormatInfo{handleType=ANDROID_HARDWARE_BUFFER_BIT_ANDROID}`; salida `VkExternalImageFormatProperties` + `VkAndroidHardwareBufferUsageANDROID`. Anotar features (IMPORTABLE/EXPORTABLE/DEDICATED_ONLY) y el usage sugerido por formato.
2. `vkGetAndroidHardwareBufferPropertiesANDROID(device, ahb, &VkAndroidHardwareBufferPropertiesANDROID{pNext=&VkAndroidHardwareBufferFormatPropertiesANDROID})`: `format`, `externalFormat`, `formatFeatures`, `allocationSize`, `memoryTypeBits`.
3. `vkCreateImage` con `VkImageCreateInfo{ format=props.format, tiling=OPTIMAL, extent=desc.w x desc.h, usage=COLOR_ATTACHMENT|SAMPLED|TRANSFER_SRC|TRANSFER_DST, pNext=&VkExternalMemoryImageCreateInfo{handleTypes=ANDROID_HARDWARE_BUFFER_BIT_ANDROID} }`.
4. `vkGetImageMemoryRequirements2` (encadenar `VkMemoryDedicatedRequirements`).
5. `vkAllocateMemory` con `VkMemoryAllocateInfo{ allocationSize=props.allocationSize, memoryTypeIndex, pNext=&VkImportAndroidHardwareBufferInfoANDROID{buffer} -> &VkMemoryDedicatedAllocateInfo{image} }`.
6. `vkBindImageMemory2`.
7. Comandos: subir un patrón conocido con `vkCmdCopyBufferToImage` (prueba pitch y byte order sin shaders) y otro con un draw real (gradiente + tablero 8x8). Terminar con `VkImageMemoryBarrier2{srcQueueFamilyIndex=<queue>, dstQueueFamilyIndex=VK_QUEUE_FAMILY_FOREIGN_EXT}` y esperar con fence (`vkWaitForFences`) o `VkExportSemaphoreCreateInfo{SYNC_FD}` + `vkGetSemaphoreFdKHR` + `sync_wait`.
8. Lectura:
   - (i) CPU: para AHBs con uso CPU, `AHardwareBuffer_lock(CPU_READ_OFTEN)` y comparar byte a byte fila a fila con el patrón usando `rowStride` de `lockPlanes`; repetir con mapeo persistente (lock una vez, varios frames) para reproducir el X server (R3); repetir tras `DMA_BUF_IOCTL_SYNC` (mmap directo del fd).
   - (ii) Samsung GLES: `eglCreateImageKHR(EGL_NATIVE_BUFFER_ANDROID, eglGetNativeClientBufferANDROID(ahb))` -> `glEGLImageTargetTexture2DOES` -> dibujar a FBO -> `glReadPixels`.
   - (iii) Samsung Vulkan (`libvulkan.so` del sistema): importar el mismo AHB y leer/escribir.
   - Prueba inversa: Samsung escribe el patrón, nuestro driver copia `imagen -> buffer` (`vkCmdCopyImageToBuffer`) y se compara. Esto detecta swizzle/compresión (R6).
9. Repetir con el AHB reservado **por nuestro driver** (exportación): `VkExportMemoryAllocateInfo{handleTypes=AHB}` + `VkMemoryDedicatedAllocateInfo`, `vkGetMemoryAndroidHardwareBufferANDROID(VkMemoryGetAndroidHardwareBufferInfoANDROID)`, `AHardwareBuffer_describe` (usage real asignado) y volcado del handle (R1, R2).
10. Ruta dma-buf equivalente a ANB: `VkImportMemoryFdInfoKHR{DMA_BUF_BIT_EXT}` con `fd=handle->data[0]` (dup), imagen con `tiling=DRM_FORMAT_MODIFIER_EXT` y `VkImageDrmFormatModifierExplicitCreateInfoEXT{modifier=LINEAR, planeCount=1, pPlaneLayouts={offset, rowPitch}}`; `vkGetMemoryFdPropertiesKHR(DMA_BUF, fd)`.
11. Sincronización: `VkSemaphoreGetFdInfoKHR`/`VkImportSemaphoreFdInfoKHR` con un sync_fd de Samsung (`eglDupNativeFenceFDANDROID`) y medir latencias (R8).

Criterios de aceptación: importación sin error en todos los casos de A1 con uso GPU+CPU; píxeles idénticos por CPU y por Samsung GLES; `rowPitch` de RADV == `stride_bytes` del handle == `desc.stride*bpp`; `stride_bytes%256==0` o error controlado.

### Paso C: captura en la app real (WinXclipse) con la instrumentación del paso 0

Objetivo: saber, con un solo arranque de un contenedor, (1) qué ruta de reserva elige el wrapper (AHB, dmabuf o dmaheap), (2) el `usage` y formato del AHB, (3) el handle de gralloc del S24 FE, (4) si aparece `Failed to lock hardware buffer` (`logcat -s System.out`) o `Dri3` "Read modifiers 1255/1274".

### Paso D (experimentos de bajo coste si el paso C muestra que se elige AHB y falla)

- Ocultar `VK_ANDROID_external_memory_android_hardware_buffer` (`radv_physical_device.c:1251`) con una variable/propiedad para forzar la ruta dmaheap/dmabuf del wrapper, cuyo import de dma-buf de heap `system`/`system-uncached` ya se demostró (bring-up de la otra carpeta).
- Añadir al `usage` sugerido (`radv_formats.c:1411`) los bits `CPU_READ_OFTEN|CPU_WRITE_OFTEN` para AHBs 2D de 4 bpp, o en `vk_alloc_ahardware_buffer` (`vk_android.c:961-969`) forzar `CPU_WRITE_RARELY` (mecanismo que el propio comentario de `vk_android.c:868-882` usa para forzar lineal).

---

## 9. Hallazgos menores de código (para el diario de cambios)

- `radv_android.c:127-128` y `497-499`: `struct radeon_bo_metadata` sin inicializar; `radv_amdgpu_winsys_bo_get_metadata` (`radv_amdgpu_bo.c:1545-1588`) solo escribe algunos campos y sale sin tocar nada si `ac_drm_bo_query_info` falla.
- `radv_android.c:190`: resultado de `radv_BindImageMemory2` ignorado.
- `radv_android.c:184`: resultado de `radv_image_override_offset_stride` ignorado (stride en píxeles del ANB).
- `radv_android.c:406-412`: errores de `get_ahb_buffer_format_properties(2)` ignorados.
- `radv_android.c:94-123`: si `radv_AllocateMemory` falla, el fd duplicado con `os_dupfd_cloexec` no se cierra (en esa ruta el driver hace de "aplicación", así que la propiedad del fd no se transfiere; fuga menor).
- `radv_formats.c:1667-1694`: sin soporte AHB para `VkExternalBufferProperties`.
- `radv_amdgpu_bo.c:164-205`: `RADV_XCLIPSE_VA_MTYPE_DEFAULT` y `radv_xclipse_mtype()` sin uso.
- `ac_titan_regmap.h:64-73`: los comentarios indican que el slot de la mitad alta de la dirección del CB (`CB_COLOR0_BASE_EXT`) del bloque MRT de TITAN está "unmeasured" y que el 940 reutiliza este mapa (`ac_gpu_info.c:1240-1256`). No hay evidencia de que afecte a BOs importados (todos los BO de RADV usan el mismo rango VA alto y el offscreen ya funciona), pero conviene vigilarlo si se renderiza a un BO importado con VA muy alta.
- Con `b_ndebug=true` se pierden los `assert` de pitch múltiplo de 256 B (`ac_descriptors.c:712, 1476`) y de `dma_buf >= 0` (`radv_android.c:90`); un pitch inválido no llegaría al hardware solo porque `ac_surface_override_offset_stride` ya lo rechaza (`ac_surface.c:4785`), pero conviene mantener ese chequeo si se relaja algo.

---

## 10. Índice de evidencias (ruta:línea)

Build y gralloc:
- `mesa/meson.build:1121-1164` (Android + stub), `:625-631`
- `M:util/u_gralloc/meson.build:11-58`; `u_gralloc.c:22-75, 111`; `u_gralloc_fallback.c:45-124, 182-286`; `u_gralloc_internal.c:34-152`; `u_gralloc_cros_api.c:216-249`; `u_gralloc_libdrm.c:76-106`; `u_gralloc_qcom.c:155-228`
- `M:android_stub/meson.build`, `hardware_stub.cpp`, `nativewindow_stub.cpp`

Runtime Vulkan Android:
- `M:vulkan/runtime/vk_android.c:56-70, 77-137, 139-208, 304-321, 433-466, 469-626, 643-688, 713-826, 828-996, 1153-1348`
- `M:amd/vulkan/radv_android.c:33-214, 218-586`; `radv_android.h:29-34`

RADV imagen/memoria:
- `M:amd/vulkan/radv_image.c:34-67, 116-131, 217-300, 398-544, 563-687, 742-815, 817-824, 1163-1316, 1426-1547, 1770-1798`
- `M:amd/vulkan/radv_device_memory.c:75-332`; `radv_device.c:1775-1824, 1875-1975`
- `M:amd/vulkan/radv_formats.c:741-1006, 1278-1347, 1349-1480, 1667-1694`
- `M:amd/vulkan/radv_physical_device.c:356-361, 1250-1253`
- `M:amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c:207-222, 927-933, 1252-1360, 1488-1588`
- `M:amd/common/ac_linux_drm.c:107-180, 477-495, 970-996`; `subprojects/libdrm-2.4.133/amdgpu/amdgpu_bo.c:229-360`

Superficies y descriptores:
- `M:amd/common/ac_surface.c:157-190, 265-305, 597-981, 3130-3257, 3900-4041, 4165-4192, 4493-4589, 4688-4847`
- `M:amd/common/ac_descriptors.c:698-727, 1371-1410, 1460-1484`
- `M:amd/common/ac_gpu_info.c:660-680, 900-921, 1188-1321, 1630-1660, 2043-2060`; `ac_cmdbuf.c:486-670`

Sincronización:
- `M:vulkan/runtime/vk_drm_syncobj.c:405-450`; `vk_semaphore.c`, `vk_fence.c` (solo medición de rendimiento)

WinXclipse (fuente 0.9.6) y wrapper:
- `WX:java/com/winlator/cmod/xserver/extensions/DRI3Extension.java:95-187`
- `WX:java/com/winlator/cmod/xserver/extensions/PresentExtension.java:135-179`
- `WX:java/com/winlator/cmod/renderer/GPUImage.java:32-44`; `Texture.java:18, 35`
- `WX:java/com/winlator/cmod/xserver/Drawable.java:67-70, 143-164`
- `WX:cpp/winlator/gpu_image.c:86-197`
- `WX:assets/graphics_driver/libvulkan_wrapper.tar.xz` -> `libvulkan_wrapper.so` (offsets citados en la sección 5)

Otros:
- `C:\Users\marik\Documents\Codex\2026-09-11\h\proyectos\RadvXclipse-main\data\devices\SM-S926B\2026-09-06-bringup\RESULTS.md:19-26, 46-47` (import PRIME de heaps `system`/`system-uncached` y VA map: PASS en el S24+ con Android 16)
