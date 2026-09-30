// vk_ahb_probe.c -- Nivel 2, paso 1: reproduce con NUESTRO driver el camino de imagen del Wrapper de Winlator,
// sin la app y sin X11. Cada prueba imita una llamada concreta que hace libvulkan_wrapper.so al driver.
//
//   T0  inventario de extensiones de dispositivo que el Wrapper intenta habilitar en el driver base
//   T1  vkGetPhysicalDeviceImageFormatProperties2 con VkPhysicalDeviceExternalImageFormatInfo{AHB}
//       (sonda de wsi_get_android_blit_type: fmt=B8G8R8A8, 2D, OPTIMAL, usage=SAMPLED|COLOR_ATTACHMENT, exige IMPORTABLE)
//   T2  vkGetAndroidHardwareBufferPropertiesANDROID sobre un AHB real (BGRA_8888 y RGBA_8888, usage 0x333)
//   T3  'direct' = swapchain NO_BLIT: VkImage OPTIMAL con VkExternalMemoryImageCreateInfo{AHB} + import del AHB
//       (VkImportAndroidHardwareBufferInfoANDROID + VkMemoryDedicatedAllocateInfo) -> GPU escribe -> fence ->
//       un proceso hijo (papel del X server Java) lee por CPU con AHardwareBuffer_lock(CPU_WRITE_OFTEN) hecho UNA vez
//   T4  'blit'   = swapchain IMAGE_BLIT: VkImage LINEAR R8G8B8A8 TRANSFER_DST importando un AHB (fmt 1) + vkCmdBlitImage
//   T5  'dmabuf' = backend dmaheap del Wrapper: dma-buf de /dev/dma_heap/* importado como VkDeviceMemory
//                  (vkGetMemoryFdPropertiesKHR + VkImportMemoryFdInfoKHR DMA_BUF) y mmap del fd
//   T6  'opaque' = backend opaque fd: VkExportMemoryAllocateInfo{OPAQUE_FD} + vkGetMemoryFdKHR + mmap del fd
//   T7  'ahbexp' = backend ahb: VkExportMemoryAllocateInfo{AHB} + vkGetMemoryAndroidHardwareBufferANDROID
//
// Compilar:  aarch64-linux-android30-clang -O2 -o vk_ahb_probe vk_ahb_probe.c -lnativewindow -ldl
// Uso:       vk_ahb_probe (--lib RUTA.so | --hal RUTA.so | --system) [--w 1280 --h 720 --frames 5 --relock 0|1 --only t3,t4,...]
//   --lib    libreria ICD que exporta vk_icdGetInstanceProcAddr (p. ej. libvulkan_radeon.so)
//   --hal    libreria HAL de Android (simbolo HMI, id "vulkan"): es EXACTAMENTE el formato que carga adrenotools
//   --system /system/lib64/libvulkan.so (cargador de Android + driver Samsung de serie): sirve de REFERENCIA
#define _GNU_SOURCE
#define VK_USE_PLATFORM_ANDROID_KHR
#define VK_NO_PROTOTYPES
#include <android/hardware_buffer.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/dma-buf.h>
#include <linux/dma-heap.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <vulkan/vulkan.h>
#include <vulkan/vulkan_android.h>

// ---------------------------------------------------------------- utilidades
typedef struct { int version, numFds, numInts; int data[]; } nh_t;
typedef const nh_t *(*PFN_gnh)(const AHardwareBuffer *);
static PFN_gnh p_getNativeHandle;
static int g_fail, g_pass, g_info;
#define PASS(...) do { g_pass++; printf("  [PASS] "); printf(__VA_ARGS__); printf("\n"); } while (0)
#define FAIL(...) do { g_fail++; printf("  [FAIL] "); printf(__VA_ARGS__); printf("\n"); } while (0)
#define INFO(...) do { g_info++; printf("  [info] "); printf(__VA_ARGS__); printf("\n"); } while (0)
static uint32_t al(uint32_t v, uint32_t a) { return (v + a - 1) / a * a; }
static double now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static uint32_t swaprb(uint32_t p) { return (p & 0xFF00FF00u) | ((p & 0xFF) << 16) | ((p >> 16) & 0xFF); }
static uint32_t pat(uint32_t x, uint32_t y, uint32_t seed, uint32_t swap) {
    uint32_t p = 0xFF000000u | (((y + seed) & 0xFF) << 16) | ((x & 0xFF) << 8) | ((x + y + seed) & 0xFF);
    return swap ? swaprb(p) : p;
}
static uint64_t verify_px(const void *base, uint32_t stride_px, uint32_t w, uint32_t h, uint32_t seed, uint32_t swap,
                          uint32_t *fx, uint32_t *fy, uint32_t *got, uint64_t *zeros) {
    uint64_t bad = 0, z = 0;
    for (uint32_t y = 0; y < h; y++) {
        const uint32_t *row = (const uint32_t *)base + (size_t)y * stride_px;
        for (uint32_t x = 0; x < w; x++) {
            if (row[x] == 0) z++;
            if (row[x] != pat(x, y, seed, swap)) { if (!bad) { *fx = x; *fy = y; *got = row[x]; } bad++; }
        }
    }
    if (zeros) *zeros = z;
    return bad;
}
static const char *vkres(VkResult r) {
    switch (r) {
    case VK_SUCCESS: return "VK_SUCCESS"; case VK_NOT_READY: return "VK_NOT_READY"; case VK_TIMEOUT: return "VK_TIMEOUT";
    case VK_ERROR_OUT_OF_HOST_MEMORY: return "OUT_OF_HOST_MEMORY"; case VK_ERROR_OUT_OF_DEVICE_MEMORY: return "OUT_OF_DEVICE_MEMORY";
    case VK_ERROR_INITIALIZATION_FAILED: return "INITIALIZATION_FAILED"; case VK_ERROR_DEVICE_LOST: return "DEVICE_LOST";
    case VK_ERROR_EXTENSION_NOT_PRESENT: return "EXTENSION_NOT_PRESENT"; case VK_ERROR_FEATURE_NOT_PRESENT: return "FEATURE_NOT_PRESENT";
    case VK_ERROR_FORMAT_NOT_SUPPORTED: return "FORMAT_NOT_SUPPORTED"; case VK_ERROR_INVALID_EXTERNAL_HANDLE: return "INVALID_EXTERNAL_HANDLE";
    case VK_ERROR_TOO_MANY_OBJECTS: return "TOO_MANY_OBJECTS"; case VK_ERROR_MEMORY_MAP_FAILED: return "MEMORY_MAP_FAILED";
    default: return "?";
    }
}

// ---------------------------------------------------------------- estado Vulkan
static PFN_vkGetInstanceProcAddr gipa;
static PFN_vkCreateInstance p_createInstance;
static VkInstance inst;
static VkPhysicalDevice pd;
static VkDevice dev;
static VkQueue queue;
static uint32_t qfam;
static VkPhysicalDeviceMemoryProperties mp;
static int have_ahb, have_dmabuf, have_extfd;

#define INST_FUNCS(X) X(vkEnumeratePhysicalDevices) X(vkGetPhysicalDeviceProperties) X(vkGetPhysicalDeviceProperties2) \
    X(vkGetPhysicalDeviceMemoryProperties) X(vkGetPhysicalDeviceQueueFamilyProperties) X(vkEnumerateDeviceExtensionProperties) \
    X(vkGetPhysicalDeviceImageFormatProperties2) X(vkCreateDevice) X(vkGetDeviceProcAddr) X(vkDestroyInstance)
