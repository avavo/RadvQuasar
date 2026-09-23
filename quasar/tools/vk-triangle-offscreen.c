/* Offscreen Vulkan graphics proof for the Xclipse 940.
 *
 * By default the ICD is dlopen'd directly, exactly like the compute harnesses.
 * Passing "system" instead loads Android's libvulkan.so so the identical test
 * can be run through the production Samsung loader/ICD path.  A real vertex
 * buffer feeds one triangle into a VS, a constant-red FS writes an RGBA8 render
 * target, and the image is copied back into a host-visible buffer surrounded
 * by byte guards.  A tiny CPU rasterizer checks every pixel, so pipeline
 * creation or queue completion alone can never count as success.
 */
#define VK_NO_PROTOTYPES
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <vulkan/vulkan.h>

enum { WIDTH = 64, HEIGHT = 64, GUARD_BYTES = 256 };
static PFN_vkGetInstanceProcAddr gipa;
#define IFN(inst, name) ((PFN_##name)gipa((inst), #name))

static const char *rname(VkResult r)
{
    switch (r) {
    case VK_SUCCESS: return "VK_SUCCESS";
    case VK_TIMEOUT: return "VK_TIMEOUT";
    case VK_ERROR_OUT_OF_HOST_MEMORY: return "OUT_OF_HOST_MEMORY";
    case VK_ERROR_OUT_OF_DEVICE_MEMORY: return "OUT_OF_DEVICE_MEMORY";
    case VK_ERROR_INITIALIZATION_FAILED: return "INITIALIZATION_FAILED";
    case VK_ERROR_DEVICE_LOST: return "DEVICE_LOST";
    case VK_ERROR_MEMORY_MAP_FAILED: return "MEMORY_MAP_FAILED";
    case VK_ERROR_FORMAT_NOT_SUPPORTED: return "FORMAT_NOT_SUPPORTED";
    default: return "OTHER";
    }
}

#define CHECK(expr, what)                                                        \
    do {                                                                         \
        VkResult _r = (expr);                                                    \
        printf("%s=%s\n", (what), rname(_r));                                  \
        if (_r != VK_SUCCESS) return 1;                                          \
    } while (0)

static uint32_t *read_spirv(const char *path, size_t *bytes)
{
    FILE *f = fopen(path, "rb");
    uint32_t *w;
    long n;
    if (!f) { printf("spirv_open=FAIL path=%s\n", path); return NULL; }
    fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
    if (n <= 0 || (n & 3)) { fclose(f); return NULL; }
    w = malloc((size_t)n);
    if (!w || fread(w, 1, (size_t)n, f) != (size_t)n) {
        free(w); fclose(f); return NULL;
    }
    fclose(f); *bytes = (size_t)n; return w;
}

static int memory_type(const VkPhysicalDeviceMemoryProperties *mp,
                       uint32_t bits, VkMemoryPropertyFlags required,
                       VkMemoryPropertyFlags preferred)
{
    int fallback = -1;
    for (uint32_t i = 0; i < mp->memoryTypeCount; i++) {
        const VkMemoryPropertyFlags f = mp->memoryTypes[i].propertyFlags;
        if (!(bits & (1u << i)) || (f & required) != required) continue;
        if ((f & preferred) == preferred) return (int)i;
        if (fallback < 0) fallback = (int)i;
    }
    return fallback;
}

static float edge(float ax, float ay, float bx, float by, float px, float py)
{
    return (bx - ax) * (py - ay) - (by - ay) * (px - ax);
}

