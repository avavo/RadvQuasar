# Informe: camino de imagen Wrapper -> X server (WinXclipse) y requisitos para el driver RADV/Xclipse

Fecha: 2026-09-29. Alcance: solo analisis estatico (no se toco el telefono, no hay adb). Carpeta de trabajo: `C:\Users\marik\wxanal`.

Convencion: **[C]** = comprobado (leido en codigo fuente o en desensamblado/simbolos de los binarios). **[S]** = supuesto/inferencia, requiere prueba en el dispositivo.

---------------------------------------------------------------------------------------------------

## 0. Conclusiones clave

1. **Wrapper por defecto [C]**: `wrapper-default` (`Container.java:39`, `DEFAULT_GRAPHICS_DRIVER = "wrapper-default"`), extraido de `graphics_driver/wrapper-default.tzst` (`XServerDisplayActivity.java:4511-4529`, `4819-4831`). Solo si hay transcode BCN se sustituye por `wrapper-transcode.tzst` (`4490-4515`). Elegir un driver Xclipse propio **no cambia el Wrapper**: solo anade tres variables de entorno (`XclipseDriverManager.java:329-347`, llamado en `XServerDisplayActivity.java:4580-4583`).
2. **El driver se carga via libadrenotools, no como ICD [C]**: `vulkan_library_init` (0x10e230 en `libvulkan_wrapper.so`) llama `adrenotools_open_libvulkan(RTLD_NOW, feat=1|3, tmp=<ADRENOTOOLS_DRIVER_PATH>+"temp", hooks=ADRENOTOOLS_HOOKS_PATH, driverDir, ADRENOTOOLS_DRIVER_NAME, ADRENOTOOLS_REDIRECT_DIR, NULL)`. libadrenotools carga `/system/lib64/libvulkan.so` (cargador de Android) en un namespace aislado y su hook intercepta cualquier `dlopen` de `vulkan.*` para cargar `<driverDir><libraryName>`. **Consecuencia: el driver debe ser un modulo HAL de Vulkan (simbolo `HMI`, id `"vulkan"`, `open("vk0")`)**, no solo `vk_icdGetInstanceProcAddr`.
3. **Quien reserva la imagen [C]**: el **Wrapper**, en el proceso invitado, con `AHardwareBuffer_allocate` (gralloc del sistema), NO el X server ni el driver. Descriptor (modo directo): `width/height = imageExtent`, `layers=1`, `format = HAL 5 (BGRA_8888)` para B8G8R8A8, `usage = 0x333` (CPU_READ_OFTEN | CPU_WRITE_OFTEN | GPU_SAMPLED_IMAGE | GPU_COLOR_OUTPUT). En modo `IMAGE_BLIT` el formato AHB es `1` (R8G8B8A8_UNORM), mismo usage.
4. **Como se comparte [C]**: `socketpair(AF_UNIX,SOCK_STREAM)` + `AHardwareBuffer_sendHandleToUnixSocket`; el extremo del socket viaja en `xcb_dri3_pixmap_from_buffers` (SCM_RIGHTS) con **modifier magico 1255**; handshake de 1 byte; el X server Java hace `AHardwareBuffer_recvHandleFromUnixSocket` + `AHardwareBuffer_lock(CPU_WRITE_OFTEN=0x30)` una vez y nunca `unlock`.
5. **Como se compone en pantalla [C]**: NO hay EGLImage ni muestreo de la AHB. En cada `Present` el X server hace un **`memcpy` por CPU** del pixmap (memoria mapeada de la AHB) al `Drawable` de la ventana; el hilo GL sube ese buffer con `glTexSubImage2D(GL_BGRA)` y GLES del sistema (Xclipse/Samsung) lo dibuja en la SurfaceView. El driver RADV solo necesita dejar los pixeles correctos y **visibles a la CPU** en la AHB cuando el fence se senala.
6. **Lo que RADV debe hacer, en orden de importancia [C]**: (a) ser un HAL cargable por adrenotools; (b) `VK_ANDROID_external_memory_android_hardware_buffer`: consulta de formato con `handleType=AHB` (exigiendo `IMPORTABLE`), `vkCreateImage` con `VkExternalMemoryImageCreateInfo{AHB}`, `vkAllocateMemory` con `VkImportAndroidHardwareBufferInfoANDROID + VkMemoryDedicatedAllocateInfo`; (c) importar dma-buf (`VK_KHR_external_memory_fd` + `VK_EXT_external_memory_dma_buf`) y exportar fd opaco/AHB para el backend de memoria host-visible ("placed") del Wrapper; (d) `fence` = datos visibles a la CPU sin barrera de cola EXTERNAL.
7. **Hallazgo critico en el arbol RADV del usuario [C]** (`mesa-dev-20260915/src/amd/vulkan/radv_image.c:1377-1385`): para imagenes con handle AHB, `radv_image_create` **sale antes de calcular el layout**; el layout se calcula al importar la memoria (`radv_android.c:644-660`, `radv_image_create_layout` con `bo_metadata` del BO). Con una AHB de gralloc Samsung (sin metadata AMD) el resultado depende de `buffer_get_metadata` del winsys SGPU y de que el pitch de RADV coincida con el `stride` de gralloc. **Esto es lo primero que hay que medir** (prueba T3/T4 de `vk_ahb_probe`).
8. **Modo IMAGE_BLIT probable con Samsung [S]**: para formato HAL 5 la funcion runtime `vk_common_GetAndroidHardwareBufferPropertiesANDROID` del Wrapper cae en `u_gralloc`, que probablemente no entiende el handle de gralloc Samsung -> "Failed to get ahardware buffer properties, blitting" -> `IMAGE_BLIT`. En ese modo la AHB es R8G8B8A8 y el X server (que sube como GL_BGRA) mostrara **R/B intercambiados** salvo que se use la opcion "Swap Red/Blue" (existe en `VideoConfigDialog`).
9. **Via de escape sin AHB [C]**: en Ajustes, `use_dri3` desmarcado -> `MESA_VK_WSI_DEBUG=sw` (`XServerDisplayActivity.java:4425-4426`). El Wrapper entonces usa imagen CPU lineal + `xcb_put_image` (MIT-SHM anuncia `shared_pixmaps=0`). Ideal para el primer "se ve algo en pantalla".
10. Entregables de prueba compilados con NDK r29 (no ejecutados): `tools\ahb_probe(.c)` (solo plataforma) y `tools\vk_ahb_probe(.c)` (reproduce las llamadas del Wrapper contra el driver; modos `--lib`, `--hal`, `--system` para comparar con el driver Samsung de serie).

---------------------------------------------------------------------------------------------------

## 1. Metodo, herramientas y limites