#define DEV_FUNCS(X) X(vkGetDeviceQueue) X(vkCreateCommandPool) X(vkAllocateCommandBuffers) X(vkBeginCommandBuffer) \
    X(vkEndCommandBuffer) X(vkResetCommandBuffer) X(vkQueueSubmit) X(vkCreateFence) X(vkWaitForFences) X(vkResetFences) \
    X(vkCreateImage) X(vkDestroyImage) X(vkGetImageMemoryRequirements) X(vkAllocateMemory) X(vkFreeMemory) \
    X(vkBindImageMemory) X(vkGetImageSubresourceLayout) X(vkCreateBuffer) X(vkDestroyBuffer) \
    X(vkGetBufferMemoryRequirements) X(vkBindBufferMemory) X(vkMapMemory) X(vkUnmapMemory) X(vkCmdPipelineBarrier) \
    X(vkCmdCopyBufferToImage) X(vkCmdBlitImage) X(vkCmdCopyBuffer) X(vkCmdFillBuffer) X(vkDeviceWaitIdle) \
    X(vkGetAndroidHardwareBufferPropertiesANDROID) X(vkGetMemoryAndroidHardwareBufferANDROID) X(vkGetMemoryFdKHR) \
    X(vkGetMemoryFdPropertiesKHR)
#define DECL(n) static PFN_##n n;
INST_FUNCS(DECL)
DEV_FUNCS(DECL)
#define LOADI(n) n = (PFN_##n)gipa(inst, #n);
#define LOADD(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n);

static VkCommandPool pool;
static VkCommandBuffer cb;
static VkFence fence;

static uint32_t find_type(uint32_t bits, VkMemoryPropertyFlags want, VkMemoryPropertyFlags avoid) {
    for (uint32_t i = 0; i < mp.memoryTypeCount; i++)
        if ((bits >> i & 1) && (mp.memoryTypes[i].propertyFlags & want) == want && !(mp.memoryTypes[i].propertyFlags & avoid)) return i;
    return UINT32_MAX;
}
static void cb_begin(void) {
    vkResetCommandBuffer(cb, 0);
    VkCommandBufferBeginInfo bi = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    vkBeginCommandBuffer(cb, &bi);
}
static VkResult cb_submit_wait(double *ms) {
    vkEndCommandBuffer(cb);
    VkSubmitInfo si = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cb};
    double t0 = now_ms();
    VkResult r = vkQueueSubmit(queue, 1, &si, fence);
    if (r) return r;
    r = vkWaitForFences(dev, 1, &fence, VK_TRUE, 5000000000ull);   // igual que x11_manage_present_queue: espera CPU del fence
    vkResetFences(dev, 1, &fence);
    if (ms) *ms = now_ms() - t0;
    return r;
}
static void img_barrier(VkImage im, VkImageLayout o, VkImageLayout n, VkAccessFlags sa, VkAccessFlags da, VkPipelineStageFlags ss, VkPipelineStageFlags ds) {
    VkImageMemoryBarrier b = {.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, .srcAccessMask = sa, .dstAccessMask = da, .oldLayout = o, .newLayout = n,
                              .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .image = im,
                              .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
    vkCmdPipelineBarrier(cb, ss, ds, 0, 0, NULL, 0, NULL, 1, &b);
}
static VkResult mk_buffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags props, VkBuffer *b, VkDeviceMemory *m, void **map) {
    VkBufferCreateInfo bi = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = size, .usage = usage, .sharingMode = VK_SHARING_MODE_EXCLUSIVE};
    VkResult r = vkCreateBuffer(dev, &bi, NULL, b);
    if (r) return r;
    VkMemoryRequirements mr; vkGetBufferMemoryRequirements(dev, *b, &mr);
    uint32_t t = find_type(mr.memoryTypeBits, props, 0);
    if (t == UINT32_MAX) return VK_ERROR_FEATURE_NOT_PRESENT;
    VkMemoryAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = mr.size, .memoryTypeIndex = t};
    r = vkAllocateMemory(dev, &ai, NULL, m); if (r) return r;
    r = vkBindBufferMemory(dev, *b, *m, 0); if (r) return r;
    if (map) r = vkMapMemory(dev, *m, 0, VK_WHOLE_SIZE, 0, map);
    return r;
}

// ---------------------------------------------------------------- papel del X server (proceso hijo)
typedef struct { uint32_t seed, swap; } cmd_t;
typedef struct { uint32_t bad, fx, fy, got; uint64_t zeros; } rsp_t;
static int xserver_role(int sock, int cmdfd, int resfd, int relock) {
    uint8_t one = 1;
    if (write(sock, &one, 1) != 1) return 10;
    AHardwareBuffer *b = NULL;
    int r = AHardwareBuffer_recvHandleFromUnixSocket(sock, &b);
    rsp_t e = {0};
    if (r != 0 || !b) { e.bad = 0xDEAD0001u; e.fx = (uint32_t)r; write(resfd, &e, sizeof e); return 11; }
    AHardwareBuffer_Desc d; AHardwareBuffer_describe(b, &d);
    void *base = NULL;
    r = AHardwareBuffer_lock(b, AHARDWAREBUFFER_USAGE_CPU_WRITE_OFTEN, -1, NULL, &base);   // GPUImage.lockHardwareBuffer(): 0x30 y NUNCA unlock
    if (r != 0) { e.bad = 0xDEAD0002u; e.fx = (uint32_t)r; write(resfd, &e, sizeof e); return 12; }
    e.bad = 0xC0DE0000u; e.fx = d.stride; e.fy = d.width; e.got = d.height; write(resfd, &e, sizeof e);
    for (;;) {
        cmd_t c;
        if (read(cmdfd, &c, sizeof c) != sizeof c || c.seed == 0xFFFFFFFFu) break;
        if (relock) { AHardwareBuffer_unlock(b, NULL); AHardwareBuffer_lock(b, AHARDWAREBUFFER_USAGE_CPU_READ_OFTEN, -1, NULL, &base); }
        rsp_t o = {0};
        o.bad = (uint32_t)verify_px(base, d.stride, d.width, d.height, c.seed, c.swap, &o.fx, &o.fy, &o.got, &o.zeros);
        write(resfd, &o, sizeof o);
    }
    return 0;
}
typedef struct { pid_t pid; int cmd, res; } child_t;
static int spawn_xserver(AHardwareBuffer *b, int relock, child_t *ch, rsp_t *hello) {
    int sv[2], cmd[2], res[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sv) || pipe(cmd) || pipe(res)) return -1;   // wrapper: socketpair(1,1,0)
    pid_t pid = fork();
    if (pid == 0) { close(sv[0]); close(cmd[1]); close(res[0]); _exit(xserver_role(sv[1], cmd[0], res[1], relock)); }
    close(sv[1]); close(cmd[0]); close(res[1]);
    int r = AHardwareBuffer_sendHandleToUnixSocket(b, sv[0]);
    uint8_t ack = 0;
    ssize_t n = read(sv[0], &ack, 1);
    close(sv[0]);
    if (r != 0 || n != 1) { FAIL("sendHandleToUnixSocket=%d ack=%zd", r, n); kill(pid, 9); waitpid(pid, NULL, 0); return -2; }
    if (read(res[0], hello, sizeof *hello) != sizeof *hello || hello->bad != 0xC0DE0000u) {
        FAIL("el 'X server' no pudo recibir/bloquear el AHB (codigo 0x%x, r=%d)", hello->bad, (int)hello->fx);
        kill(pid, 9); waitpid(pid, NULL, 0); return -3;
    }
    ch->pid = pid; ch->cmd = cmd[1]; ch->res = res[0];
    return 0;
}
static void end_xserver(child_t *ch) {
    cmd_t q = {0xFFFFFFFFu, 0};
    write(ch->cmd, &q, sizeof q);
    waitpid(ch->pid, NULL, 0);
    close(ch->cmd); close(ch->res);
}
static void guess_pitch(AHardwareBuffer *b, uint32_t w, uint32_t h, uint32_t seed, uint32_t swap, uint32_t real_stride) {
    void *p = NULL;
    if (AHardwareBuffer_lock(b, AHARDWAREBUFFER_USAGE_CPU_READ_OFTEN, -1, NULL, &p)) return;
    uint32_t cand[] = {w, al(w, 16), al(w, 32), al(w, 64), al(w, 128), al(w, 256), real_stride};
    for (unsigned i = 0; i < sizeof cand / sizeof *cand; i++) {
        uint32_t fx, fy, g; uint64_t z;
        uint64_t bad = verify_px(p, cand[i], w, h, seed, swap, &fx, &fy, &g, &z);
        if (bad == 0) INFO("los datos SI encajan con stride=%u px (%u B): el pitch de la GPU no coincide con el de gralloc (%u px)", cand[i], cand[i] * 4, real_stride);
    }
    uint32_t fx, fy, g; uint64_t z;
    uint64_t bad = verify_px(p, real_stride, w, h, seed, swap, &fx, &fy, &g, &z);
    if (z == (uint64_t)w * h) INFO("TODO el buffer esta a 0: la GPU no escribio, o sus escrituras no son visibles a la CPU (cache/flush L2, layout no lineal)");
    else INFO("bad=%llu de %llu, ceros=%llu, primera diferencia en (%u,%u) leyo 0x%08x esperaba 0x%08x", (unsigned long long)bad,
              (unsigned long long)w * h, (unsigned long long)z, fx, fy, g, pat(fx, fy, seed, swap));
    AHardwareBuffer_unlock(b, NULL);
}