static void save_rgba(const char *kind, unsigned run, const uint8_t *rgba)
{
    const char *dir = getenv("QUASAR_CAPTURE_DIR");
    char path[512];
    if (!dir || !dir[0]) return;
    if (snprintf(path, sizeof(path), "%s/run-%02u-%s.rgba", dir, run, kind) >=
        (int)sizeof(path)) return;
    int fd = open(path, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (fd < 0) {
        printf("capture_rgba=FAIL path=%s errno=%d\n", path, errno);
        return;
    }
    size_t done = 0;
    while (done < WIDTH * HEIGHT * 4u) {
        ssize_t n = write(fd, rgba + done, WIDTH * HEIGHT * 4u - done);
        if (n <= 0) break;
        done += (size_t)n;
    }
    close(fd);
    printf("capture_rgba=%s path=%s bytes=%zu\n",
           done == WIDTH * HEIGHT * 4u ? "PASS" : "FAIL", path, done);
}

/* Ask Samsung's public libdrm_sgpu ABI to snapshot the device after the draw.
 * The open kernel implements this as SGPU_INFO_BPMD_TO_FD and dumps registers,
 * rings, BOs and VA mappings.  It is opt-in because production kernels may be
 * built without CONFIG_DRM_SGPU_BPMD_FILE_DUMP. */
static void dump_bpmd_if_requested(void)
{
    typedef int (*init_fn)(int, uint32_t *, uint32_t *, void **);
    typedef int (*deinit_fn)(void *);
    typedef int (*dump_fn)(void *, int, bool);
    typedef int (*dump_mem_fn)(void *, void *, uint32_t);
    const char *path = getenv("QUASAR_BPMD_PATH");
    void *lib, *device = NULL;
    init_fn initialize;
    deinit_fn deinitialize;
    dump_fn dump;
    dump_mem_fn dump_mem;
    uint32_t major = 0, minor = 0;
    int drm_fd, out_fd, r;

    if (!path || !path[0]) return;
    lib = dlopen("libdrm_sgpu.so", RTLD_NOW | RTLD_LOCAL);
    if (!lib) {
        printf("bpmd=UNAVAILABLE stage=dlopen error=%s\n", dlerror());
        return;
    }
    initialize = (init_fn)dlsym(lib, "amdgpu_device_initialize");
    deinitialize = (deinit_fn)dlsym(lib, "amdgpu_device_deinitialize");
    dump = (dump_fn)dlsym(lib, "sgpu_query_dump_bpmd_to_fd");
    dump_mem = (dump_mem_fn)dlsym(lib, "sgpu_query_dump_bpmd");
    if (!initialize || !deinitialize || !dump || !dump_mem) {
        printf("bpmd=UNAVAILABLE stage=symbols\n");
        dlclose(lib);
        return;
    }
    drm_fd = open("/dev/dri/renderD128", O_RDWR | O_CLOEXEC);
    if (drm_fd < 0) {
        printf("bpmd=UNAVAILABLE stage=open_drm errno=%d\n", errno);
        dlclose(lib);
        return;
    }
    r = initialize(drm_fd, &major, &minor, &device);
    if (r != 0) {
        printf("bpmd=UNAVAILABLE stage=device_initialize result=%d\n", r);
        close(drm_fd);
        dlclose(lib);
        return;
    }
    out_fd = open(path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    if (out_fd < 0) {
        printf("bpmd=UNAVAILABLE stage=open_output errno=%d\n", errno);
    } else {
        r = dump(device, out_fd, true);
        if (r != 0) {
            const int bytes = dump_mem(device, NULL, 0);
            if (bytes > 0 && bytes <= (1 << 30)) {
                uint8_t *data = malloc((size_t)bytes);
                int got = data ? dump_mem(device, data, (uint32_t)bytes) : -ENOMEM;
                ssize_t done = 0;
                while (got > 0 && done < got) {
                    const ssize_t n = write(out_fd, data + done, (size_t)(got - done));
                    if (n <= 0) { got = -errno; break; }
                    done += n;
                }
                printf("bpmd=%s mode=userptr fd_result=%d query_bytes=%d result=%d "
                       "written=%lld path=%s libdrm=%u.%u\n",
                       got > 0 && done == got ? "PASS" : "UNAVAILABLE",
                       r, bytes, got, (long long)done, path, major, minor);
                free(data);
            } else {
                printf("bpmd=UNAVAILABLE mode=userptr fd_result=%d query_result=%d "
                       "path=%s libdrm=%u.%u\n",
                       r, bytes, path, major, minor);
            }
        } else {
            printf("bpmd=PASS mode=fd result=0 path=%s libdrm=%u.%u\n",
                   path, major, minor);
        }
        close(out_fd);
    }
    deinitialize(device);
    close(drm_fd);
    dlclose(lib);
}

int main(int argc, char **argv)
{
    static const float vertices_tri[6] = {
        -0.75f, -0.75f,  0.75f, -0.75f,  0.0f, 0.75f,
    };
    /* A triangle far larger than the viewport: if any fragment can be produced
     * at all, this one covers every pixel. Removes coordinates, scale and
     * winding from the question. */
    static const float vertices_big[6] = {
        -4.0f, -4.0f,  4.0f, -4.0f,  0.0f, 4.0f,
    };
    const bool big_triangle = getenv("QUASAR_BIG_TRIANGLE") != NULL;
    const float *vertices = big_triangle ? vertices_big : vertices_tri;
    const VkDeviceSize pixel_bytes = WIDTH * HEIGHT * 4u;
    const VkDeviceSize readback_bytes = pixel_bytes + 2u * GUARD_BYTES;
    /* P6.6: snapshot of the live vkMapMemory image read, taken before the
     * image is unmapped, so the vkCmdCopyImageToBuffer readback can be
     * compared directly against the image instead of only against the ideal
     * triangle. Separates "copy path still buggy" from "rasterizer coverage
     * already known incomplete" (P6.3/P6.5) -- both look like wrong_pixel vs
     * `want`, but only the first one is this milestone's problem. */
    static uint8_t image_snapshot[HEIGHT][WIDTH][4];
    static bool image_snapshot_valid;
    size_t vs_bytes = 0, fs_bytes = 0;
    uint32_t *vs_code, *fs_code;
    void *lib;
    bool system_loader;
    VkInstance inst = VK_NULL_HANDLE;
    VkPhysicalDevice phys = VK_NULL_HANDLE;
    VkDevice dev = VK_NULL_HANDLE;
    VkQueue queue = VK_NULL_HANDLE;
    VkPhysicalDeviceMemoryProperties mp;
    VkBuffer vb = VK_NULL_HANDLE, readback = VK_NULL_HANDLE,
             alias = VK_NULL_HANDLE;
    VkDeviceMemory vb_mem = VK_NULL_HANDLE, readback_mem = VK_NULL_HANDLE,
                   image_mem = VK_NULL_HANDLE;
    VkImage image = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE;
    VkRenderPass render_pass = VK_NULL_HANDLE;
    VkFramebuffer framebuffer = VK_NULL_HANDLE;
    VkPipelineLayout pipeline_layout = VK_NULL_HANDLE;
    VkPipeline pipeline = VK_NULL_HANDLE;
    VkShaderModule vs = VK_NULL_HANDLE, fs = VK_NULL_HANDLE;
    VkCommandPool command_pool = VK_NULL_HANDLE;
    VkCommandBuffer command_buffer = VK_NULL_HANDLE;
    VkQueryPool query_pool = VK_NULL_HANDLE;
    uint8_t *pixels = NULL;
    uint32_t physical_count = 1, family_count = 0;
    int graphics_family = -1;
    const bool fill_only = getenv("QUASAR_FILL_ONLY") != NULL;
    const bool barrier_only = getenv("QUASAR_BARRIER_ONLY") != NULL;
    const bool no_draw = getenv("QUASAR_NO_DRAW") != NULL;
    const bool no_copy = getenv("QUASAR_NO_COPY") != NULL;
    const bool load_dont_care = getenv("QUASAR_LOAD_DONT_CARE") != NULL;
    /* Fills the image allocation with a known non-zero pattern through the
     * alias buffer, then reads it back through the IMAGE path. Tells "image
     * reads return zero whatever the memory holds" from "image reads work
     * but address the wrong place". */
    /* Renders the triangle normally, then reads the colour target back
     * through a BUFFER descriptor on the same allocation, bypassing the
     * image read path entirely. */
    const bool draw_alias = getenv("QUASAR_DRAW_ALIAS") != NULL;
    /* Fills the colour target with a known pattern, renders on top of it,
     * then reads it back through the buffer path: if the pattern survives
     * untouched, the colour buffer never wrote. */
    const bool fill_then_draw = getenv("QUASAR_FILL_THEN_DRAW") != NULL;
    const bool gpu_fill_image = getenv("QUASAR_GPU_FILL_IMAGE") != NULL;
    /* Reads the image memory through a BUFFER descriptor aliased onto the
     * same allocation: separates "image descriptor is wrong" from "the GPU
     * cannot reach this allocation". Implies the CPU seed. */
    const bool alias_buffer = getenv("QUASAR_ALIAS_BUFFER") != NULL;
    const bool need_alias = alias_buffer || gpu_fill_image || draw_alias ||
                            fill_then_draw;
    /* Seeds the image from the CPU and copies it out with the GPU: tells
     * "the GPU cannot write image memory" from "the GPU cannot reach image
     * memory at all". Implies a linear, preinitialised image. */
    const bool cpu_seed_image = alias_buffer ||
                                getenv("QUASAR_CPU_SEED_IMAGE") != NULL;
    const bool linear_image = cpu_seed_image ||
                              getenv("QUASAR_LINEAR_IMAGE") != NULL;
    const bool query_probe = getenv("QUASAR_QUERY_PROBE") != NULL;
    const char *repeat_text = getenv("QUASAR_REPEAT_COUNT");
    const unsigned repeat_count = repeat_text ? (unsigned)strtoul(repeat_text, NULL, 10) : 1u;
    const bool repeat_new_cb = getenv("QUASAR_REPEAT_NEW_CB") != NULL;
    bool any_failed = false;
    /* Overrides the image memory type, to test whether the texture unit
     * needs VRAM rather than GTT. */
    const char *force_img_type_s = getenv("QUASAR_IMAGE_MEM_TYPE");
    const int force_img_type = force_img_type_s ? atoi(force_img_type_s) : -1;
    /* Writes the image with a pure transfer clear instead of a render pass,
     * to tell "the render pass does not write" from "nothing writes the
     * image at all". */
    const bool clear_image = getenv("QUASAR_CLEAR_IMAGE") != NULL;
    const bool diagnostic_only = fill_only || barrier_only || no_draw ||
                                 no_copy || clear_image || alias_buffer ||
                                 gpu_fill_image;

    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc != 4) {
        printf("usage: vk-triangle-offscreen <icd.so|system> <vs.spv> <fs.spv>\n");
        return 2;
    }
    if (repeat_count < 1 || repeat_count > 100) {
        printf("repeat_count=INVALID value=%s\n", repeat_text ? repeat_text : "");
        return 2;
    }
    vs_code = read_spirv(argv[2], &vs_bytes);
    fs_code = read_spirv(argv[3], &fs_bytes);
    if (!vs_code || !fs_code) return 1;
    printf("triangle_target=%ux%u format=RGBA8 vs_bytes=%zu fs_bytes=%zu\n",
           WIDTH, HEIGHT, vs_bytes, fs_bytes);

    system_loader = strcmp(argv[1], "system") == 0;
    lib = dlopen(system_loader ? "libvulkan.so" : argv[1],
                 RTLD_NOW | RTLD_LOCAL);
    if (!lib) {
        printf("%s_dlopen=FAIL error=%s\n",
               system_loader ? "loader" : "icd", dlerror());
        return 1;
    }
    gipa = (PFN_vkGetInstanceProcAddr)dlsym(
        lib, system_loader ? "vkGetInstanceProcAddr"
                           : "vk_icdGetInstanceProcAddr");
    if (!gipa) {
        printf("%s_entry=FAIL\n", system_loader ? "loader" : "icd");
        return 1;
    }
    printf("%s_dlopen=PASS system_loader=%u\n",
           system_loader ? "loader" : "icd", system_loader);

    {
        VkApplicationInfo app = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
                                 .pApplicationName = "quasar-first-triangle",
                                 .apiVersion = VK_API_VERSION_1_1};
        VkInstanceCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
                                   .pApplicationInfo = &app};
        CHECK(IFN(NULL, vkCreateInstance)(&ci, NULL, &inst), "vkCreateInstance");
    }
    CHECK(IFN(inst, vkEnumeratePhysicalDevices)(inst, &physical_count, &phys),
          "vkEnumeratePhysicalDevices");
    if (!physical_count) return 1;
    {
        VkPhysicalDeviceProperties props;
        IFN(inst, vkGetPhysicalDeviceProperties)(phys, &props);
        printf("device_name=\"%s\" vendor=0x%04x device=0x%04x\n",
               props.deviceName, props.vendorID, props.deviceID);
    }
    IFN(inst, vkGetPhysicalDeviceMemoryProperties)(phys, &mp);
    IFN(inst, vkGetPhysicalDeviceQueueFamilyProperties)(phys, &family_count, NULL);
    {
        VkQueueFamilyProperties q[8];
        if (family_count > 8) family_count = 8;
        IFN(inst, vkGetPhysicalDeviceQueueFamilyProperties)(phys, &family_count, q);
        for (uint32_t i = 0; i < family_count; i++)
            if ((q[i].queueFlags & (VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_TRANSFER_BIT)) ==
                (VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_TRANSFER_BIT)) {
                graphics_family = (int)i; break;
            }
    }
    printf("graphics_queue_family=%d\n", graphics_family);
    if (graphics_family < 0) return 1;
    {
        const float priority = 1.0f;
        VkPhysicalDeviceFeatures available, enabled = {0};
        IFN(inst, vkGetPhysicalDeviceFeatures)(phys, &available);
        if (query_probe && !available.pipelineStatisticsQuery) {
            printf("pipeline_statistics_query=UNSUPPORTED\n");
            return 1;
        }
        enabled.pipelineStatisticsQuery = query_probe;
        VkDeviceQueueCreateInfo qi = {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
                                      .queueFamilyIndex = (uint32_t)graphics_family,
                                      .queueCount = 1, .pQueuePriorities = &priority};
        VkDeviceCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
                                 .queueCreateInfoCount = 1, .pQueueCreateInfos = &qi,
                                 .pEnabledFeatures = &enabled};
        CHECK(IFN(inst, vkCreateDevice)(phys, &ci, NULL, &dev), "vkCreateDevice");
    }
    {
        PFN_vkGetDeviceProcAddr gdpa = IFN(inst, vkGetDeviceProcAddr);
#define DFN(name) ((PFN_##name)gdpa(dev, #name))
        VkMemoryRequirements req;
        int type;
        void *mapped;

        DFN(vkGetDeviceQueue)(dev, (uint32_t)graphics_family, 0, &queue);

        if (query_probe) {
            VkQueryPoolCreateInfo qi = {.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
                .queryType = VK_QUERY_TYPE_PIPELINE_STATISTICS, .queryCount = 1,
                /* GEOMETRY_SHADER_* and CLIPPING_PRIMITIVES separate "NGG's export marked the
                 * primitive invalid" (a compiler-side bug) from "the fixed-function clip/rasterizer
                 * stage drops a primitive NGG said was valid" (a hardware/register-config issue):
                 * RADV maps NGG's primitive-export phase onto these counters even with no real
                 * geometry shader bound. */
                .pipelineStatistics = VK_QUERY_PIPELINE_STATISTIC_INPUT_ASSEMBLY_VERTICES_BIT |
                                      VK_QUERY_PIPELINE_STATISTIC_VERTEX_SHADER_INVOCATIONS_BIT |
                                      VK_QUERY_PIPELINE_STATISTIC_CLIPPING_INVOCATIONS_BIT |
                                      VK_QUERY_PIPELINE_STATISTIC_CLIPPING_PRIMITIVES_BIT |
                                      VK_QUERY_PIPELINE_STATISTIC_FRAGMENT_SHADER_INVOCATIONS_BIT};
            CHECK(DFN(vkCreateQueryPool)(dev, &qi, NULL, &query_pool), "vkCreateQueryPool(stats)");
        }

        /* Vertex buffer. */
        {
            VkBufferCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
                                     .size = sizeof(vertices_tri),
                                     .usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                                     .sharingMode = VK_SHARING_MODE_EXCLUSIVE};
            CHECK(DFN(vkCreateBuffer)(dev, &ci, NULL, &vb), "vkCreateBuffer(vertex)");
            DFN(vkGetBufferMemoryRequirements)(dev, vb, &req);
            type = memory_type(&mp, req.memoryTypeBits,
                               VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,
                               VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
            printf("vertex_memory_type=%d flags=0x%x bytes=%llu\n", type,
                   type >= 0 ? mp.memoryTypes[type].propertyFlags : 0,
                   (unsigned long long)req.size);
            if (type < 0) return 1;
            VkMemoryAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
                                       .allocationSize = req.size,
                                       .memoryTypeIndex = (uint32_t)type};
            CHECK(DFN(vkAllocateMemory)(dev, &ai, NULL, &vb_mem), "vkAllocateMemory(vertex)");
            CHECK(DFN(vkBindBufferMemory)(dev, vb, vb_mem, 0), "vkBindBufferMemory(vertex)");
            CHECK(DFN(vkMapMemory)(dev, vb_mem, 0, sizeof(vertices_tri), 0, &mapped),
                  "vkMapMemory(vertex)");
            memcpy(mapped, vertices, sizeof(vertices_tri));
            DFN(vkUnmapMemory)(dev, vb_mem);
        }

        /* Guarded readback buffer. */
        {
            VkBufferCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
                                     .size = readback_bytes,
                                     .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                                     .sharingMode = VK_SHARING_MODE_EXCLUSIVE};
            CHECK(DFN(vkCreateBuffer)(dev, &ci, NULL, &readback), "vkCreateBuffer(readback)");
            DFN(vkGetBufferMemoryRequirements)(dev, readback, &req);
            type = memory_type(&mp, req.memoryTypeBits,
                               VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,
                               VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
            printf("readback_memory_type=%d flags=0x%x bytes=%llu\n", type,
                   type >= 0 ? mp.memoryTypes[type].propertyFlags : 0,
                   (unsigned long long)req.size);
            if (type < 0) return 1;
            VkMemoryAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
                                       .allocationSize = req.size,
                                       .memoryTypeIndex = (uint32_t)type};
            CHECK(DFN(vkAllocateMemory)(dev, &ai, NULL, &readback_mem),
                  "vkAllocateMemory(readback)");
            CHECK(DFN(vkBindBufferMemory)(dev, readback, readback_mem, 0),
                  "vkBindBufferMemory(readback)");
            CHECK(DFN(vkMapMemory)(dev, readback_mem, 0, readback_bytes, 0, &mapped),
                  "vkMapMemory(readback-seed)");
            memset(mapped, 0xcd, (size_t)readback_bytes);
            DFN(vkUnmapMemory)(dev, readback_mem);
        }

        /* Offscreen color image. */
        {
            VkImageCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
                .imageType = VK_IMAGE_TYPE_2D, .format = VK_FORMAT_R8G8B8A8_UNORM,
                .extent = {WIDTH, HEIGHT, 1}, .mipLevels = 1, .arrayLayers = 1,
                .samples = VK_SAMPLE_COUNT_1_BIT,
                .tiling = linear_image ? VK_IMAGE_TILING_LINEAR : VK_IMAGE_TILING_OPTIMAL,
                .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
                         VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
                         VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
                .initialLayout = cpu_seed_image ? VK_IMAGE_LAYOUT_PREINITIALIZED
                                                : VK_IMAGE_LAYOUT_UNDEFINED};
            CHECK(DFN(vkCreateImage)(dev, &ci, NULL, &image), "vkCreateImage(color)");
            printf("image_tiling=%s\n", linear_image ? "linear" : "optimal");
            DFN(vkGetImageMemoryRequirements)(dev, image, &req);
            for (uint32_t i = 0; i < mp.memoryTypeCount; i++) {
                const uint32_t h = mp.memoryTypes[i].heapIndex;
                printf("mem_type[%u] flags=0x%x heap=%u heap_size=%lluMB heap_flags=0x%x\n",
                       i, mp.memoryTypes[i].propertyFlags, h,
                       (unsigned long long)(mp.memoryHeaps[h].size >> 20),
                       mp.memoryHeaps[h].flags);
            }
            printf("image_type_bits=0x%x\n", req.memoryTypeBits);
            type = memory_type(&mp, req.memoryTypeBits, 0,
                               VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
            if (force_img_type >= 0) {
                if (!(req.memoryTypeBits & (1u << (unsigned)force_img_type))) {
                    printf("image_mem_type_override=REFUSED type=%d not in bits=0x%x\n",
                           force_img_type, req.memoryTypeBits);
                    return 1;
                }
                printf("image_mem_type_override=%d (was %d)\n", force_img_type, type);
                type = force_img_type;
            }
            printf("image_memory_type=%d bytes=%llu alignment=%llu\n", type,
                   (unsigned long long)req.size, (unsigned long long)req.alignment);
            if (type < 0) return 1;
            VkMemoryAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
                                       .allocationSize = req.size,
                                       .memoryTypeIndex = (uint32_t)type};
            CHECK(DFN(vkAllocateMemory)(dev, &ai, NULL, &image_mem),
                  "vkAllocateMemory(color)");
            CHECK(DFN(vkBindImageMemory)(dev, image, image_mem, 0),
                  "vkBindImageMemory(color)");
            if (cpu_seed_image) {
                /* Write the expected final image from the CPU, so the only GPU
                 * work left is reading it back. */
                VkImageSubresource sub = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                                          .mipLevel = 0, .arrayLayer = 0};
                VkSubresourceLayout sl;
                void *seed = NULL;
                DFN(vkGetImageSubresourceLayout)(dev, image, &sub, &sl);
                CHECK(DFN(vkMapMemory)(dev, image_mem, 0, VK_WHOLE_SIZE, 0, &seed),
                      "vkMapMemory(image-seed)");
                for (unsigned y = 0; y < HEIGHT; y++) {
                    uint8_t *row = (uint8_t *)seed + sl.offset + y * sl.rowPitch;
                    for (unsigned x = 0; x < WIDTH; x++) {
                        row[4u * x + 0] = 0x00; row[4u * x + 1] = 0x00;
                        row[4u * x + 2] = 0x00; row[4u * x + 3] = 0xff;
                    }
                }
                {
                    VkMappedMemoryRange flush = {.sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE,
                                                 .memory = image_mem,
                                                 .offset = 0, .size = VK_WHOLE_SIZE};
                    CHECK(DFN(vkFlushMappedMemoryRanges)(dev, 1, &flush),
                          "vkFlushMappedMemoryRanges(image-seed)");
                }
                DFN(vkUnmapMemory)(dev, image_mem);
                printf("image_cpu_seed=done row_pitch=%llu offset=%llu\n",
                       (unsigned long long)sl.rowPitch, (unsigned long long)sl.offset);
            }
            if (need_alias) {
                /* A buffer over the very same allocation the image is bound to. */
                VkBufferCreateInfo bci = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
                    .size = (VkDeviceSize)WIDTH * HEIGHT * 4u,
                    .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT |
                             VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                    .sharingMode = VK_SHARING_MODE_EXCLUSIVE};
                VkMemoryRequirements br;
                CHECK(DFN(vkCreateBuffer)(dev, &bci, NULL, &alias), "vkCreateBuffer(alias)");
                DFN(vkGetBufferMemoryRequirements)(dev, alias, &br);
                printf("alias_buffer size=%llu alignment=%llu type_bits=0x%x\n",
                       (unsigned long long)br.size, (unsigned long long)br.alignment,
                       br.memoryTypeBits);
                CHECK(DFN(vkBindBufferMemory)(dev, alias, image_mem, 0),
                      "vkBindBufferMemory(alias onto image memory)");
            }
            VkImageViewCreateInfo vi = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
                .image = image, .viewType = VK_IMAGE_VIEW_TYPE_2D,
                .format = VK_FORMAT_R8G8B8A8_UNORM,
                .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
            CHECK(DFN(vkCreateImageView)(dev, &vi, NULL, &view), "vkCreateImageView");
        }

        /* Render pass and framebuffer. */
        {
            VkAttachmentDescription attachment = {
                .format = VK_FORMAT_R8G8B8A8_UNORM, .samples = VK_SAMPLE_COUNT_1_BIT,
                .loadOp = load_dont_care ? VK_ATTACHMENT_LOAD_OP_DONT_CARE
                                         : VK_ATTACHMENT_LOAD_OP_CLEAR,
                .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
                .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
                .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
                .initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                .finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
            VkAttachmentReference ref = {0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
            VkSubpassDescription sub = {.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
                                        .colorAttachmentCount = 1,
                                        .pColorAttachments = &ref};
            VkRenderPassCreateInfo rp = {.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
                                         .attachmentCount = 1, .pAttachments = &attachment,
                                         .subpassCount = 1, .pSubpasses = &sub};
            CHECK(DFN(vkCreateRenderPass)(dev, &rp, NULL, &render_pass), "vkCreateRenderPass");
            VkFramebufferCreateInfo fi = {.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
                .renderPass = render_pass, .attachmentCount = 1, .pAttachments = &view,
                .width = WIDTH, .height = HEIGHT, .layers = 1};
            CHECK(DFN(vkCreateFramebuffer)(dev, &fi, NULL, &framebuffer), "vkCreateFramebuffer");
        }

        /* Shader modules and minimal fixed-function state. */
        {
            VkShaderModuleCreateInfo sm = {.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
            sm.codeSize = vs_bytes; sm.pCode = vs_code;
            CHECK(DFN(vkCreateShaderModule)(dev, &sm, NULL, &vs), "vkCreateShaderModule(VS)");
            sm.codeSize = fs_bytes; sm.pCode = fs_code;
            CHECK(DFN(vkCreateShaderModule)(dev, &sm, NULL, &fs), "vkCreateShaderModule(FS)");
            VkPipelineLayoutCreateInfo li = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
            CHECK(DFN(vkCreatePipelineLayout)(dev, &li, NULL, &pipeline_layout),
                  "vkCreatePipelineLayout");

            VkPipelineShaderStageCreateInfo stages[2] = {
                {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                 .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = vs, .pName = "main"},
                {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                 .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = fs, .pName = "main"},
            };
            VkVertexInputBindingDescription binding = {0, 2u * sizeof(float),
                                                        VK_VERTEX_INPUT_RATE_VERTEX};
            VkVertexInputAttributeDescription attribute = {0, 0, VK_FORMAT_R32G32_SFLOAT, 0};
            VkPipelineVertexInputStateCreateInfo vertex = {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
                .vertexBindingDescriptionCount = 1, .pVertexBindingDescriptions = &binding,
                .vertexAttributeDescriptionCount = 1, .pVertexAttributeDescriptions = &attribute};
            VkPipelineInputAssemblyStateCreateInfo ia = {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
                .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
            VkViewport viewport = {0, 0, WIDTH, HEIGHT, 0, 1};
            VkRect2D scissor = {{0, 0}, {WIDTH, HEIGHT}};
            VkPipelineViewportStateCreateInfo vp = {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
                .viewportCount = 1, .pViewports = &viewport,
                .scissorCount = 1, .pScissors = &scissor};
            VkPipelineRasterizationStateCreateInfo rs = {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
                .polygonMode = VK_POLYGON_MODE_FILL, .cullMode = VK_CULL_MODE_NONE,
                .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE, .lineWidth = 1.0f};
            VkPipelineMultisampleStateCreateInfo ms = {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
                .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT};
            VkPipelineColorBlendAttachmentState ba = {
                .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                  VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT};
            VkPipelineColorBlendStateCreateInfo blend = {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
                .attachmentCount = 1, .pAttachments = &ba};
            VkGraphicsPipelineCreateInfo gp = {.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
                .stageCount = 2, .pStages = stages, .pVertexInputState = &vertex,
                .pInputAssemblyState = &ia, .pViewportState = &vp,
                .pRasterizationState = &rs, .pMultisampleState = &ms,
                .pColorBlendState = &blend, .layout = pipeline_layout,
                .renderPass = render_pass, .subpass = 0};
            CHECK(DFN(vkCreateGraphicsPipelines)(dev, VK_NULL_HANDLE, 1, &gp, NULL, &pipeline),
                  "vkCreateGraphicsPipelines");
            printf("graphics_pipeline=PASS vertex_stride=8 attribute=R32G32_SFLOAT\n");
        }

        /* Draw, transition, copy, and complete on the GPU. */
        {
            VkCommandPoolCreateInfo pi = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
                                          .queueFamilyIndex = (uint32_t)graphics_family};
            CHECK(DFN(vkCreateCommandPool)(dev, &pi, NULL, &command_pool),
                  "vkCreateCommandPool");
        }
        for (unsigned run = 1; run <= repeat_count; run++) {
            printf("repeat_run=%u of %u cb=%s\n", run, repeat_count,
                   repeat_new_cb ? "new" : "same");
            image_snapshot_valid = false;
            if (run == 1 || repeat_new_cb) {
            VkCommandBufferAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
                .commandPool = command_pool, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
                .commandBufferCount = 1};
            CHECK(DFN(vkAllocateCommandBuffers)(dev, &ai, &command_buffer),
                  "vkAllocateCommandBuffers");
            VkCommandBufferBeginInfo bi = {
                .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
                .flags = (repeat_count == 1 || repeat_new_cb) ?
                         VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT : 0,
            };
            CHECK(DFN(vkBeginCommandBuffer)(command_buffer, &bi), "vkBeginCommandBuffer");
            if (query_probe) {
                DFN(vkCmdResetQueryPool)(command_buffer, query_pool, 0, 1);
                DFN(vkCmdBeginQuery)(command_buffer, query_pool, 0, 0);
            }
            VkImageMemoryBarrier to_color = {.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
                .srcAccessMask = cpu_seed_image ? VK_ACCESS_HOST_WRITE_BIT : 0,
                .dstAccessMask = cpu_seed_image ? VK_ACCESS_TRANSFER_READ_BIT
                               : clear_image   ? VK_ACCESS_TRANSFER_WRITE_BIT
                                               : VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                .oldLayout = cpu_seed_image ? VK_IMAGE_LAYOUT_PREINITIALIZED
                                            : VK_IMAGE_LAYOUT_UNDEFINED,
                .newLayout = gpu_fill_image ? VK_IMAGE_LAYOUT_GENERAL
                           : cpu_seed_image ? VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL
                           : clear_image   ? VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL
                                           : VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .image = image,
                .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
            if (!fill_only)
                DFN(vkCmdPipelineBarrier)(command_buffer,
                    cpu_seed_image ? VK_PIPELINE_STAGE_HOST_BIT
                                   : VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                    (clear_image || cpu_seed_image)
                        ? VK_PIPELINE_STAGE_TRANSFER_BIT
                        : VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                    0, 0, NULL, 0, NULL, 1, &to_color);
            if (fill_then_draw) {
                /* Seed the allocation, then let the render pass run on top. */
                VkMemoryBarrier seeded = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
                    .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
                    .dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
                                     VK_ACCESS_COLOR_ATTACHMENT_READ_BIT};
                DFN(vkCmdFillBuffer)(command_buffer, alias, 0,
                                     (VkDeviceSize)WIDTH * HEIGHT * 4u, 0xff000000u);
                DFN(vkCmdPipelineBarrier)(command_buffer, VK_PIPELINE_STAGE_TRANSFER_BIT,
                    VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, 0, 1, &seeded,
                    0, NULL, 0, NULL);
            }
            VkClearValue clear = {.color = {{0.0f, 0.0f, 0.0f, 1.0f}}};
            VkRenderPassBeginInfo rbi = {.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
                .renderPass = render_pass, .framebuffer = framebuffer,
                .renderArea = {{0, 0}, {WIDTH, HEIGHT}}, .clearValueCount = 1,
                .pClearValues = &clear};
            if (gpu_fill_image) {
                /* Write the allocation AFTER the layout transition, so no
                 * discard can throw the pattern away. */
                DFN(vkCmdFillBuffer)(command_buffer, alias, 0,
                                     (VkDeviceSize)WIDTH * HEIGHT * 4u, 0xff804020u);
                {
                    VkImageMemoryBarrier to_src = {.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
                        .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
                        .dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT,
                        .oldLayout = VK_IMAGE_LAYOUT_GENERAL,
                        .newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .image = image,
                        .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
                    DFN(vkCmdPipelineBarrier)(command_buffer, VK_PIPELINE_STAGE_TRANSFER_BIT,
                        VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &to_src);
                }
            } else if (cpu_seed_image) {
                /* Image already holds the CPU pattern; nothing to record. */
            } else if (clear_image) {
                const VkClearColorValue cc = {{0.0f, 0.0f, 0.0f, 1.0f}};
                const VkImageSubresourceRange range = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
                DFN(vkCmdClearColorImage)(command_buffer, image,
                    VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &cc, 1, &range);
            } else if (!fill_only && !barrier_only) {
                DFN(vkCmdBeginRenderPass)(command_buffer, &rbi, VK_SUBPASS_CONTENTS_INLINE);
                DFN(vkCmdBindPipeline)(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
                {
                    VkDeviceSize offset = 0;
                    DFN(vkCmdBindVertexBuffers)(command_buffer, 0, 1, &vb, &offset);
                }
                if (!no_draw)
                    DFN(vkCmdDraw)(command_buffer, 3, 1, 0, 0);
                DFN(vkCmdEndRenderPass)(command_buffer);
            }
            if (query_probe)
                DFN(vkCmdEndQuery)(command_buffer, query_pool, 0);
            VkImageMemoryBarrier to_copy = {.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
                .srcAccessMask = clear_image ? VK_ACCESS_TRANSFER_WRITE_BIT
                                             : VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                .dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT,
                .oldLayout = clear_image ? VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL
                                         : VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                .newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .image = image,
                .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
            if (!fill_only && !barrier_only && !no_copy && !cpu_seed_image &&
                !gpu_fill_image && !draw_alias && !fill_then_draw)
                DFN(vkCmdPipelineBarrier)(command_buffer,
                    clear_image ? VK_PIPELINE_STAGE_TRANSFER_BIT
                                : VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                    VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &to_copy);
            VkBufferImageCopy copy = {.bufferOffset = GUARD_BYTES,
                .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                .imageExtent = {WIDTH, HEIGHT, 1}};
            if (draw_alias || fill_then_draw) {
                VkMemoryBarrier flush = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
                    .srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                    .dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT};
                DFN(vkCmdPipelineBarrier)(command_buffer,
                    VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                    VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 1, &flush, 0, NULL, 0, NULL);
                VkBufferCopy bcopy = {.srcOffset = 0, .dstOffset = GUARD_BYTES,
                                      .size = (VkDeviceSize)WIDTH * HEIGHT * 4u};
                DFN(vkCmdCopyBuffer)(command_buffer, alias, readback, 1, &bcopy);
            } else if (alias_buffer && !gpu_fill_image) {
                VkBufferCopy bcopy = {.srcOffset = 0, .dstOffset = GUARD_BYTES,
                                      .size = (VkDeviceSize)WIDTH * HEIGHT * 4u};
                DFN(vkCmdCopyBuffer)(command_buffer, alias, readback, 1, &bcopy);
            } else if (!fill_only && !barrier_only && !no_copy) {
                DFN(vkCmdCopyImageToBuffer)(command_buffer, image,
                    VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback, 1, &copy);
            }
            /* A transfer write outside the image-copy range distinguishes a
             * broken image path from a command buffer that never executed. */
            DFN(vkCmdFillBuffer)(command_buffer, readback, 0, 4, 0x12345678u);
            VkBufferMemoryBarrier host = {.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,
                .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
                .dstAccessMask = VK_ACCESS_HOST_READ_BIT,
                .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                .buffer = readback, .offset = 0, .size = readback_bytes};
            DFN(vkCmdPipelineBarrier)(command_buffer, VK_PIPELINE_STAGE_TRANSFER_BIT,
                VK_PIPELINE_STAGE_HOST_BIT, 0, 0, NULL, 1, &host, 0, NULL);
            CHECK(DFN(vkEndCommandBuffer)(command_buffer), "vkEndCommandBuffer");
            }
            {
            VkSubmitInfo submit = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
                                   .commandBufferCount = 1,
                                   .pCommandBuffers = &command_buffer};
            CHECK(DFN(vkQueueSubmit)(queue, 1, &submit, VK_NULL_HANDLE), "vkQueueSubmit");
            CHECK(DFN(vkQueueWaitIdle)(queue), "vkQueueWaitIdle");
            dump_bpmd_if_requested();
            if (query_probe) {
                uint64_t stats[5] = {0};
                CHECK(DFN(vkGetQueryPoolResults)(dev, query_pool, 0, 1, sizeof(stats), stats,
                      sizeof(uint64_t), VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT),
                      "vkGetQueryPoolResults(stats)");
                printf("pipeline_stats ia_vertices=%llu vs_invocations=%llu clip_invocations=%llu "
                       "clip_primitives=%llu fs_invocations=%llu\n",
                       (unsigned long long)stats[0], (unsigned long long)stats[1],
                       (unsigned long long)stats[2], (unsigned long long)stats[3],
                       (unsigned long long)stats[4]);
            }
            printf("gpu_completed=1 draw_vertices=%u instances=%u fill_only=%u barrier_only=%u no_draw=%u no_copy=%u\n",
                   (fill_only || barrier_only || no_draw) ? 0u : 3u,
                   (fill_only || barrier_only) ? 0u : 1u,
                   fill_only, barrier_only, no_draw, no_copy);
            }

        if (linear_image && !fill_only && !barrier_only) {
            VkImageSubresource sub = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                                      .mipLevel = 0, .arrayLayer = 0};
            VkSubresourceLayout layout;
            void *image_map = NULL;
            unsigned direct_nonzero = 0;
            DFN(vkGetImageSubresourceLayout)(dev, image, &sub, &layout);
            CHECK(DFN(vkMapMemory)(dev, image_mem, 0, VK_WHOLE_SIZE, 0, &image_map),
                  "vkMapMemory(image-direct)");
            {
                VkMappedMemoryRange invalidate = {.sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE,
                                                   .memory = image_mem,
                                                   .offset = 0, .size = VK_WHOLE_SIZE};
                CHECK(DFN(vkInvalidateMappedMemoryRanges)(dev, 1, &invalidate),
                      "vkInvalidateMappedMemoryRanges(image-direct)");
            }
            for (unsigned y = 0; y < HEIGHT; y++) {
                const uint8_t *row = (const uint8_t *)image_map + layout.offset + y * layout.rowPitch;
                for (unsigned x = 0; x < WIDTH * 4u; x++)
                    direct_nonzero += row[x] != 0;
            }
            {
                /* Count the triangle directly in image memory, instead of
                 * inferring it from a byte total. */
                unsigned red = 0, black = 0, other = 0, in_red = 0, in_tot = 0;
                for (unsigned y = 0; y < HEIGHT; y++) {
                    const uint8_t *row = (const uint8_t *)image_map + layout.offset +
                                         y * layout.rowPitch;
                    for (unsigned x = 0; x < WIDTH; x++) {
                        const uint8_t *q = row + 4u * x;
                        const float px = (float)x + 0.5f, py = (float)y + 0.5f;
                        const bool inside = edge(8, 8, 56, 8, px, py) > 0.0f &&
                                            edge(56, 8, 32, 56, px, py) > 0.0f &&
                                            edge(32, 56, 8, 8, px, py) > 0.0f;
                        const bool is_red = q[0] == 255u && q[1] == 0 && q[2] == 0;
                        if (is_red) red++;
                        else if (q[0] == 0 && q[1] == 0 && q[2] == 0) black++;
                        else other++;
                        if (inside) { in_tot++; if (is_red) in_red++; }
                    }
                }
                printf("image_pixels red=%u black=%u other=%u  inside_red=%u of %u\n",
                       red, black, other, in_red, in_tot);
                if (getenv("QUASAR_ROW_MAP")) {
                    for (unsigned y = 0; y < HEIGHT; y++) {
                        const uint8_t *row = (const uint8_t *)image_map + layout.offset +
                                             y * layout.rowPitch;
                        unsigned row_other = 0, row_red = 0;
                        uint8_t sample[4] = {0, 0, 0, 0};
                        for (unsigned x = 0; x < WIDTH; x++) {
                            const uint8_t *q = row + 4u * x;
                            const bool is_red = q[0] == 255u && q[1] == 0 && q[2] == 0;
                            const bool is_black = q[0] == 0 && q[1] == 0 && q[2] == 0;
                            if (is_red) row_red++;
                            else if (!is_black) {
                                row_other++;
                                sample[0] = q[0]; sample[1] = q[1]; sample[2] = q[2]; sample[3] = q[3];
                            }
                        }
                        if (row_other || row_red)
                            printf("row %2u: other=%u red=%u last_other=%02x%02x%02x%02x\n",
                                   y, row_other, row_red, sample[0], sample[1], sample[2], sample[3]);
                    }
                }
                {
                    const uint8_t *c = (const uint8_t *)image_map + layout.offset +
                                       20u * layout.rowPitch + 4u * 32u;
                    const uint8_t *o = (const uint8_t *)image_map + layout.offset;
                    printf("image_sample inside(32,20)=%02x%02x%02x%02x outside(0,0)=%02x%02x%02x%02x\n",
                           c[0], c[1], c[2], c[3], o[0], o[1], o[2], o[3]);
                }
                if (getenv("QUASAR_DUMP_IMAGE")) {
                    /* Byte-level table for P6.4 section 2: per-pixel dump of
                     * every non-clear-black pixel, a unique-value histogram,
                     * and the bounding box of touched pixels. Reads the live
                     * CPU mapping directly (not a captured BO snapshot, which
                     * P6.3 found could be stale relative to the final state). */
                    unsigned min_x = WIDTH, max_x = 0, min_y = HEIGHT, max_y = 0, touched = 0;
                    uint32_t uniq[64] = {0};
                    unsigned uniq_count[64] = {0};
                    unsigned n_uniq = 0;
                    for (unsigned y = 0; y < HEIGHT; y++) {
                        const uint8_t *row = (const uint8_t *)image_map + layout.offset +
                                             y * layout.rowPitch;
                        for (unsigned x = 0; x < WIDTH; x++) {
                            const uint8_t *q = row + 4u * x;
                            const bool is_black = q[0] == 0 && q[1] == 0 && q[2] == 0 && q[3] == 0;
                            if (is_black) continue;
                            touched++;
                            if (x < min_x) min_x = x;
                            if (x > max_x) max_x = x;
                            if (y < min_y) min_y = y;
                            if (y > max_y) max_y = y;
                            uint32_t v = ((uint32_t)q[0] << 24) | ((uint32_t)q[1] << 16) |
                                        ((uint32_t)q[2] << 8) | q[3];
                            unsigned k;
                            for (k = 0; k < n_uniq; k++)
                                if (uniq[k] == v) { uniq_count[k]++; break; }
                            if (k == n_uniq && n_uniq < 64) {
                                uniq[n_uniq] = v;
                                uniq_count[n_uniq] = 1;
                                n_uniq++;
                            }
                            if (touched <= 64 || getenv("QUASAR_DUMP_IMAGE_FULL"))
                                printf("px x=%2u y=%2u rgba=%02x%02x%02x%02x\n", x, y, q[0], q[1], q[2], q[3]);
                        }
                    }
                    printf("image_dump touched=%u bbox=[%u,%u]-[%u,%u] unique_values=%u%s\n",
                           touched, touched ? min_x : 0, touched ? min_y : 0,
                           touched ? max_x : 0, touched ? max_y : 0, n_uniq,
                           n_uniq >= 64 ? "(capped)" : "");
                    for (unsigned k = 0; k < n_uniq; k++)
                        printf("  value rgba=%08x count=%u\n", uniq[k], uniq_count[k]);
                }
            }
            {
                const uint8_t *first = (const uint8_t *)image_map + layout.offset;
                printf("image_direct row_pitch=%llu offset=%llu nonzero_bytes=%u first=%02x%02x%02x%02x\n",
                       (unsigned long long)layout.rowPitch, (unsigned long long)layout.offset,
                       direct_nonzero, first[0], first[1], first[2], first[3]);
            }
            for (unsigned y = 0; y < HEIGHT; y++) {
                const uint8_t *row = (const uint8_t *)image_map + layout.offset + y * layout.rowPitch;
                memcpy(image_snapshot[y], row, WIDTH * 4u);
            }
            image_snapshot_valid = true;
            save_rgba("image", run, &image_snapshot[0][0][0]);
            DFN(vkUnmapMemory)(dev, image_mem);
        }

        CHECK(DFN(vkMapMemory)(dev, readback_mem, 0, readback_bytes, 0, &mapped),
              "vkMapMemory(readback)");
        {
            VkMappedMemoryRange invalidate = {.sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE,
                                               .memory = readback_mem,
                                               .offset = 0, .size = VK_WHOLE_SIZE};
            CHECK(DFN(vkInvalidateMappedMemoryRanges)(dev, 1, &invalidate),
                  "vkInvalidateMappedMemoryRanges(readback)");
        }
        pixels = mapped;
        {
            unsigned wrong = 0, guards = 0, red = 0, black = 0;
            unsigned copy_mismatch = 0;
            const uint32_t status_word = *(const uint32_t *)pixels;
            for (unsigned i = 4; i < GUARD_BYTES; i++)
                if (pixels[i] != 0xcd)
                    guards++;
            for (unsigned i = 0; i < GUARD_BYTES; i++)
                if (pixels[GUARD_BYTES + pixel_bytes + i] != 0xcd) guards++;
            for (unsigned y = 0; y < HEIGHT; y++) {
                for (unsigned x = 0; x < WIDTH; x++) {
                    const float px = (float)x + 0.5f, py = (float)y + 0.5f;
                    const bool inside = edge(8, 8, 56, 8, px, py) > 0.0f &&
                                        edge(56, 8, 32, 56, px, py) > 0.0f &&
                                        edge(32, 56, 8, 8, px, py) > 0.0f;
                    const uint8_t want[4] = {inside ? 255u : 0u, 0u, 0u, 255u};
                    const uint8_t *got = pixels + GUARD_BYTES + 4u * (y * WIDTH + x);
                    if (got[0] == 255u && got[1] == 0 && got[2] == 0 && got[3] == 255u) red++;
                    if (got[0] == 0 && got[1] == 0 && got[2] == 0 && got[3] == 255u) black++;
                    if (memcmp(got, want, 4)) {
                        if (wrong < 8)
                            printf("wrong_pixel x=%u y=%u got=%02x%02x%02x%02x want=%02x%02x%02x%02x\n",
                                   x, y, got[0], got[1], got[2], got[3],
                                   want[0], want[1], want[2], want[3]);
                        wrong++;
                    }
                    if (image_snapshot_valid && memcmp(got, image_snapshot[y][x], 4)) {
                        if (copy_mismatch < 8)
                            printf("copy_mismatch x=%u y=%u readback=%02x%02x%02x%02x image=%02x%02x%02x%02x\n",
                                   x, y, got[0], got[1], got[2], got[3],
                                   image_snapshot[y][x][0], image_snapshot[y][x][1],
                                   image_snapshot[y][x][2], image_snapshot[y][x][3]);
                        copy_mismatch++;
                    }
                }
            }
            printf("framebuffer_readback red_pixels=%u black_pixels=%u wrong_pixels=%u guard_violations=%u\n",
                   red, black, wrong, guards);
            if (image_snapshot_valid)
                printf("copy_vs_image copy_mismatch=%u of %u\n", copy_mismatch, WIDTH * HEIGHT);
            printf("command_status_word=0x%08x expected=0x12345678\n", status_word);
            if (gpu_fill_image || draw_alias || fill_then_draw) {
                const uint8_t *p0 = pixels + GUARD_BYTES;
                unsigned nz = 0;
                for (unsigned i = 0; i < pixel_bytes; i++) nz += p0[i] != 0;
                printf("image_read_back nonzero_bytes=%u of %u first=%02x%02x%02x%02x\n",
                       nz, (unsigned)pixel_bytes, p0[0], p0[1], p0[2], p0[3]);
            }
            save_rgba("readback", run, pixels + GUARD_BYTES);
            DFN(vkUnmapMemory)(dev, readback_mem);
            if ((!diagnostic_only && (wrong || guards || copy_mismatch)) ||
                status_word != 0x12345678u) {
                printf("first_triangle=FAIL\n");
                printf("repeat_run_result=FAIL run=%u\n", run);
                any_failed = true;
            } else if (diagnostic_only) {
                printf("command_execution=PASS diagnostic_only=1\n");
                printf("repeat_run_result=PASS run=%u diagnostic_only=1\n", run);
            } else {
                printf("first_triangle=PASS wrong_pixels=0 guard_violations=0 gpu_completed=1\n");
                printf("repeat_run_result=PASS run=%u\n", run);
            }
        }
        }
    }
    free(vs_code); free(fs_code);
    return any_failed ? 1 : 0;
}