* Extraccion con `tar` de Windows (bsdtar 3.8.1 con libzstd 1.5.5): **los .tzst y el .tar.xz se extrajeron bien** a `C:\Users\marik\wxanal\ex\<nombre>\`.
* Los `libvulkan_wrapper.so` **conservan `.symtab` y DWARF** (`llvm-readelf -S`: `.debug_info` 8 MB), por lo que se pudo desensamblar por nombre de simbolo (`llvm-objdump --disassemble-symbols`). Scripts de apoyo en `wxanal\`: `syms.py`, `d.py` (desensamblado anotado con cadenas), `findimm.py`, `annot.py`. Desensamblados en `wxanal\a-wrapper-default-*.txt`.
* Limites: `app\src\main\assets\imagefs.tzst` (134 B) y `proton-9.0-arm64ec.txz` (133 B) son **punteros Git LFS** (232 MB / ...): no se pudo inspeccionar el imagefs base (libxcb, libdrm stub, cargador de Vulkan bionic). No se ejecuto nada en el telefono.
* Binarios analizados (sha256 abreviado): `wrapper-default` 18.861.352 B `f0678ab5da70...`; `wrapper-transcode` 19.021.832 B; `wrapper` (cmod-v1) 27.317.184 B; `wrapper-kirimu` 3.717.680 B; `wrapper-ld24` 18.469.888 B; `wrapper-ref4ik-v6` 19.020.352 B; `libvulkan_wrapper.tar.xz` 18.454.184 B. **`libvulkan_wrapper.tar.xz` no esta referenciado en ningun `.java`/`.cpp`** (Grep de `libvulkan_wrapper`: solo `CustomWrapperManager.java:77,104` y comentario en `XclipseDriverManager.java:336`) -> asset muerto [C].

---------------------------------------------------------------------------------------------------

## 2. Que Wrapper se usa

| Situacion | Evidencia |
|---|---|
| Defecto | `Container.java:39` `DEFAULT_GRAPHICS_DRIVER = "wrapper-default"`; `normalizeGraphicsDriver` `Container.java:158-174` (`wrapper-bcn`/`wrapper-xclipse` -> `wrapper-default`) |
| Extraccion | `XServerDisplayActivity.java:4511-4529` (`TarCompressorUtils.extract(ZSTD, assetPath, rootDir)`); mapeo `wrapper-default`->`wrapper-default.tzst`, `wrapper-cmod-v1`->`wrapper.tzst`, `wrapper-ludashi-2-4`->`wrapper-ld24.tzst`, otro->`graphics_driver/<id>.tzst` (`4819-4831`) |
| Transcode BCN (RE3 etc.) | `provenTranscodePair` (`4490-4491`) fuerza `wrapper-transcode.tzst` + `leegao_bcn_transcode.tzst` |
| Wrapper de usuario | `CustomWrapperManager.java` (`contents/wrappers/wrapper-*.tzst|.so`, exige `usr/lib/libvulkan_wrapper.so`, lineas 70-110) |
| Driver Xclipse personalizado | `DefaultVersion.WRAPPER = "System"` (`DefaultVersion.java:7`) = sin variables ADRENOTOOLS (usa `/system/lib64/libvulkan.so`). Si `version != System`: `XclipseDriverManager.setDriverById` pone `ADRENOTOOLS_DRIVER_PATH=<files>/imagefs/contents/xclipse-drivers/<id>/`, `ADRENOTOOLS_HOOKS_PATH=<imagefs>/usr/lib`, `ADRENOTOOLS_DRIVER_NAME=<meta.json libraryName>` (`XclipseDriverManager.java:329-347`) |
| Formato del paquete de driver | ZIP con `meta.json` (`name`, `libraryName`, `driverVersion`) y el `.so` (`XclipseDriverManager.java:254-315`) |

El paquete `wrapper-default.tzst` contiene: `usr/lib/{libvulkan_wrapper.so, libadrenotools.so, libmain_hook.so, libhook_impl.so, libgsl_alloc_hook.so, libfile_redirect_hook.so}` y `usr/share/vulkan/icd.d/wrapper_icd.aarch64.json` (`library_path: libvulkan_wrapper.so`, `api_version 1.3.289`) [C]. `VK_ICD_FILENAMES` apunta a ese JSON (`XServerDisplayActivity.java:4428`).

Diferencias entre binarios [C] (matriz completa en `wxanal\matrix.txt`): solo `wrapper-default` contiene `Samsung (Xclipse)` y `Faking VK_EXT_dynamic_rendering_unused_attachments for Xclipse`. Los cuatro "modernos" (default, transcode, ref4ik, kirimu) tienen `WRAPPER_RESOURCE_TYPE`, `WRAPPER_DMAHEAP_CACHED`, `WRAPPER_BLIT`, los backends `AHardwareBuffer/DMABUF/opaque fd/auto`. `wrapper` (cmod-v1) y `wrapper-ld24` **no** tienen los backends de memoria (`Emulating vkAllocateMemory`).

---------------------------------------------------------------------------------------------------

## 3. Como el Wrapper carga el driver (adrenotools) [C]

`vulkan_library_init` (0x10e230) en `wrapper-default`:

```
driver_path = getenv("ADRENOTOOLS_DRIVER_PATH");  redirect = getenv("ADRENOTOOLS_REDIRECT_DIR");
name = getenv("ADRENOTOOLS_DRIVER_NAME");         hooks = getenv("ADRENOTOOLS_HOOKS_PATH") ?: "$PREFIX/lib";
if (driver_path && hooks && stat(driver_path)==0) {
    tmp = driver_path + "temp"; mkdir(tmp, 0770);
    lib = adrenotools_open_libvulkan(2 /*RTLD_NOW*/, redirect ? 3 : 1 /*CUSTOM[|FILE_REDIRECT]*/, tmp, hooks, driver_path, name, redirect, NULL);
} else lib = dlopen("/system/lib64/libvulkan.so", RTLD_NOW);
dlsym(lib, "vkCreateInstance" | "vkGetInstanceProcAddr" | "vkEnumerateInstanceVersion" | "vkEnumerateInstanceExtensionProperties" | "vkEnumerateInstanceLayerProperties");
```

* Esos 5 simbolos se resuelven **en el cargador de Android** (libvulkan.so), no en el driver. El cargador de Android busca el HAL con `hw_get_module("vulkan")` y libadrenotools desvia la carga (`libhook_impl.so`: `hook_android_dlopen_ext`, cadenas `vulkan.`, `hook_android_dlopen_ext: loading custom driver: %s%s`, `libdl_android.so`, `__loader_android_create_namespace`, `__loader_android_link_namespaces_all_libs`, namespace `adrenotools-libvulkan`) [C].
* `libgsl_alloc_hook`/`/dev/kgsl-3d0` son solo Adreno y solo se aplican con `ADRENOTOOLS_DRIVER_GPU_MAPPING_IMPORT` (feat=4), que el Wrapper **no** pide (feat es 1 o 3) [C].
* `libadrenotools.so`, `libmain_hook.so`, etc. llevan `RUNPATH` a `com.winlator.cmod` (irrelevante: `LD_LIBRARY_PATH` incluye `imagefs/usr/lib`, `BionicProgramLauncherComponent.java:507`) [C].
* **Requisito para RADV [C+S]**: exportar `HMI` (`hw_module_t` con `id="vulkan"`, `methods->open` que devuelva `hwvulkan_device_t{EnumerateInstanceExtensionProperties, CreateInstance, GetInstanceProcAddr}`). Mesa lo hace en `radv_android.c` (existe en su arbol). Comprobar con `vk_ahb_probe --hal`. Tambien [S]: las dependencias del `.so` (p. ej. `/vendor/lib64/libdrm_sgpu.so`, segun su `RADV_SGPU_PORT_MAP.md`) deben ser resolubles desde el namespace de la app; hoy sus pruebas de nivel 1 se hicieron con `uid=2000` (shell), no como app.

---------------------------------------------------------------------------------------------------

## 4. Lo que el Wrapper importa, exige y lee

### 4.1 Librerias e importaciones (wrapper-default, `llvm-readelf -d/--dyn-syms`) [C]

NEEDED: `libcutils, libhardware, liblog, libnativewindow, libsync, libadrenotools, libm, libxcb, libX11-xcb, libxcb-dri3, libxcb-present, libxcb-sync, libxcb-randr, libxcb-shm, libdrm, libdl, libc`.

* AHardwareBuffer: `AHardwareBuffer_allocate, _describe, _acquire, _release, _isSupported, _getNativeHandle, _sendHandleToUnixSocket`. (No importa `_lock`, `_recvHandle...`, `eglGetNativeClientBufferANDROID`.)
* xcb: `xcb_dri3_{query_version,open,open_reply_fds,get_supported_modifiers,pixmap_from_buffer_checked,pixmap_from_buffers_checked}`, `xcb_present_{query_version,query_capabilities,select_input,pixmap}`, `xcb_sync_{create,trigger,reset,await,destroy}_fence`, `xcb_shm_*`, `xcb_put_image`, `xcb_randr_*`, `socketpair`, `shmget/shmat/shmdt` (SysV via libandroid-sysvshm).
* libdrm: `drmSyncobj*`, `drmGetDevices2`, `drmIoctl` (no usados para presentar: `wsi_device_init` recibe `drm_fd=-1`).
* `hw_get_module` (gralloc via `u_gralloc`), `property_get`, `adrenotools_open_libvulkan`.
* Al iniciar el dispositivo fisico (`enumerate_physical_device` 0x116a04): abre `/dev/dma_heap/system-uncached` (por defecto) o `/dev/dma_heap/system` si `WRAPPER_DMAHEAP_CACHED!=0` (flags `O_CLOEXEC`), y si falla `/dev/ion` (0x117390-0x1173f8).

### 4.2 Extensiones Vulkan que el Wrapper pide al driver base (`wrapper_CreateDevice` 0x104ca0, cada una solo si el driver la anuncia) [C]

`VK_KHR_external_fence, external_semaphore, external_memory, external_fence_fd, external_semaphore_fd, external_memory_fd, dedicated_allocation, VK_EXT_queue_family_foreign, VK_KHR_maintenance1/2, image_format_list, swapchain, timeline_semaphore, VK_EXT_external_memory_host, VK_EXT_external_memory_dma_buf, VK_EXT_image_drm_format_modifier, VK_ANDROID_external_memory_android_hardware_buffer, VK_EXT_device_fault (opcional)`.
Instancia (`wrapper_CreateInstance` 0x10d920): `VK_KHR_get_physical_device_properties2, VK_KHR_surface, VK_KHR_external_{fence,memory,semaphore}_capabilities` si el driver las tiene.
El Wrapper **emula/finge** lo que falte: push_descriptor, nullDescriptor, maintenance5 (`Faking VK_KHR_maintenance5 (base driver lacks it)`), etc. Hay cuirks por `driverID`: 8 (Qualcomm), 9 (ARM), 21 (Samsung); **RADV=3 no dispara ninguno** [C].

### 4.3 Variables de entorno que lee (`wxanal\matrix.txt`)

`WRAPPER_RESOURCE_TYPE` (auto|dmabuf|ahb; Winlator la pone desde `resourceType`, `XServerDisplayActivity.java:4611`), `WRAPPER_DMAHEAP_CACHED`, `WRAPPER_DISABLE_PLACED` (Winlator la pone a 1 si `BOX64_MMAP32=1` y no es arm64ec, `BionicProgramLauncherComponent.java:472-473`), `WRAPPER_BLIT` (fuerza IMAGE_BLIT), `WRAPPER_MAX_IMAGE_COUNT` (`4610`, `2405`), `WRAPPER_DISABLE_PRESENT_WAIT` (`4636`), `WRAPPER_VK_VERSION` (`4596`), `WRAPPER_EXTENSION_BLACKLIST` (`4597`), `WRAPPER_DEVICE_NAME/ID`, `WRAPPER_VENDOR_ID`, `WRAPPER_DRIVER_ID` (suplantacion), `WRAPPER_VMEM_MAX_SIZE`, `WRAPPER_NO_PATCH_OPCONSTCOMP` (`4619`), `WRAPPER_EMULATE_BCN`/`BCN_*` (capa BCN), `WRAPPER_SAFE_CREATE_DEVICE`, `WRAPPER_EMULATE_PUSH_DESCRIPTOR`, `WRAPPER_DEVICE_FAULT`, `WRAPPER_DIAG/_FILE/_APPID`, `WRAPPER_LOG_LEVEL` (tokens separados por coma: `info,error,shader,validation,bcn,apidump`), `WRAPPER_LOG_FILE` (`stdout` o fichero; por defecto `/sdcard/wrapper/logs/`), `WRAPPER_LAYER_PATH`, `WRAPPER_CACHE_PATH` (`BionicProgramLauncherComponent.java:520-521`), `ADRENOTOOLS_*`, `MESA_VK_WSI_DEBUG` (tabla @0x270470: `buffer=1, sw=2, noshm=4, linear=8, dxgi=0x10, nowlts=0x20, blit=0x100, forcesync=0x200`), `MESA_VK_WSI_PRESENT_MODE`, `MESA_VK_WSI_HEADLESS_SWAPCHAIN`, `MESA_VK_ENABLE_SUBMIT_THREAD`, `vblank_mode`, `PREFIX`.
Nota: con `WRAPPER_LOG_LEVEL=info,error` y `WRAPPER_LOG_FILE=stdout` el Wrapper imprime que camino usa: "Creating blit context for ...", "Allocating memory for %dx%d image ...", "Failed to get ahardware buffer properties, blitting", "Using {AHardwareBuffer|DMABUF|opaque fd|auto} memory backend".

---------------------------------------------------------------------------------------------------

## 5. Camino exacto de una imagen (de DXVK a la pantalla)

```
DXVK/Wine (invitado bionic) --> libvulkan.so.1 --> libvulkan_wrapper.so (ICD del JSON)
   --> [adrenotools] --> /system/lib64/libvulkan.so --> HAL "vulkan.<x>.so" = NUESTRO driver