// ---------------------------------------------------------------- inicializacion
static int load_driver(const char *mode, const char *path) {
    void *lib = NULL;
    if (!strcmp(mode, "--system")) {
        lib = dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL);
        if (!lib) { printf("dlopen(libvulkan.so): %s\n", dlerror()); return 1; }
        gipa = (PFN_vkGetInstanceProcAddr)dlsym(lib, "vkGetInstanceProcAddr");
    } else if (!strcmp(mode, "--lib")) {
        lib = dlopen(path, RTLD_NOW | RTLD_LOCAL);
        if (!lib) { printf("dlopen(%s): %s\n", path, dlerror()); return 1; }
        gipa = (PFN_vkGetInstanceProcAddr)dlsym(lib, "vk_icdGetInstanceProcAddr");
        if (!gipa) gipa = (PFN_vkGetInstanceProcAddr)dlsym(lib, "vkGetInstanceProcAddr");
    } else if (!strcmp(mode, "--hal")) {
        struct hw_module_t; struct hw_device_t { uint32_t tag, version; struct hw_module_t *module; uint64_t reserved[12]; int (*close)(struct hw_device_t *); };
        struct hw_module_methods_t { int (*open)(const struct hw_module_t *, const char *, struct hw_device_t **); };
        struct hw_module_t { uint32_t tag; uint16_t module_api_version, hal_api_version; const char *id, *name, *author; struct hw_module_methods_t *methods; void *dso; uint64_t reserved[25]; };
        struct hwvk_dev { struct hw_device_t common; PFN_vkEnumerateInstanceExtensionProperties EnumerateInstanceExtensionProperties; PFN_vkCreateInstance CreateInstance; PFN_vkGetInstanceProcAddr GetInstanceProcAddr; };
        lib = dlopen(path, RTLD_NOW | RTLD_LOCAL);
        if (!lib) { printf("dlopen(%s): %s\n", path, dlerror()); return 1; }
        struct hw_module_t *m = (struct hw_module_t *)dlsym(lib, "HMI");
        if (!m) { printf("FALTA el simbolo HAL 'HMI' en %s: adrenotools/Android NO podran cargar este driver\n", path); return 1; }
        printf("HAL: tag=0x%08x id=%s name=%s author=%s module_api=0x%x hal_api=0x%x\n", m->tag, m->id, m->name, m->author, m->module_api_version, m->hal_api_version);
        struct hw_device_t *d = NULL;
        int r = m->methods->open(m, "vk0", &d);
        if (r || !d) { printf("HAL open(vk0) -> %d\n", r); return 1; }
        struct hwvk_dev *vd = (struct hwvk_dev *)d;
        gipa = vd->GetInstanceProcAddr; p_createInstance = vd->CreateInstance;
        printf("HAL: device version=0x%x\n", d->version);
    } else { printf("modo desconocido %s\n", mode); return 1; }
    if (!gipa) { printf("no encuentro vkGetInstanceProcAddr / vk_icdGetInstanceProcAddr\n"); return 1; }
    if (!p_createInstance) p_createInstance = (PFN_vkCreateInstance)gipa(NULL, "vkCreateInstance");
    return p_createInstance ? 0 : 1;
}
static int init_vulkan(void) {
    VkApplicationInfo app = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .pApplicationName = "vk_ahb_probe", .apiVersion = VK_API_VERSION_1_1};
    VkInstanceCreateInfo ici = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app};
    VkResult r = p_createInstance(&ici, NULL, &inst);
    if (r) { printf("vkCreateInstance(1.1) -> %s (%d)\n", vkres(r), r); return 1; }
    INST_FUNCS(LOADI)
    uint32_t n = 0;
    vkEnumeratePhysicalDevices(inst, &n, NULL);
    if (!n) { printf("sin dispositivos fisicos\n"); return 1; }
    VkPhysicalDevice list[8]; if (n > 8) n = 8;
    vkEnumeratePhysicalDevices(inst, &n, list);
    pd = list[0];
    VkPhysicalDeviceDriverProperties drv = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES};
    VkPhysicalDeviceProperties2 p2 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &drv};
    vkGetPhysicalDeviceProperties2(pd, &p2);
    printf("GPU[0]: %s vendor=0x%04x device=0x%04x api=%u.%u.%u driverVersion=0x%x driverID=%d '%s' '%s'\n", p2.properties.deviceName,
           p2.properties.vendorID, p2.properties.deviceID, VK_VERSION_MAJOR(p2.properties.apiVersion), VK_VERSION_MINOR(p2.properties.apiVersion),
           VK_VERSION_PATCH(p2.properties.apiVersion), p2.properties.driverVersion, drv.driverID, drv.driverName, drv.driverInfo);
    vkGetPhysicalDeviceMemoryProperties(pd, &mp);
    printf("memoria: %u tipos, %u heaps\n", mp.memoryTypeCount, mp.memoryHeapCount);
    for (uint32_t i = 0; i < mp.memoryTypeCount; i++) printf("  tipo %u: flags=0x%x heap=%u\n", i, mp.memoryTypes[i].propertyFlags, mp.memoryTypes[i].heapIndex);
    uint32_t qn = 0; vkGetPhysicalDeviceQueueFamilyProperties(pd, &qn, NULL);
    VkQueueFamilyProperties qp[16]; if (qn > 16) qn = 16;
    vkGetPhysicalDeviceQueueFamilyProperties(pd, &qn, qp);
    qfam = UINT32_MAX;
    for (uint32_t i = 0; i < qn; i++) if (qp[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) { qfam = i; break; }
    if (qfam == UINT32_MAX) for (uint32_t i = 0; i < qn; i++) if (qp[i].queueFlags & (VK_QUEUE_TRANSFER_BIT | VK_QUEUE_COMPUTE_BIT)) { qfam = i; break; }
    if (qfam == UINT32_MAX) { printf("sin cola util\n"); return 1; }

    // T0: inventario
    static const char *wanted[] = {
        "VK_ANDROID_external_memory_android_hardware_buffer", "VK_EXT_external_memory_dma_buf", "VK_KHR_external_memory_fd",
        "VK_KHR_external_memory", "VK_KHR_dedicated_allocation", "VK_KHR_get_memory_requirements2", "VK_KHR_bind_memory2",
        "VK_KHR_sampler_ycbcr_conversion", "VK_EXT_queue_family_foreign", "VK_KHR_maintenance1", "VK_EXT_image_drm_format_modifier",
        "VK_KHR_external_semaphore", "VK_KHR_external_semaphore_fd", "VK_KHR_external_fence", "VK_KHR_external_fence_fd",
        "VK_EXT_external_memory_host", "VK_KHR_swapchain", "VK_EXT_map_memory_placed", "VK_KHR_map_memory2"};
    uint32_t en = 0; vkEnumerateDeviceExtensionProperties(pd, NULL, &en, NULL);
    VkExtensionProperties *ep = calloc(en, sizeof *ep);
    vkEnumerateDeviceExtensionProperties(pd, NULL, &en, ep);
    printf("\n== T0) extensiones de dispositivo (%u anunciadas); las que el Wrapper intenta habilitar en el driver base:\n", en);
    const char *enable[32]; uint32_t ne = 0;
    for (unsigned i = 0; i < sizeof wanted / sizeof *wanted; i++) {
        int f = 0;
        for (uint32_t j = 0; j < en; j++) if (!strcmp(ep[j].extensionName, wanted[i])) f = 1;
        printf("  %-52s %s\n", wanted[i], f ? "PRESENTE" : "-- ausente --");
        if (f && strcmp(wanted[i], "VK_KHR_swapchain") && strcmp(wanted[i], "VK_EXT_map_memory_placed") && strcmp(wanted[i], "VK_KHR_map_memory2")) enable[ne++] = wanted[i];
        if (f && !strcmp(wanted[i], "VK_ANDROID_external_memory_android_hardware_buffer")) have_ahb = 1;
        if (f && !strcmp(wanted[i], "VK_EXT_external_memory_dma_buf")) have_dmabuf = 1;
        if (f && !strcmp(wanted[i], "VK_KHR_external_memory_fd")) have_extfd = 1;
    }
    free(ep);
    float prio = 1.0f;
    VkDeviceQueueCreateInfo qci = {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueFamilyIndex = qfam, .queueCount = 1, .pQueuePriorities = &prio};
    VkDeviceCreateInfo dci = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .queueCreateInfoCount = 1, .pQueueCreateInfos = &qci,
                              .enabledExtensionCount = ne, .ppEnabledExtensionNames = enable};
    r = vkCreateDevice(pd, &dci, NULL, &dev);
    if (r) { printf("vkCreateDevice -> %s (%d)\n", vkres(r), r); return 1; }
    DEV_FUNCS(LOADD)
    vkGetDeviceQueue(dev, qfam, 0, &queue);
    VkCommandPoolCreateInfo pi = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, .queueFamilyIndex = qfam};
    vkCreateCommandPool(dev, &pi, NULL, &pool);
    VkCommandBufferAllocateInfo cbi = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = pool, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1};
    vkAllocateCommandBuffers(dev, &cbi, &cb);
    VkFenceCreateInfo fi = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    vkCreateFence(dev, &fi, NULL, &fence);
    return 0;
}

// ---------------------------------------------------------------- T1
static void t1_format_probe(void) {
    printf("\n== T1) vkGetPhysicalDeviceImageFormatProperties2 con handleType=ANDROID_HARDWARE_BUFFER (sonda del Wrapper)\n");
    struct { VkFormat f; VkImageTiling t; VkImageUsageFlags u; const char *n; } q[] = {
        {VK_FORMAT_B8G8R8A8_UNORM, VK_IMAGE_TILING_OPTIMAL, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, "B8G8R8A8_UNORM OPTIMAL SAMPLED|COLOR_ATT  <- la sonda EXACTA de wsi_get_android_blit_type"},
        {VK_FORMAT_B8G8R8A8_SRGB, VK_IMAGE_TILING_OPTIMAL, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, "B8G8R8A8_SRGB  OPTIMAL SAMPLED|COLOR_ATT"},
        {VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_TILING_OPTIMAL, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, "R8G8B8A8_UNORM OPTIMAL SAMPLED|COLOR_ATT"},
        {VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_TILING_LINEAR, VK_IMAGE_USAGE_TRANSFER_DST_BIT, "R8G8B8A8_UNORM LINEAR TRANSFER_DST  <- imagen 'blit' del modo IMAGE_BLIT"},
        {VK_FORMAT_B8G8R8A8_UNORM, VK_IMAGE_TILING_OPTIMAL, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, "B8G8R8A8_UNORM OPTIMAL COLOR|DST|SRC|SAMPLED (uso tipico de swapchain DXVK)"},
        {VK_FORMAT_A2B10G10R10_UNORM_PACK32, VK_IMAGE_TILING_OPTIMAL, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, "A2B10G10R10 OPTIMAL"},
        {VK_FORMAT_R5G6B5_UNORM_PACK16, VK_IMAGE_TILING_OPTIMAL, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, "R5G6B5 OPTIMAL"}};
    for (unsigned i = 0; i < sizeof q / sizeof *q; i++) {
        VkPhysicalDeviceExternalImageFormatInfo ex = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTERNAL_IMAGE_FORMAT_INFO, .handleType = VK_EXTERNAL_MEMORY_HANDLE_TYPE_ANDROID_HARDWARE_BUFFER_BIT_ANDROID};
        VkPhysicalDeviceImageFormatInfo2 fi = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_FORMAT_INFO_2, .pNext = &ex, .format = q[i].f, .type = VK_IMAGE_TYPE_2D, .tiling = q[i].t, .usage = q[i].u};
        VkExternalImageFormatProperties eo = {.sType = VK_STRUCTURE_TYPE_EXTERNAL_IMAGE_FORMAT_PROPERTIES};
        VkImageFormatProperties2 fo = {.sType = VK_STRUCTURE_TYPE_IMAGE_FORMAT_PROPERTIES_2, .pNext = &eo};
        VkResult r = vkGetPhysicalDeviceImageFormatProperties2(pd, &fi, &fo);
        if (r) { if (i < 2 || i == 3) FAIL("%s -> %s (%d)", q[i].n, vkres(r), r); else INFO("%s -> %s (%d)", q[i].n, vkres(r), r); continue; }
        VkExternalMemoryFeatureFlags f = eo.externalMemoryProperties.externalMemoryFeatures;
        printf("    %s\n      externalMemoryFeatures=0x%x (DEDICATED_ONLY=%d EXPORTABLE=%d IMPORTABLE=%d) compatibleHandleTypes=0x%x exportFromImported=0x%x maxExtent=%ux%u\n", q[i].n, f,
               !!(f & 1), !!(f & 2), !!(f & 4), eo.externalMemoryProperties.compatibleHandleTypes, eo.externalMemoryProperties.exportFromImportedHandleTypes,
               fo.imageFormatProperties.maxExtent.width, fo.imageFormatProperties.maxExtent.height);
        if (i == 0 || i == 3) { if (f & 4) PASS("IMPORTABLE presente (el Wrapper lo exige)"); else FAIL("falta EXTERNAL_MEMORY_FEATURE_IMPORTABLE -> el Wrapper cae a IMAGE_BLIT / falla"); }
    }
}