Swapchain (X11 surface):  x11_surface_create_swapchain (0x197d70)
   sw==0 : image_type = ANDROID(3)   ;  sw==1 (MESA_VK_WSI_DEBUG=sw) : image_type = CPU + xcb_put_image
```

### 5.1 Del lado del Wrapper (DRI3 modo AHB) [C]

1. `wsi_swapchain_init` (0x1908b8) -> `wsi_get_android_blit_type` (0x195e60):
   * `WRAPPER_BLIT!=0` o `MESA_VK_WSI_DEBUG=blit` o `driverID==9 (ARM)` -> `IMAGE_BLIT (2)`.
   * Si no, sonda: `AHardwareBuffer_allocate({500,500,1,fmt=5,usage=0x333})`; `vkGetAndroidHardwareBufferPropertiesANDROID` (**del runtime Mesa del propio Wrapper** = `vk_common_GetAndroidHardwareBufferPropertiesANDROID` 0x18e8fc, no del driver); `vkGetPhysicalDeviceImageFormatProperties2` con `VkPhysicalDeviceExternalImageFormatInfo{handleType=0x400}` y `format` = el que devolvio la anterior, `2D, OPTIMAL, usage=SAMPLED|COLOR_ATTACHMENT (0x14), flags=0`, exigiendo `externalMemoryFeatures & IMPORTABLE(4)`. Cualquier fallo -> `IMAGE_BLIT`. Todo bien -> `NO_BLIT (0)`.
   * `get_ahb_buffer_format_properties2` (0x18eafc): formato HAL 1/2->R8G8B8A8 (37), 3->R8G8B8, 4->R5G6B5, 0x16->R16G16B16A16F, 0x2b->A2B10G10R10, 0x30-0x35 profundidad; **HAL 5 (BGRA) no esta en la tabla -> usa `u_gralloc_get_buffer_basic_info`**; si falla devuelve `VK_ERROR_INVALID_EXTERNAL_HANDLE` [C]. Que falle con gralloc Samsung es [S].
2. `wsi_configure_android_image` (0x196054): `AHardwareBuffer_Desc{width,height=imageExtent, layers=imageArrayLayers, format, usage=0x333}`. Formatos de swapchain admitidos: B8G8R8A8_UNORM/SRGB->5, R5G6B5->4, A2B10G10R10->0x2b (otro: `assert`). `NO_BLIT`: imagen con `handleTypes=AHB (0x400)`; `IMAGE_BLIT`: formato AHB=1.
3. `wsi_create_image` (0x191294): `AHardwareBuffer_allocate(desc, &image->ahardware_buffer)` -> `vkCreateImage` (via `wrapper_CreateImage` -> driver) -> crea memoria:
   * **NO_BLIT** (`wsi_create_ahardware_buffer_image_mem` 0x196584): `VkImageCreateInfo{2D, format=swapchain, tiling=OPTIMAL, usage=swapchain, mip=1, layers=1, samples=1}` + `VkExternalMemoryImageCreateInfo{0x400}` + `VkImageCreateInfo.pNext` con `WSI_IMAGE_CREATE_INFO_MESA`; memoria = `vkAllocateMemory{allocationSize=lseek(fd0,SEEK_END), memoryTypeIndex=DEVICE_LOCAL, pNext=VkImportAndroidHardwareBufferInfoANDROID{ahb} -> VkMemoryDedicatedAllocateInfo{image}}` (`wrapper_AllocateMemory` la **pasa tal cual al driver** porque detecta esos sTypes, 0x10c754); `image->drm_modifier = 1255`, `num_planes = 1`.
   * **IMAGE_BLIT** (`wsi_create_ahardware_buffer_blit_context` 0x196244): imagen de render normal (memoria de dispositivo) + **imagen "blit" LINEAR, `TRANSFER_DST`, formato = el de la AHB (R8G8B8A8_UNORM 37), con `VkExternalMemoryImageCreateInfo{AHB}` e import de la AHB con imagen dedicada**; en cada present se ejecuta `vkCmdBlitImage(src OPTIMAL TRANSFER_SRC -> dst TRANSFER_DST, NEAREST)` (`wsi_finish_create_blit_context` 0x1939a8: barreras `TRANSFER -> BOTTOM_OF_PIPE`, `queueFamily = IGNORED`, **sin transferencia EXTERNAL/FOREIGN**); tambien `modifier = 1255`.
4. `x11_image_init` (0x198fe0): como `modifier != INVALID` y hay AHB: `socketpair(1,1,0)`, `AHardwareBuffer_sendHandleToUnixSocket(ahb, sv[0])`, se manda `sv[1]` en `xcb_dri3_pixmap_from_buffers_checked(window, pixmap, num_buffers=1, w, h, stride=0, offset=0, ..., depth, bpp=32, modifier=1255)`, `xcb_flush`, `read(sv[0],1 byte)` de ack y cierre. Ademas `xcb_sync_create_fence`+`trigger` por imagen.
5. Present (`x11_manage_present_queue` 0x1993e8): espera **por CPU** el fence de la GPU (`wait fence`), `xcb_sync_reset_fence`, `xcb_present_pixmap(...)`, `xcb_flush`. No hay barrera `EXTERNAL`; la visibilidad depende de que el fence signifique "L2 escrita a memoria".

### 5.2 Del lado del X server Java/nativo [C]

* Extensiones registradas: `BIG-REQUESTS, MIT-SHM, DRI3, Present, SYNC` (`XServer.java:282-288`). Sin RANDR (el Wrapper lo tolera).
* DRI3 anuncia version **1.0** (`DRI3Extension.java:65-77`), `Open` responde sin fd (`79-93`), pero implementa `PixmapFromBuffer` (2) y `PixmapFromBuffers` (7) (`95-157`). En `115-157`: `modifiers == 1255` -> `pixmapFromHardwareBuffer` (`145-148`, `159-169`); `modifiers == 1274` -> `pixmapFromFd` (mmap del fd, `149-152`, `171-187`); otro -> `BadMatch`. **1274 no lo genera ningun Wrapper del repositorio** (busqueda de la constante en los 7 binarios: 1255 aparece en `wsi_create_ahardware_buffer_*`, 1274 en ninguno) [C]; el camino dma-buf/fd del X server es codigo heredado.
* `GPUImage(int fd)` (`GPUImage.java:32-44`) -> nativo `hardwareBufferFromSocket` (`gpu_image.c:103-121`): `write(fd,1 byte)`; `AHardwareBuffer_recvHandleFromUnixSocket`. `lockHardwareBuffer` (`155-197`): `AHardwareBuffer_lock(CPU_WRITE_OFTEN)` (**0x30, sin READ, nunca se hace unlock**), `AHardwareBuffer_describe` -> `stride` en pixeles, buffer directo de `stride*height*4` bytes. Se crea `Drawable(pixmapId, stride, height, depth)` con `setTexture(gpuImage)` (`DRI3Extension.java:159-169`, `Drawable.java:67-70`: `data = virtualData`).
* `GPUImage(short,short)` (`gpu_image.c:86-101`: `usage = GPU_SAMPLED_IMAGE|CPU_WRITE_OFTEN = 0x130`, formato HAL 5) solo se usa en `GPUImage.checkIsSupported()` (8x8) al crear el contexto GL (`GLRenderer.java:110`, `GPUImage.java:97-103`).
* `Present.PresentPixmap` (`PresentExtension.java:135-165`): `content.copyArea(...)` = `Drawable.copyArea` (`Drawable.java:143-164`) -> `memcpy` nativo fila a fila (`drawable.c:96-122`) desde la memoria de la AHB al `ByteBuffer` de la ventana; luego `PresentIdleNotify` y `PresentCompleteNotify` **inmediatos** (`163-164`); `wait_fence` ignorado; pacing por `enforceFrameRate` (`202-240`). El comentario `175-179` confirma que se abandono el camino "AHB muestreada por GLES" porque generaba tearing.
* Composicion: `GLRenderer.renderDrawable` (`GLRenderer.java:339-384`) -> `Texture.updateFromDrawable` (`Texture.java:96-142`): `glTexSubImage2D(..., GLES11Ext.GL_BGRA, GL_UNSIGNED_BYTE, buffer)`; shader con uniforme `swapRB` (`WindowMaterial.java:30-35`, opcion "Swap Red/Blue"). Todo con GLES2/3 del sistema (`CMakeLists.txt:75-85`, `EGL GLESv2 GLESv3`). Las ventanas nunca son `GPUImage` (`new GPUImage(` solo aparece en `DRI3Extension.java:161` y `GPUImage.java:99`).
* El fd llega por SCM_RIGHTS (`xconnector_epoll.c:142-180`, `ClientSocket.java`).

### 5.3 Formatos/flags resumidos

| Elemento | Valor |
|---|---|
| AHB (modo directo) | `w x h`, layers 1, formato HAL 5 (BGRA_8888), usage `0x333` (Wrapper). Hijo X server bloquea con `0x30` |
| AHB (IMAGE_BLIT) | igual, formato 1 (R8G8B8A8_UNORM) |
| Sonda | 500x500, HAL 5, `0x333` |
| VkImage directo | 2D, OPTIMAL, B8G8R8A8_UNORM/SRGB, `VkExternalMemoryImageCreateInfo{ANDROID_HARDWARE_BUFFER (0x400)}` |
| VkImage blit | 2D, **LINEAR**, R8G8B8A8_UNORM, usage `TRANSFER_DST`, ext AHB |
| Import | `VkImportAndroidHardwareBufferInfoANDROID` + `VkMemoryDedicatedAllocateInfo` |
| DRI3 | `PixmapFromBuffers`, modifier **1255**, 1 fd (socket), stride/offset 0 (el servidor ignora y usa `describe`) |
| Sincronizacion | `vkWaitForFences` CPU antes de `xcb_present_pixmap`; X server responde idle/complete al instante |

### 5.4 Otros caminos que el Wrapper puede tomar

* **`MESA_VK_WSI_DEBUG=sw`** (Ajustes "Use DRI3" desmarcado): `image_type=CPU`; el X server anuncia MIT-SHM con `shared_pixmaps=0` (`MITSHMExtension.java:55-67`) -> el Wrapper cae a memoria host-visible + `xcb_put_image` (implementado en el X server). No usa AHB/dma-buf en el swapchain [C para el codigo, S para el comportamiento exacto].
* **Backends de memoria host-visible (arm64ec: emulacion "placed")** [C]: `wrapper_AllocateMemory` (0x10c6e8) *reemplaza* `vkAllocateMemory` de tipos HOST_VISIBLE (si hay feature/extension `map_memory_placed` habilitada por Wine) por: `auto` = **dmaheap -> ahb -> opaque fd**. `dmaheap` (0x10cd5c): `ioctl(dma_heap_fd, DMA_HEAP_IOCTL_ALLOC=0xC0184800, {len=allocationSize, fd_flags=O_RDWR|O_CLOEXEC})` (reintenta EAGAIN/EINTR; si falla, `ION_IOC_NEW_ALLOC 0xC0184900`), `vkGetMemoryFdPropertiesKHR(DMA_BUF)`, `vkAllocateMemory` con `VkImportMemoryFdInfoKHR{DMA_BUF, dup(fd)}`. `ahb` (0x10cb74): `VkExportMemoryAllocateInfo{0x400}` + `vkGetMemoryAndroidHardwareBufferANDROID` (del driver). `opaque` (0x10d004): `VkExportMemoryAllocateInfo{OPAQUE_FD}` + `vkGetMemoryFdKHR`. `MapMemory2KHR` hace `lseek(fd,0,SEEK_END)` y `mmap(PROT_READ|WRITE, MAP_SHARED|MAP_FIXED, fd)`. Esto afecta a **todas** las asignaciones host-visible del juego, no solo a la presentacion.

---------------------------------------------------------------------------------------------------

## 6. Lista minima que debe soportar RADV y consecuencia si falta

| # | Requisito | Quien lo usa | Si falta |
|---|---|---|---|
| A1 | **HAL cargable**: `HMI` (`id="vulkan"`), `open("vk0")`; `.so` y dependencias resolubles en el namespace de adrenotools desde la app | `adrenotools_open_libvulkan`/hook `vulkan.*` | `vulkan_library_init` cae a `/system/lib64/libvulkan.so` o `dlerror`; el juego usa el driver Samsung o no arranca. `vk_ahb_probe --hal` |
| A2 | `vkCreateInstance`/dispositivo con la lista de 4.2 (`external_memory`, `_fd`, `dedicated_allocation`, `sampler_ycbcr`, `queue_family_foreign`...) | `wrapper_CreateDevice` | Extension ausente = funcionalidad ausente (el Wrapper no falla por casi ninguna, salvo lo indicado abajo) |
| A3 | `VK_ANDROID_external_memory_android_hardware_buffer` (solo si `DETECT_OS_ANDROID` y `ANDROID_API_LEVEL>=26`: `radv_physical_device.c:743-744`, `radv_android.h:29-34`) | swapchain DRI3 (ambos modos) | Sin ella, `vkAllocateMemory(import AHB)` falla -> "Failed to allocate image memory" -> **`vkCreateSwapchainKHR` falla** (pantalla negra / DXVK sin swapchain). Salida: `use_dri3=off` (modo sw) |
| A4 | `vkGetPhysicalDeviceImageFormatProperties2` con `handleType=AHB`: BGRA8 UNORM/SRGB, 2D, OPTIMAL, `SAMPLED|COLOR_ATTACHMENT`, `IMPORTABLE`; (y R8G8B8A8 LINEAR `TRANSFER_DST` para el modo blit) | `wsi_get_android_blit_type` | Sin `IMPORTABLE` -> el Wrapper elige IMAGE_BLIT (y el blit tambien necesita import). RADV: `radv_formats.c:1104-1122` da `DEDICATED_ONLY|IMPORTABLE` (+`EXPORTABLE` si `radv_android_gralloc_supports_format`) |
| A5 | `vkCreateImage` con `VkExternalMemoryImageCreateInfo{AHB}`; imagen LINEAR y OPTIMAL | swapchain | `VK_ERROR_FORMAT_NOT_SUPPORTED`/fallo de swapchain |
| A6 | **Import de AHB con imagen dedicada** correcto: layout (tiling y **pitch**) coincidente con el `stride` de gralloc; `alloc_size >= image->size` | `wsi_create_ahardware_buffer_*_mem` | Imagen desplazada/mosaico en Winlator, o `VK_ERROR_INVALID_EXTERNAL_HANDLE` (`radv_android.c:657-661`) -> "Failed to allocate image memory" |
| A7 | GPU->CPU visible al senalar el fence, **sin** barrera EXTERNAL/FOREIGN (write-back de L2 al final del submit; memoria importada cacheada) | X server lee por CPU | Imagen vieja/cero/mosaico intermitente (sintoma: T3 `guess_pitch`: "todo a 0" o diferencias aleatorias) |
| B1 | `VK_KHR_external_memory_fd` + `VK_EXT_external_memory_dma_buf`: `vkGetMemoryFdPropertiesKHR(DMA_BUF)` + import de dma-buf de `/dev/dma_heap/system-uncached` (o `system`), HOST_VISIBLE, mmap del fd coherente con GPU | backend `dmaheap` (defecto `auto`) | Cae a `ahb`, luego `opaque`; si ninguno funciona `vkAllocateMemory` de memoria host-visible falla -> el juego falla. Sus logs `data\devices\SM-S926B\2026-09-06-bringup\prime-system-uncached.log` ya demuestran PRIME import de esos heaps (como `uid=2000`, "import only; no GPU access tested") |
| B2 | `vkGetMemoryFdKHR(OPAQUE_FD)` con fd mmap-able + `lseek(SEEK_END)` valido | backend `opaque` | idem |
| B3 | `vkGetMemoryAndroidHardwareBufferANDROID` y export AHB (blob) | backend `ahb` (solo `resourceType=ahb` o segundo en `auto`) | idem |
| C1 | Formato de swapchain en el driver: B8G8R8A8 (UNORM/SRGB), opc. A2B10G10R10 y R5G6B5 | X11 formats -> `to_ahardware_buffer_format` | assert/fallo del swapchain con otros formatos |
| C2 | `vkCmdBlitImage` a LINEAR R8G8B8A8 (BLIT_DST lineal) | modo IMAGE_BLIT | sin blit, sin imagen |
| D1 | `VK_KHR_swapchain` NO es necesario en el driver (el Wrapper implementa WSI) | - | - |

Lo que **no** hace falta: extensiones de superficie/swapchain nativas, `VK_EXT_image_drm_format_modifier` (el Wrapper usa AHB, no modificadores DRM, aunque lo habilita si existe), `VK_KHR_external_semaphore_fd` (opcional; sync entre procesos es por CPU), EGL/GLES del driver (la composicion es del sistema).

### 6.1 Lo que dice el arbol RADV del usuario (`radv-xclipse940\mesa-dev-20260915\src\amd\vulkan`) [C]

* `radv_android.c:543-578` `radv_GetAndroidHardwareBufferPropertiesANDROID`: `allocationSize = lseek(dma_buf,SEEK_END)`, `memoryTypeBits = todos & ~memory_types_32bit`; exige `usage & GPU_*`.
* `radv_android.c:623-682` `radv_import_ahb_memory`: `device->ws->buffer_from_fd(dma_buf)` + (si hay `mem->image`) `buffer_get_metadata` -> `radv_image_create_layout(... bo_metadata ...)`; `alloc_size < mem->image->size` => `VK_ERROR_INVALID_EXTERNAL_HANDLE`.
* `radv_image.c:1377-1385`: imagenes con handle AHB **no calculan layout al crearse**; solo `ahb_format`. Layout diferido al import.
* `radv_image.c:571-573`: `radv_patch_surface_from_metadata`: **si `bo_metadata` existe, `swizzle_mode == 0` => `RADEON_SURF_MODE_LINEAR_ALIGNED`**; con metadata de gralloc no-AMD (ceros) RADV fuerza layout **lineal** aunque el `VkImage` sea OPTIMAL. Aun asi el **pitch** lo decide `ac_surface` (`stride=0 => sin override`, `radv_image.c:1187-1194`), no gralloc.
* Consecuencias [S, verificar con T3/T4]: (i) el modo directo puede funcionar si `buffer_get_metadata` del winsys SGPU devuelve ceros; si devuelve metadata propia de Samsung, o si `ac_surface_apply_umd_metadata` falla, obtendran `INVALID_EXTERNAL_HANDLE` o tiling erroneo; (ii) el pitch de RADV (alineado, p. ej. 256 B) puede no coincidir con `AHardwareBuffer_describe().stride` de gralloc Samsung en anchos no multiplos (1366, 800...) -> parche recomendado en `radv_import_ahb_memory`: leer `AHardwareBuffer_describe(info->buffer).stride`, forzar LINEAR y llamar `ac_surface_override_offset_stride(..., stride*bpe)`.
* No se pudo confirmar si su build actual define `RADV_SUPPORT_ANDROID_HARDWARE_BUFFER=1` (grep de `ANDROID_API_LEVEL` en `build-radv-android-20260915-05` sin resultados en `build.ninja`): **comprobarlo con `vk_ahb_probe` T0** (debe listar la extension).

---------------------------------------------------------------------------------------------------

## 7. Riesgos y supuestos a verificar en el dispositivo

1. **Coherencia GPU->CPU**: el X server lee siempre por un mapeo obtenido una sola vez con `CPU_WRITE_OFTEN` y sin `DMA_BUF_IOCTL_SYNC` ni relock con READ. Si la GPU RDNA3 de Xclipse no es I/O-coherente y RADV no hace write-back de L2 en cada submit, se vera contenido viejo. Prueba: `vk_ahb_probe --relock 0` vs `--relock 1`.
2. **Namespace/SELinux como app**: las pruebas por adb corren en dominio `shell` (uid 2000). `/dev/dma_heap/system-uncached`, `/dev/ion`, `/dev/dri/renderD128` y `/vendor/lib64/libdrm_sgpu.so` pueden tener otro comportamiento en `untrusted_app`. El Wrapper degrada solo entre backends de memoria; el HAL y las dependencias de vendor no.
3. **`u_gralloc` con gralloc Samsung** [S]: probablemente no reconoce el handle -> IMAGE_BLIT. Confirmarlo con `WRAPPER_LOG_LEVEL=info,error WRAPPER_LOG_FILE=stdout` en un contenedor Winlator.
4. **R/B intercambiados en IMAGE_BLIT** [S]: AHB R8G8B8A8 + subida `GL_BGRA` en el X server. Usar "Swap Red/Blue" o forzar el camino directo.
5. **`WRAPPER_DISABLE_PLACED`** [C]: solo se pone a 1 con `BOX64_MMAP32=1` y no arm64ec (`BionicProgramLauncherComponent.java:472-473`). En Proton arm64ec (FEXCore, defecto) la emulacion "placed" esta activa y los backends B1-B3 se usan para toda la memoria host-visible.
6. El X server anuncia DRI3 **1.0** aunque atiende opcode 7 (v1.2) y no anuncia RANDR: solo funciona porque el Wrapper usa `PixmapFromBuffers` incondicionalmente [C].
7. La composicion es CPU (memcpy + `glTexSubImage2D`): rendimiento acotado por ancho de banda (1280x720x4 = 3,7 MB/frame) y por el tipo de memoria (una AHB `system-uncached`/write-combined seria lenta de leer) [S].

---------------------------------------------------------------------------------------------------

## 8. Prueba concreta por adb (sin la app)

Archivos (compilados con NDK r29, `aarch64-linux-android30-clang`, sin warnings; **no ejecutados**):

* `C:\Users\marik\wxanal\tools\ahb_probe.c` -> `ahb_probe` (sha256 `BD928080...`). Solo plataforma (sin Vulkan): reserva AHB con los descriptores exactos, `describe`/`getNativeHandle`/`lseek`, traspaso por `socketpair` a un proceso hijo que actua de X server (`write` ack + `recvHandle` + `lock(0x30)` una vez), y prueba del heap dma (`/dev/dma_heap/system-uncached` y `system`: `DMA_HEAP_IOCTL_ALLOC`, `lseek`, `mmap`, `mmap(MAP_FIXED)`, `DMA_BUF_IOCTL_SYNC`).
* `C:\Users\marik\wxanal\tools\vk_ahb_probe.c` -> `vk_ahb_probe` (sha256 `1A897EA4...`). Reproduce llamada a llamada lo que el Wrapper pide al driver.

Compilar (PowerShell):
```
$b='C:\Users\marik\qbuild\android-ndk-r29\toolchains\llvm\prebuilt\windows-x86_64\bin'
& "$b\aarch64-linux-android30-clang.cmd" -O2 -o vk_ahb_probe vk_ahb_probe.c -lnativewindow -ldl
```
Ejecutar:
```
adb push tools\ahb_probe tools\vk_ahb_probe /data/local/tmp/ ; adb shell chmod +x /data/local/tmp/ahb_probe /data/local/tmp/vk_ahb_probe
adb shell /data/local/tmp/ahb_probe                                  # 0) plataforma
adb shell /data/local/tmp/vk_ahb_probe --system                      # REFERENCIA: driver Samsung de serie
adb shell /data/local/tmp/vk_ahb_probe --hal /data/local/tmp/vulkan.xclipse.so    # el HAL que cargara adrenotools
adb shell /data/local/tmp/vk_ahb_probe --lib /data/local/tmp/libvulkan_radeon.so  # ICD (si no hay HMI aun)
# variantes: --w 1280 --h 720 --frames 5 --relock 0|1 --only t1,t3,t4,t5,t6,t7
# barrido de anchos (busca pitch != stride):  --w 1366 --h 768 ; --w 800 --h 600 ; --w 1920 --h 1080 ; --w 1024 --h 768
```

Parametros exactos que reproduce (todos [C], del Wrapper/X server):

| Prueba | Parametros |
|---|---|
| T1 | `vkGetPhysicalDeviceImageFormatProperties2`, `VkPhysicalDeviceExternalImageFormatInfo{handleType=0x400}`; `B8G8R8A8_UNORM, 2D, OPTIMAL, usage=0x14, flags=0` (sonda exacta) y `R8G8B8A8_UNORM, LINEAR, TRANSFER_DST`; espera `externalMemoryFeatures & 4` |
| T2 | `AHardwareBuffer_allocate({500,500,1,fmt 5 y fmt 1,usage 0x333})`; `vkGetAndroidHardwareBufferPropertiesANDROID` con `FormatProperties` encadenada; compara con `lseek(fd0)` y `(1<<memoryTypeCount)-1` (lo que asume el runtime del Wrapper) |
| T3 (directo) | AHB `{W,H,1,5,0x333}`; `VkImage{2D,B8G8R8A8_UNORM,OPTIMAL,usage=COLOR_ATTACHMENT|TRANSFER_DST|TRANSFER_SRC|SAMPLED}` + `VkExternalMemoryImageCreateInfo{0x400}`; `vkAllocateMemory{allocationSize=props.allocationSize, memoryTypeIndex=DEVICE_LOCAL, import AHB -> dedicated image}`; copia de un patron con `vkCmdCopyBufferToImage`; barrera `TRANSFER -> BOTTOM_OF_PIPE`, sin transferencia de cola; `vkQueueSubmit`+`vkWaitForFences`; un hijo (X server) recibe la AHB por `socketpair` y verifica por CPU con `lock(0x30)` una sola vez |
| T4 (blit) | AHB `{W,H,1,fmt 1,0x333}`; imagen `LINEAR R8G8B8A8_UNORM TRANSFER_DST` con ext AHB; imprime `vkGetImageSubresourceLayout.rowPitch` vs `stride*4`; imagen de render `OPTIMAL B8G8R8A8` normal; `vkCmdBlitImage(SRC_OPTIMAL->DST_OPTIMAL, NEAREST)`; espera bytes R,G,B,A |
| T5 | `/dev/dma_heap/system-uncached` y `/dev/dma_heap/system`, 4 MiB, `fd_flags=O_RDWR|O_CLOEXEC`; `vkGetMemoryFdPropertiesKHR(DMA_BUF)`; `VkImportMemoryFdInfoKHR{DMA_BUF,dup}`; GPU rellena -> CPU lee por `mmap(fd)`; CPU escribe -> GPU copia |
| T6 | `VkExportMemoryAllocateInfo{OPAQUE_FD}` + `vkGetMemoryFdKHR` + `lseek(SEEK_END)` + `mmap` y `mmap(MAP_FIXED)` |
| T7 | `VkExportMemoryAllocateInfo{AHB}` sin imagen dedicada + `vkGetMemoryAndroidHardwareBufferANDROID` + `lock` CPU |

Como leer los resultados:

| Sintoma | Causa probable | Arreglo en RADV/winsys |
|---|---|---|
| T0: falta `VK_ANDROID_external_memory_android_hardware_buffer` / `_dma_buf` / `_fd` | build sin Android AHB o extension no habilitada | `ANDROID_API_LEVEL>=26`, stubs `vndk/hardware_buffer.h`, ext en el winsys SGPU |
| T1 FAIL o sin IMPORTABLE | `radv_formats.c:1104` no ve la ext / tipo != 2D | habilitar la ext; formato BGRA en `radv_ahb_format_for_vk_format` |
| T3/T4 `vkAllocateMemory(import)` = `-1000072003` | `alloc_size < image->size` o `buffer_from_fd` falla | pitch RADV > gralloc; usar stride de la AHB |
| T3 "TODO a 0" | GPU no escribe o no es visible (flush L2/uncached) | write-back de L2 en fence; mapear BO importado coherente |
| T3 "los datos SI encajan con stride=N px" | **pitch RADV != stride gralloc** | `ac_surface_override_offset_stride` con `describe().stride` |
| T3 falla y T4 pasa | tiling OPTIMAL sobre gralloc lineal | usar IMAGE_BLIT (`WRAPPER_BLIT=1` en variables de entorno del contenedor) o parche LINEAR en import |
| T4 pasa con "R,G,B,A" | esperado; en Winlator saldra con R/B intercambiados | activar "Swap Red/Blue" |
| T3 `--relock 0` falla y `--relock 1` pasa | coherencia de cache CPU | escribir con memoria cacheada + sync, o mapeo de gralloc con READ |
| T5 pasa en shell pero luego falla en la app | SELinux `untrusted_app` (`dma_heap`) | el Wrapper caera a `ahb`/`opaque` (verificar T6/T7) |

Comparacion recomendada: ejecutar **`--system` (driver Samsung)** primero. Sus valores de T2 (`allocationSize`, `memoryTypeBits`, `format`), T4 (`rowPitch` vs `stride`) y el orden de tipos de memoria son la referencia de un driver que si funciona con este Wrapper.

Prueba complementaria en la app (sin recompilar): en un contenedor Winlator anadir variables de entorno `WRAPPER_LOG_LEVEL=info,error` y `WRAPPER_LOG_FILE=stdout`; para forzar rutas: `WRAPPER_BLIT=1` (IMAGE_BLIT), `WRAPPER_RESOURCE_TYPE=ahb|dmabuf` (backend de memoria); o `Use DRI3` desmarcado (modo sw).

---------------------------------------------------------------------------------------------------

## 9. Orden de trabajo sugerido para "nivel 2"

1. Empaquetar el driver como HAL (`HMI`) + `meta.json`; `vk_ahb_probe --hal` T0.
2. Activar el modo `sw` (Use DRI3 off) para ver una primera imagen usando solo memoria host-visible + `xcb_put_image` (incluye los backends `dmaheap/opaque` del Wrapper para asignaciones host-visible: T5/T6 deben pasar primero).
3. Pasar T1-T4 de `vk_ahb_probe` contra RADV; ajustar `radv_import_ahb_memory` (LINEAR + stride de gralloc) y el flush de fence (A7).
4. Activar DRI3 (`WRAPPER_BLIT=1` primero, luego probar el modo directo).

---------------------------------------------------------------------------------------------------

## 10. Apendice de evidencias (direcciones en `wrapper-default/usr/lib/libvulkan_wrapper.so`)

`vulkan_library_init` 0x10e230; `wrapper_CreateInstance` 0x10d920; `wrapper_CreateDevice` 0x104ca0; `wrapper_AllocateMemory` 0x10c6e8; `wrapper_allocate_memory_{ahardware_buffer 0x10cb74, dmaheap 0x10cd5c, opaque_fd 0x10d004}`; `enumerate_physical_device` 0x116a04; `wsi_device_init` 0x18ff48 (tabla debug @0x270470); `wsi_swapchain_init` 0x1908b8; `wsi_create_image` 0x191294; `wsi_get_android_blit_type` 0x195e60; `wsi_configure_android_image` 0x196054; `wsi_create_ahardware_buffer_blit_context` 0x196244; `wsi_create_ahardware_buffer_image_mem` 0x196584; `wsi_finish_create_blit_context` 0x1939a8; `x11_surface_create_swapchain` 0x197d70; `x11_image_init` 0x198fe0; `x11_manage_present_queue` 0x1993e8; `vk_common_GetAndroidHardwareBufferPropertiesANDROID` 0x18e8fc; `get_ahb_buffer_format_properties2` 0x18eafc.
Constantes decodificadas: descriptor de la sonda `{500,500,1,5}` en 0x7ca00, usage `0x333` (movz en 0x195ec0/0x19611c/0x196188); modifier `0x4e7=1255` (movz en 0x196554, 0x196790); `dma_heap_allocation_data.fd_flags=0x80002` (0x7cc90); ioctl `0xC0184800` (dma_heap) y `0xC0184900` (ION nuevo); `VkPhysicalDeviceImageFormatInfo2` de la sonda: tipo 2D, tiling 0 (OPTIMAL), usage `0x14`, handleType `0x400`.
Ficheros generados: `wxanal\ex\*` (extraccion), `wxanal\strings-*.txt`, `wxanal\dynsyms-*.txt`, `wxanal\symtab-*.txt`, `wxanal\funcs-wsi.txt`, `wxanal\matrix.txt`, `wxanal\a-<lib>-<simbolo>.txt`, `wxanal\tools\*`.