// ---------------------------------------------------------------- T2
static void t2_ahb_props(void) {
    printf("\n== T2) vkGetAndroidHardwareBufferPropertiesANDROID sobre AHB reales (usage 0x333)\n");
    if (!vkGetAndroidHardwareBufferPropertiesANDROID) { FAIL("el driver no exporta vkGetAndroidHardwareBufferPropertiesANDROID"); return; }
    uint32_t fmts[] = {5, 1};
    for (int i = 0; i < 2; i++) {
        AHardwareBuffer_Desc d = {.width = 500, .height = 500, .layers = 1, .format = fmts[i], .usage = 0x333};
        AHardwareBuffer *b = NULL;
        if (AHardwareBuffer_allocate(&d, &b)) { FAIL("AHardwareBuffer_allocate fmt=%u", fmts[i]); continue; }
        AHardwareBuffer_Desc o; AHardwareBuffer_describe(b, &o);
        VkAndroidHardwareBufferFormatPropertiesANDROID fp = {.sType = VK_STRUCTURE_TYPE_ANDROID_HARDWARE_BUFFER_FORMAT_PROPERTIES_ANDROID};
        VkAndroidHardwareBufferPropertiesANDROID pr = {.sType = VK_STRUCTURE_TYPE_ANDROID_HARDWARE_BUFFER_PROPERTIES_ANDROID, .pNext = &fp};
        VkResult r = vkGetAndroidHardwareBufferPropertiesANDROID(dev, b, &pr);
        printf("- AHB fmt=%u (%s) stride=%u px\n", fmts[i], fmts[i] == 5 ? "HAL BGRA_8888" : "R8G8B8A8_UNORM", o.stride);
        if (r) { FAIL("vkGetAndroidHardwareBufferPropertiesANDROID -> %s (%d)", vkres(r), r); AHardwareBuffer_release(b); continue; }
        const nh_t *nh = p_getNativeHandle ? p_getNativeHandle(b) : NULL;
        off_t sz = nh && nh->numFds > 0 ? lseek(nh->data[0], 0, SEEK_END) : -1;
        printf("    allocationSize=%llu (lseek(fd0,SEEK_END)=%lld, stride*h*4=%u) memoryTypeBits=0x%x (todos=0x%x)\n", (unsigned long long)pr.allocationSize,
               (long long)sz, o.stride * o.height * 4, pr.memoryTypeBits, (1u << mp.memoryTypeCount) - 1);
        printf("    format=%d externalFormat=0x%llx formatFeatures=0x%x samplerYcbcrConversionComponents=(%d,%d,%d,%d)\n", fp.format,
               (unsigned long long)fp.externalFormat, fp.formatFeatures, fp.samplerYcbcrConversionComponents.r, fp.samplerYcbcrConversionComponents.g,
               fp.samplerYcbcrConversionComponents.b, fp.samplerYcbcrConversionComponents.a);
        if (fp.format == VK_FORMAT_UNDEFINED && fp.externalFormat == 0) INFO("format=UNDEFINED sin externalFormat (el driver no reconoce este AHB)");
        else PASS("el driver reconoce el AHB fmt %u como VkFormat %d", fmts[i], fp.format);
        if ((int64_t)pr.allocationSize < (int64_t)(o.stride * o.height * 4)) FAIL("allocationSize < stride*height*4");
        AHardwareBuffer_release(b);
    }
}

// ---------------------------------------------------------------- imagen desde AHB (comun a T3/T4)
static int make_pattern_buffer(uint32_t w, uint32_t h, VkBuffer *b, VkDeviceMemory *m, uint32_t **map) {
    void *p = NULL;
    VkResult r = mk_buffer((VkDeviceSize)w * h * 4, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, b, m, &p);
    if (r) { FAIL("buffer de staging -> %s (%d)", vkres(r), r); return -1; }
    *map = p;
    return 0;
}
static VkResult import_ahb_image(AHardwareBuffer *ahb, VkFormat fmt, VkImageTiling tiling, VkImageUsageFlags usage, uint32_t w, uint32_t h,
                                 VkImage *im, VkDeviceMemory *mem, VkAndroidHardwareBufferPropertiesANDROID *pr) {
    VkExternalMemoryImageCreateInfo ex = {.sType = VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO, .handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_ANDROID_HARDWARE_BUFFER_BIT_ANDROID};
    VkImageCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .pNext = &ex, .imageType = VK_IMAGE_TYPE_2D, .format = fmt, .extent = {w, h, 1},
                            .mipLevels = 1, .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = tiling, .usage = usage,
                            .sharingMode = VK_SHARING_MODE_EXCLUSIVE, .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED};
    VkResult r = vkCreateImage(dev, &ci, NULL, im);
    if (r) { FAIL("vkCreateImage(ext AHB, fmt=%d tiling=%d) -> %s (%d)", fmt, tiling, vkres(r), r); return r; }
    VkMemoryRequirements mr; vkGetImageMemoryRequirements(dev, *im, &mr);
    printf("    imagen: memReq size=%llu align=%llu memoryTypeBits=0x%x\n", (unsigned long long)mr.size, (unsigned long long)mr.alignment, mr.memoryTypeBits);
    VkAndroidHardwareBufferFormatPropertiesANDROID fp = {.sType = VK_STRUCTURE_TYPE_ANDROID_HARDWARE_BUFFER_FORMAT_PROPERTIES_ANDROID};
    pr->sType = VK_STRUCTURE_TYPE_ANDROID_HARDWARE_BUFFER_PROPERTIES_ANDROID; pr->pNext = &fp;
    r = vkGetAndroidHardwareBufferPropertiesANDROID(dev, ahb, pr);
    if (r) { FAIL("vkGetAndroidHardwareBufferPropertiesANDROID -> %s (%d)", vkres(r), r); return r; }
    uint32_t bits = mr.memoryTypeBits & pr->memoryTypeBits;
    uint32_t ti = find_type(bits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0);   // como wsi_select_device_memory_type
    if (ti == UINT32_MAX) ti = find_type(bits, 0, 0);
    if (ti == UINT32_MAX) { FAIL("ningun tipo de memoria comun (imagen 0x%x & AHB 0x%x)", mr.memoryTypeBits, pr->memoryTypeBits); return VK_ERROR_FEATURE_NOT_PRESENT; }
    VkMemoryDedicatedAllocateInfo ded = {.sType = VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO, .image = *im};
    VkImportAndroidHardwareBufferInfoANDROID imp = {.sType = VK_STRUCTURE_TYPE_IMPORT_ANDROID_HARDWARE_BUFFER_INFO_ANDROID, .pNext = &ded, .buffer = ahb};
    VkMemoryAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .pNext = &imp, .allocationSize = pr->allocationSize, .memoryTypeIndex = ti};
    r = vkAllocateMemory(dev, &ai, NULL, mem);
    if (r) { FAIL("vkAllocateMemory(import AHB, tipo %u, size %llu) -> %s (%d)", ti, (unsigned long long)ai.allocationSize, vkres(r), r); return r; }
    r = vkBindImageMemory(dev, *im, *mem, 0);
    if (r) { FAIL("vkBindImageMemory -> %s (%d)", vkres(r), r); return r; }
    PASS("import AHB en VkImage OK (tipo de memoria %u, flags 0x%x)", ti, mp.memoryTypes[ti].propertyFlags);
    return VK_SUCCESS;
}

static void copy_pattern_to_image(VkImage im, VkBuffer stg, uint32_t w, uint32_t h, VkImageLayout final_layout) {
    img_barrier(im, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0, VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
    VkBufferImageCopy rg = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {w, h, 1}};
    vkCmdCopyBufferToImage(cb, stg, im, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &rg);
    (void)final_layout;
}

// ---------------------------------------------------------------- T3 direct (NO_BLIT)
static void t3_direct(uint32_t w, uint32_t h, int frames, int relock) {
    printf("\n== T3) 'direct' (swapchain NO_BLIT): VkImage OPTIMAL sobre AHB BGRA_8888 %ux%u usage 0x333, lector CPU en otro proceso (relock=%d)\n", w, h, relock);
    if (!have_ahb || !vkGetAndroidHardwareBufferPropertiesANDROID) { FAIL("sin VK_ANDROID_external_memory_android_hardware_buffer"); return; }
    AHardwareBuffer_Desc d = {.width = w, .height = h, .layers = 1, .format = 5, .usage = 0x333};
    AHardwareBuffer *ahb = NULL;
    if (AHardwareBuffer_allocate(&d, &ahb)) { FAIL("AHardwareBuffer_allocate"); return; }
    AHardwareBuffer_Desc o; AHardwareBuffer_describe(ahb, &o);
    printf("    AHB: stride=%u px (%u B/fila)\n", o.stride, o.stride * 4);
    VkImage im; VkDeviceMemory mem; VkAndroidHardwareBufferPropertiesANDROID pr;
    VkImageUsageFlags usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    if (import_ahb_image(ahb, VK_FORMAT_B8G8R8A8_UNORM, VK_IMAGE_TILING_OPTIMAL, usage, w, h, &im, &mem, &pr)) { AHardwareBuffer_release(ahb); return; }
    VkBuffer stg; VkDeviceMemory sm; uint32_t *sp;
    if (make_pattern_buffer(w, h, &stg, &sm, &sp)) return;
    child_t ch; rsp_t hello;
    if (spawn_xserver(ahb, relock, &ch, &hello)) return;
    PASS("'X server' (hijo) recibio el AHB por socketpair y lo bloqueo con CPU_WRITE_OFTEN (stride hijo=%u, padre=%u)", hello.fx, o.stride);
    for (int k = 1; k <= frames; k++) {
        for (uint32_t y = 0; y < h; y++) for (uint32_t x = 0; x < w; x++) sp[(size_t)y * w + x] = pat(x, y, (uint32_t)k, 0);
        cb_begin();
        copy_pattern_to_image(im, stg, w, h, VK_IMAGE_LAYOUT_GENERAL);
        // como wsi_finish_create_blit_context / capa WSI: srcStage=TRANSFER, dstStage=BOTTOM_OF_PIPE, sin transferencia de cola EXTERNAL/FOREIGN
        img_barrier(im, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL, VK_ACCESS_TRANSFER_WRITE_BIT, 0, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT);
        double ms = 0; VkResult r = cb_submit_wait(&ms);
        if (r) { FAIL("frame %d: submit/wait -> %s (%d)", k, vkres(r), r); break; }
        cmd_t c = {(uint32_t)k, 0}; rsp_t rr;
        write(ch.cmd, &c, sizeof c);
        if (read(ch.res, &rr, sizeof rr) != sizeof rr) { FAIL("frame %d: el hijo murio", k); break; }
        if (rr.bad == 0) PASS("frame %d: el 'X server' ve el render de la GPU (fence %.2f ms, 0 diferencias)", k, ms);
        else { FAIL("frame %d: %u/%u pixeles distintos, primero en (%u,%u) leyo 0x%08x", k, rr.bad, w * h, rr.fx, rr.fy, rr.got); if (k == 1) guess_pitch(ahb, w, h, (uint32_t)k, 0, o.stride); }
    }
    end_xserver(&ch);
    vkDeviceWaitIdle(dev);
    vkDestroyBuffer(dev, stg, NULL); vkFreeMemory(dev, sm, NULL); vkDestroyImage(dev, im, NULL); vkFreeMemory(dev, mem, NULL);
    AHardwareBuffer_release(ahb);
}

// ---------------------------------------------------------------- T4 blit (IMAGE_BLIT)
static void t4_blit(uint32_t w, uint32_t h, int frames, int relock) {
    printf("\n== T4) 'blit' (swapchain IMAGE_BLIT): VkImage LINEAR R8G8B8A8 TRANSFER_DST sobre AHB fmt 1 %ux%u + vkCmdBlitImage desde imagen OPTIMAL B8G8R8A8\n", w, h);
    if (!have_ahb || !vkGetAndroidHardwareBufferPropertiesANDROID) { FAIL("sin VK_ANDROID_external_memory_android_hardware_buffer"); return; }
    AHardwareBuffer_Desc d = {.width = w, .height = h, .layers = 1, .format = 1, .usage = 0x333};
    AHardwareBuffer *ahb = NULL;
    if (AHardwareBuffer_allocate(&d, &ahb)) { FAIL("AHardwareBuffer_allocate fmt1"); return; }
    AHardwareBuffer_Desc o; AHardwareBuffer_describe(ahb, &o);
    printf("    AHB: stride=%u px (%u B/fila)\n", o.stride, o.stride * 4);
    VkImage dst; VkDeviceMemory dmem; VkAndroidHardwareBufferPropertiesANDROID pr;
    if (import_ahb_image(ahb, VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_TILING_LINEAR, VK_IMAGE_USAGE_TRANSFER_DST_BIT, w, h, &dst, &dmem, &pr)) { AHardwareBuffer_release(ahb); return; }
    VkImageSubresource sr = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0}; VkSubresourceLayout sl;
    vkGetImageSubresourceLayout(dev, dst, &sr, &sl);
    printf("    vkGetImageSubresourceLayout(LINEAR): offset=%llu size=%llu rowPitch=%llu B (gralloc: %u B)\n", (unsigned long long)sl.offset,
           (unsigned long long)sl.size, (unsigned long long)sl.rowPitch, o.stride * 4);
    if (sl.rowPitch == (VkDeviceSize)o.stride * 4) PASS("rowPitch de la GPU == stride de gralloc"); else FAIL("rowPitch GPU (%llu) != stride gralloc (%u B): imagen sesgada en el X server", (unsigned long long)sl.rowPitch, o.stride * 4);
    // imagen de render normal (memoria de dispositivo, sin AHB)
    VkImageCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D, .format = VK_FORMAT_B8G8R8A8_UNORM, .extent = {w, h, 1}, .mipLevels = 1,
                            .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = VK_IMAGE_TILING_OPTIMAL,
                            .usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, .sharingMode = VK_SHARING_MODE_EXCLUSIVE};
    VkImage src; VkDeviceMemory smem;
    VkResult r = vkCreateImage(dev, &ci, NULL, &src);
    if (r) { FAIL("vkCreateImage(render) -> %s", vkres(r)); return; }
    VkMemoryRequirements mr; vkGetImageMemoryRequirements(dev, src, &mr);
    uint32_t ti = find_type(mr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0); if (ti == UINT32_MAX) ti = find_type(mr.memoryTypeBits, 0, 0);
    VkMemoryAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = mr.size, .memoryTypeIndex = ti};
    if ((r = vkAllocateMemory(dev, &ai, NULL, &smem)) || (r = vkBindImageMemory(dev, src, smem, 0))) { FAIL("memoria de la imagen de render -> %s", vkres(r)); return; }
    VkBuffer stg; VkDeviceMemory sm; uint32_t *sp;
    if (make_pattern_buffer(w, h, &stg, &sm, &sp)) return;
    child_t ch; rsp_t hello;
    if (spawn_xserver(ahb, relock, &ch, &hello)) return;
    for (int k = 1; k <= frames; k++) {
        for (uint32_t y = 0; y < h; y++) for (uint32_t x = 0; x < w; x++) sp[(size_t)y * w + x] = pat(x, y, (uint32_t)k, 0);
        cb_begin();
        copy_pattern_to_image(src, stg, w, h, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        img_barrier(src, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
        img_barrier(dst, k == 1 ? VK_IMAGE_LAYOUT_UNDEFINED : VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0, VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
        VkImageBlit bl = {.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .srcOffsets = {{0, 0, 0}, {(int32_t)w, (int32_t)h, 1}},
                          .dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .dstOffsets = {{0, 0, 0}, {(int32_t)w, (int32_t)h, 1}}};
        vkCmdBlitImage(cb, src, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, dst, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &bl, VK_FILTER_NEAREST);
        img_barrier(dst, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL, VK_ACCESS_TRANSFER_WRITE_BIT, 0, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT);
        double ms = 0; r = cb_submit_wait(&ms);
        if (r) { FAIL("frame %d: submit/wait -> %s (%d)", k, vkres(r), r); break; }
        // destino R8G8B8A8: los bytes en memoria salen R,G,B,A -> como uint32 LE es el patron con R/B intercambiados
        cmd_t c = {(uint32_t)k, 1}; rsp_t rr;
        write(ch.cmd, &c, sizeof c);
        if (read(ch.res, &rr, sizeof rr) != sizeof rr) { FAIL("frame %d: el hijo murio", k); break; }
        if (rr.bad == 0) PASS("frame %d: el 'X server' ve el blit (bytes R,G,B,A en memoria => en Winlator saldra con R/B intercambiados salvo opcion 'Swap R/B'); fence %.2f ms", k, ms);
        else { FAIL("frame %d: %u/%u pixeles distintos, primero en (%u,%u) leyo 0x%08x", k, rr.bad, w * h, rr.fx, rr.fy, rr.got); if (k == 1) guess_pitch(ahb, w, h, (uint32_t)k, 1, o.stride); }
    }
    end_xserver(&ch);
    vkDeviceWaitIdle(dev);
    AHardwareBuffer_release(ahb);
}

// ---------------------------------------------------------------- T5..T7: backends de memoria host-visible del Wrapper
static int gpu_fill_and_check_map(VkBuffer buf, const uint32_t *cpu_view, size_t len, const char *what) {
    // la GPU rellena con 0xA5A5A5A5 y la CPU lo lee por SU mapeo (mmap del fd) tras el fence; luego la CPU escribe y la GPU copia a otro buffer
    cb_begin();
    vkCmdFillBuffer(cb, buf, 0, len, 0xA5A5A5A5u);
    VkMemoryBarrier mb = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT, .dstAccessMask = VK_ACCESS_HOST_READ_BIT};
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &mb, 0, NULL, 0, NULL);
    double ms; VkResult r = cb_submit_wait(&ms);
    if (r) { FAIL("%s: submit fill -> %s", what, vkres(r)); return -1; }
    size_t bad = 0;
    for (size_t i = 0; i < len / 4; i++) if (cpu_view[i] != 0xA5A5A5A5u) bad++;
    if (!bad) PASS("%s: la CPU ve lo que escribio la GPU por el mmap del fd (fence %.2f ms)", what, ms);
    else FAIL("%s: %zu/%zu palabras no coinciden tras el fence (GPU->CPU sin coherencia; primera=0x%08x)", what, bad, len / 4, cpu_view[0]);
    return bad ? -1 : 0;
}
static void t5_dmabuf(const char *heap) {
    printf("\n== T5) backend 'dmaheap' del Wrapper: %s -> vkGetMemoryFdPropertiesKHR(DMA_BUF) + VkImportMemoryFdInfoKHR + mmap del fd\n", heap);
    if (!have_dmabuf || !have_extfd || !vkGetMemoryFdPropertiesKHR) { FAIL("faltan VK_EXT_external_memory_dma_buf / VK_KHR_external_memory_fd"); return; }
    const size_t len = 4u << 20;
    int hfd = open(heap, O_RDONLY | O_CLOEXEC);
    if (hfd < 0) { FAIL("open(%s) errno=%d (%s)", heap, errno, strerror(errno)); return; }
    struct dma_heap_allocation_data a = {.len = len, .fd = 0, .fd_flags = O_RDWR | O_CLOEXEC};
    if (ioctl(hfd, DMA_HEAP_IOCTL_ALLOC, &a) < 0) { FAIL("DMA_HEAP_IOCTL_ALLOC errno=%d", errno); close(hfd); return; }
    VkMemoryFdPropertiesKHR fp = {.sType = VK_STRUCTURE_TYPE_MEMORY_FD_PROPERTIES_KHR};
    VkResult r = vkGetMemoryFdPropertiesKHR(dev, VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT, (int)a.fd, &fp);
    if (r) { FAIL("vkGetMemoryFdPropertiesKHR(DMA_BUF) -> %s (%d)", vkres(r), r); return; }
    printf("    memoryTypeBits=0x%x\n", fp.memoryTypeBits);
    uint32_t ti = find_type(fp.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, 0);
    if (ti == UINT32_MAX) ti = find_type(fp.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT, 0);
    if (ti == UINT32_MAX) { FAIL("ningun tipo HOST_VISIBLE en memoryTypeBits=0x%x", fp.memoryTypeBits); return; }
    VkImportMemoryFdInfoKHR imp = {.sType = VK_STRUCTURE_TYPE_IMPORT_MEMORY_FD_INFO_KHR, .handleType = VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT, .fd = dup((int)a.fd)};
    VkMemoryAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .pNext = &imp, .allocationSize = len, .memoryTypeIndex = ti};
    VkDeviceMemory mem;
    r = vkAllocateMemory(dev, &ai, NULL, &mem);
    if (r) { FAIL("vkAllocateMemory(import DMA_BUF, tipo %u) -> %s (%d)", ti, vkres(r), r); return; }
    PASS("import de dma-buf de %s como VkDeviceMemory (tipo %u flags 0x%x)", heap, ti, mp.memoryTypes[ti].propertyFlags);
    VkBuffer buf; VkBufferCreateInfo bi = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = len, .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT, .sharingMode = VK_SHARING_MODE_EXCLUSIVE};
    vkCreateBuffer(dev, &bi, NULL, &buf);
    VkMemoryRequirements mr; vkGetBufferMemoryRequirements(dev, buf, &mr);
    if (!(mr.memoryTypeBits >> ti & 1)) INFO("el VkBuffer no admite el tipo %u (bits 0x%x)", ti, mr.memoryTypeBits);
    r = vkBindBufferMemory(dev, buf, mem, 0);
    if (r) { FAIL("vkBindBufferMemory -> %s", vkres(r)); return; }
    uint32_t *p = mmap(NULL, len, PROT_READ | PROT_WRITE, MAP_SHARED, (int)a.fd, 0);
    if (p == MAP_FAILED) { FAIL("mmap del dma-buf errno=%d", errno); return; }
    gpu_fill_and_check_map(buf, p, len, "GPU->CPU");
    // CPU -> GPU: la CPU escribe por mmap, la GPU copia a un segundo buffer (memoria normal) y la CPU lo lee con vkMapMemory
    for (size_t i = 0; i < len / 4; i++) p[i] = (uint32_t)i * 2654435761u;
    VkBuffer b2; VkDeviceMemory m2; void *p2 = NULL;
    r = mk_buffer(len, VK_BUFFER_USAGE_TRANSFER_DST_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &b2, &m2, &p2);
    if (r) { FAIL("buffer destino -> %s", vkres(r)); return; }
    cb_begin();
    VkBufferCopy cp = {0, 0, len};
    vkCmdCopyBuffer(cb, buf, b2, 1, &cp);
    double ms; r = cb_submit_wait(&ms);
    size_t bad = 0;
    for (size_t i = 0; i < len / 4; i++) if (((uint32_t *)p2)[i] != (uint32_t)i * 2654435761u) bad++;
    if (!r && !bad) PASS("CPU->GPU: la GPU lee lo que la CPU escribio por mmap"); else FAIL("CPU->GPU: r=%s, %zu diferencias", vkres(r), bad);
    munmap(p, len);
    vkDeviceWaitIdle(dev);
    close(a.fd); close(hfd);
}
static void t6_opaque(void) {
    printf("\n== T6) backend 'opaque fd' del Wrapper: VkExportMemoryAllocateInfo{OPAQUE_FD} + vkGetMemoryFdKHR + lseek(SEEK_END) + mmap del fd\n");
    if (!have_extfd || !vkGetMemoryFdKHR) { FAIL("falta VK_KHR_external_memory_fd"); return; }
    const size_t len = 4u << 20;
    VkBuffer buf; VkBufferCreateInfo bi = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = len, .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT, .sharingMode = VK_SHARING_MODE_EXCLUSIVE};
    vkCreateBuffer(dev, &bi, NULL, &buf);
    VkMemoryRequirements mr; vkGetBufferMemoryRequirements(dev, buf, &mr);
    uint32_t ti = find_type(mr.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, 0);
    if (ti == UINT32_MAX) { FAIL("sin tipo HOST_VISIBLE|COHERENT"); return; }
    VkExportMemoryAllocateInfo ex = {.sType = VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO, .handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT};
    VkMemoryAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .pNext = &ex, .allocationSize = len, .memoryTypeIndex = ti};
    VkDeviceMemory mem;
    VkResult r = vkAllocateMemory(dev, &ai, NULL, &mem);
    if (r) { FAIL("vkAllocateMemory(export OPAQUE_FD) -> %s (%d)", vkres(r), r); return; }
    VkMemoryGetFdInfoKHR gi = {.sType = VK_STRUCTURE_TYPE_MEMORY_GET_FD_INFO_KHR, .memory = mem, .handleType = VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT};
    int fd = -1;
    r = vkGetMemoryFdKHR(dev, &gi, &fd);
    if (r || fd < 0) { FAIL("vkGetMemoryFdKHR -> %s fd=%d", vkres(r), fd); return; }
    off_t sz = lseek(fd, 0, SEEK_END);
    if ((size_t)sz >= len) PASS("fd exportado, lseek(SEEK_END)=%lld (MapMemory2KHR del Wrapper lo usa)", (long long)sz); else FAIL("lseek(SEEK_END)=%lld < %zu", (long long)sz, len);
    vkBindBufferMemory(dev, buf, mem, 0);
    uint32_t *p = mmap(NULL, len, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (p == MAP_FAILED) { FAIL("mmap(fd opaco) errno=%d (%s): el Wrapper NO podra mapear memoria host-visible", errno, strerror(errno)); return; }
    PASS("mmap(fd opaco) OK");
    void *hole = mmap(NULL, len, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    void *q = mmap(hole, len, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED, fd, 0);
    if (q == hole) PASS("mmap(MAP_FIXED) del fd opaco OK (memoria 'placed')"); else FAIL("mmap(MAP_FIXED) fallo errno=%d", errno);
    gpu_fill_and_check_map(buf, p, len, "GPU->CPU (opaque)");
    munmap(hole, len); munmap(p, len); close(fd);
    vkDeviceWaitIdle(dev);
}
static void t7_ahb_export(void) {
    printf("\n== T7) backend 'ahb' del Wrapper: VkExportMemoryAllocateInfo{AHB} + vkGetMemoryAndroidHardwareBufferANDROID + lock CPU\n");
    if (!have_ahb || !vkGetMemoryAndroidHardwareBufferANDROID) { FAIL("falta VK_ANDROID_external_memory_android_hardware_buffer"); return; }
    const size_t len = 4u << 20;
    VkBuffer buf; VkExternalMemoryBufferCreateInfo eb = {.sType = VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_BUFFER_CREATE_INFO, .handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_ANDROID_HARDWARE_BUFFER_BIT_ANDROID};
    VkBufferCreateInfo bi = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .pNext = &eb, .size = len, .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT, .sharingMode = VK_SHARING_MODE_EXCLUSIVE};
    VkResult r = vkCreateBuffer(dev, &bi, NULL, &buf);
    if (r) { FAIL("vkCreateBuffer(ext AHB) -> %s (%d)", vkres(r), r); return; }
    VkMemoryRequirements mr; vkGetBufferMemoryRequirements(dev, buf, &mr);
    uint32_t ti = find_type(mr.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, 0);
    if (ti == UINT32_MAX) { FAIL("sin tipo HOST_VISIBLE|COHERENT"); return; }
    VkExportMemoryAllocateInfo ex = {.sType = VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO, .handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_ANDROID_HARDWARE_BUFFER_BIT_ANDROID};
    VkMemoryAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .pNext = &ex, .allocationSize = len, .memoryTypeIndex = ti};
    VkDeviceMemory mem;
    r = vkAllocateMemory(dev, &ai, NULL, &mem);
    if (r) { FAIL("vkAllocateMemory(export AHB, sin imagen dedicada) -> %s (%d)", vkres(r), r); return; }
    VkMemoryGetAndroidHardwareBufferInfoANDROID gi = {.sType = VK_STRUCTURE_TYPE_MEMORY_GET_ANDROID_HARDWARE_BUFFER_INFO_ANDROID, .memory = mem};
    AHardwareBuffer *ahb = NULL;
    r = vkGetMemoryAndroidHardwareBufferANDROID(dev, &gi, &ahb);
    if (r || !ahb) { FAIL("vkGetMemoryAndroidHardwareBufferANDROID -> %s (%d)", vkres(r), r); return; }
    AHardwareBuffer_Desc o; AHardwareBuffer_describe(ahb, &o);
    printf("    AHB exportado: %ux%u format=%u usage=0x%llx stride=%u\n", o.width, o.height, o.format, (unsigned long long)o.usage, o.stride);
    vkBindBufferMemory(dev, buf, mem, 0);
    void *p = NULL;
    if (AHardwareBuffer_lock(ahb, AHARDWAREBUFFER_USAGE_CPU_READ_OFTEN | AHARDWAREBUFFER_USAGE_CPU_WRITE_OFTEN, -1, NULL, &p)) { FAIL("AHardwareBuffer_lock del AHB exportado (usage 0x%llx)", (unsigned long long)o.usage); return; }
    PASS("AHB exportado y bloqueable por CPU");
    gpu_fill_and_check_map(buf, p, len, "GPU->CPU (ahb)");
    AHardwareBuffer_unlock(ahb, NULL);
    AHardwareBuffer_release(ahb);
    vkDeviceWaitIdle(dev);
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    const char *mode = NULL, *path = NULL, *only = NULL;
    uint32_t w = 1280, h = 720; int frames = 5, relock = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--lib") || !strcmp(argv[i], "--hal")) { mode = argv[i]; path = i + 1 < argc ? argv[++i] : NULL; }
        else if (!strcmp(argv[i], "--system")) mode = argv[i];
        else if (!strcmp(argv[i], "--w") && i + 1 < argc) w = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--h") && i + 1 < argc) h = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--frames") && i + 1 < argc) frames = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--relock") && i + 1 < argc) relock = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--only") && i + 1 < argc) only = argv[++i];
    }
    if (!mode || (strcmp(mode, "--system") && !path)) { printf("uso: %s (--lib RUTA | --hal RUTA | --system) [--w N --h N --frames N --relock 0|1 --only t1,t2,t3,t4,t5,t6,t7]\n", argv[0]); return 2; }
    p_getNativeHandle = (PFN_gnh)dlsym(RTLD_DEFAULT, "AHardwareBuffer_getNativeHandle");
    if (load_driver(mode, path)) return 1;
    if (init_vulkan()) return 1;
#define RUN(tag, call) do { if (!only || strstr(only, tag)) { call; } } while (0)
    RUN("t1", t1_format_probe());
    RUN("t2", t2_ahb_props());
    RUN("t3", t3_direct(w, h, frames, relock));
    RUN("t4", t4_blit(w, h, frames, relock));
    RUN("t5", t5_dmabuf("/dev/dma_heap/system-uncached"));
    RUN("t5", t5_dmabuf("/dev/dma_heap/system"));
    RUN("t6", t6_opaque());
    RUN("t7", t7_ahb_export());
    printf("\nRESUMEN: %d PASS, %d FAIL, %d info\n", g_pass, g_fail, g_info);
    return g_fail ? 1 : 0;
}
