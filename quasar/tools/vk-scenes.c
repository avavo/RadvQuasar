/* Level 1 graphics scenes for the Xclipse 940: stock vs Quasar, byte for byte.
 *
 *   vkscenes <icd.so|system> <spv_dir> <out_dir> <scene>
 *   vkscenes list
 *
 * "system" goes through Android's libvulkan.so (Samsung's driver); anything
 * else is dlopen'd as an ICD, like vk-triangle-offscreen.c.  Every scene
 * renders offscreen and writes each result to
 *   <out_dir>/<scene>__<tag>__<w>x<h>__<fmt>__<bytes-per-texel>.bin
 * so the host-side compare script can diff the two drivers file by file.
 * Shader math is kept exact (binary fractions only) so that compiler
 * differences cannot move a single LSB: any difference is the hardware
 * being programmed differently.
 *
 * Lines starting with "CAP " describe a capability the scene depended on;
 * the compare script diffs them too.  Exit code 3 means the scene was
 * skipped for a missing capability.
 */
#define VK_NO_PROTOTYPES
#include <dlfcn.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <vulkan/vulkan.h>

#define ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))

static PFN_vkGetInstanceProcAddr gipa;

#define INST_FUNCS(X)                                                          \
    X(vkEnumeratePhysicalDevices) X(vkGetPhysicalDeviceProperties)             \
    X(vkGetPhysicalDeviceFeatures) X(vkGetPhysicalDeviceMemoryProperties)      \
    X(vkGetPhysicalDeviceQueueFamilyProperties)                                \
    X(vkGetPhysicalDeviceFormatProperties) X(vkCreateDevice)                   \
    X(vkGetDeviceProcAddr)

#define DEV_FUNCS(X)                                                           \
    X(vkGetDeviceQueue) X(vkQueueSubmit) X(vkQueueWaitIdle)                    \
    X(vkCreateBuffer) X(vkGetBufferMemoryRequirements) X(vkAllocateMemory)     \
    X(vkBindBufferMemory) X(vkMapMemory) X(vkCreateImage)                      \
    X(vkGetImageMemoryRequirements) X(vkBindImageMemory) X(vkCreateImageView)  \
    X(vkCreateSampler) X(vkCreateRenderPass) X(vkCreateFramebuffer)            \
    X(vkCreateShaderModule) X(vkCreateDescriptorSetLayout)                     \
    X(vkCreatePipelineLayout) X(vkCreateGraphicsPipelines)                     \
    X(vkCreateDescriptorPool) X(vkAllocateDescriptorSets)                      \
    X(vkUpdateDescriptorSets) X(vkCreateCommandPool)                           \
    X(vkAllocateCommandBuffers) X(vkBeginCommandBuffer) X(vkEndCommandBuffer)  \
    X(vkCmdPipelineBarrier) X(vkCmdBeginRenderPass) X(vkCmdEndRenderPass)      \
    X(vkCmdBindPipeline) X(vkCmdBindVertexBuffers) X(vkCmdBindIndexBuffer)     \
    X(vkCmdBindDescriptorSets) X(vkCmdPushConstants) X(vkCmdSetViewport)       \
    X(vkCmdSetScissor) X(vkCmdSetBlendConstants) X(vkCmdSetStencilReference)   \
    X(vkCmdDraw) X(vkCmdDrawIndexed) X(vkCmdDrawIndirect)                      \
    X(vkCmdDrawIndexedIndirect) X(vkCmdCopyBuffer) X(vkCmdCopyImage)           \
    X(vkCmdCopyBufferToImage) X(vkCmdCopyImageToBuffer) X(vkCmdBlitImage)      \
    X(vkCmdResolveImage) X(vkCmdClearColorImage)                               \
    X(vkCmdClearDepthStencilImage) X(vkCmdClearAttachments)                    \
    X(vkCmdFillBuffer) X(vkCmdUpdateBuffer)

#define DECL(n) static PFN_##n n;
INST_FUNCS(DECL)
DEV_FUNCS(DECL)
static PFN_vkCreateInstance p_vkCreateInstance;

#define VKC(expr)                                                              \
    do {                                                                       \
        VkResult r_ = (expr);                                                  \
        if (r_ != VK_SUCCESS) {                                                \
            printf("FAIL %s = %d (line %d)\n", #expr, (int)r_, __LINE__);      \
            exit(1);                                                           \
        }                                                                      \
    } while (0)

static VkInstance inst;
static VkPhysicalDevice phys;
static VkDevice dev;
static VkQueue queue;
static uint32_t qfam;
static bool probe_async_upload;
static VkImageCreateFlags probe_image_create_flags;
static VkMemoryPropertyFlags probe_image_memory_required;
static uint32_t probe_upload_family;
static VkQueue probe_upload_queue;
static VkCommandPool cpool;
static VkDescriptorPool dpool;
static VkDescriptorSetLayout dsl;
static VkPipelineLayout playout;
static VkPhysicalDeviceMemoryProperties memprops;
static VkPhysicalDeviceProperties props;
static VkPhysicalDeviceFeatures feats; /* enabled = supported & wanted */
static const char *const *probe_device_extensions;
static uint32_t probe_device_extension_count;
static const char *const *probe_instance_extensions;
static uint32_t probe_instance_extension_count;
static void *probe_loader_override;
static void *probe_device_features;
static void (*probe_check_device_capabilities)(void);
static uint32_t probe_api_version = VK_API_VERSION_1_1;
static bool probe_clip_cull;
static bool probe_fragment_stores;
static bool probe_filter_minmax;
static const char *spv_dir, *out_dir, *scene_name;
static const VkSpecializationInfo *probe_fs_spec; /* fragment specialization for pipe_new() */
static int skipped_parts;

static const float BLEND_CONST[4] = {0.25f, 0.5f, 0.75f, 0.375f};

/* ------------------------------------------------------------------ */
/* Deterministic data. */

static uint32_t rng = 0x12345678u;
static uint32_t rnd(void)
{
    rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
    return rng;
}

static uint32_t palette(uint32_t i)
{
    static const uint32_t p[16] = {
        0xff0000ffu, 0xff00ff00u, 0xffff0000u, 0xff00ffffu, 0xffff00ffu,
        0xffffff00u, 0xffffffffu, 0xff808080u, 0xff4080c0u, 0xffc08040u,
        0xff20e0a0u, 0xffa020e0u, 0xff60a0ffu, 0xffff6020u, 0xff2060ffu,
        0xff40ff80u};
    return p[i & 15u];
}

/* ------------------------------------------------------------------ */
/* Formats. */

typedef struct { VkFormat f; const char *name; uint32_t bpb, bw, bh; } FmtInfo;
static const FmtInfo FMTS[] = {
    {VK_FORMAT_R8G8B8A8_UNORM, "RGBA8", 4, 1, 1},
    {VK_FORMAT_R8G8B8A8_SNORM, "RGBA8S", 4, 1, 1},
    {VK_FORMAT_R8G8B8A8_SRGB, "SRGBA8", 4, 1, 1},
    {VK_FORMAT_R8G8B8A8_UINT, "RGBA8UI", 4, 1, 1},
    {VK_FORMAT_R8G8B8A8_SINT, "RGBA8I", 4, 1, 1},
    {VK_FORMAT_B8G8R8A8_UNORM, "BGRA8", 4, 1, 1},
    {VK_FORMAT_B8G8R8A8_SRGB, "SBGRA8", 4, 1, 1},
    {VK_FORMAT_R5G6B5_UNORM_PACK16, "R5G6B5", 2, 1, 1},
    {VK_FORMAT_B5G6R5_UNORM_PACK16, "B5G6R5", 2, 1, 1},
    {VK_FORMAT_A1R5G5B5_UNORM_PACK16, "A1R5G5B5", 2, 1, 1},
    {VK_FORMAT_R4G4B4A4_UNORM_PACK16, "RGBA4", 2, 1, 1},
    {VK_FORMAT_B4G4R4A4_UNORM_PACK16, "BGRA4", 2, 1, 1},
    {VK_FORMAT_A2B10G10R10_UNORM_PACK32, "RGB10A2", 4, 1, 1},
    {VK_FORMAT_A2R10G10B10_UNORM_PACK32, "BGR10A2", 4, 1, 1},
    {VK_FORMAT_R16G16B16A16_SFLOAT, "RGBA16F", 8, 1, 1},
    {VK_FORMAT_R16G16B16A16_UNORM, "RGBA16", 8, 1, 1},
    {VK_FORMAT_R16G16B16A16_UINT, "RGBA16UI", 8, 1, 1},
    {VK_FORMAT_R16G16_SNORM, "RG16S", 4, 1, 1},
    {VK_FORMAT_R16G16_SFLOAT, "RG16F", 4, 1, 1},
    {VK_FORMAT_R16_UNORM, "R16", 2, 1, 1},
    {VK_FORMAT_R32_SFLOAT, "R32F", 4, 1, 1},
    {VK_FORMAT_R32_UINT, "R32UI", 4, 1, 1},
    {VK_FORMAT_R32G32_UINT, "RG32UI", 8, 1, 1},
    {VK_FORMAT_R32G32B32A32_SFLOAT, "RGBA32F", 16, 1, 1},
    {VK_FORMAT_R32G32B32A32_UINT, "RGBA32UI", 16, 1, 1},
    {VK_FORMAT_R8_UNORM, "R8", 1, 1, 1},
    {VK_FORMAT_R8_UINT, "R8UI", 1, 1, 1},
    {VK_FORMAT_R8G8_UNORM, "RG8", 2, 1, 1},
    {VK_FORMAT_B10G11R11_UFLOAT_PACK32, "R11G11B10F", 4, 1, 1},
    {VK_FORMAT_E5B9G9R9_UFLOAT_PACK32, "RGB9E5", 4, 1, 1},
    {VK_FORMAT_BC1_RGB_UNORM_BLOCK, "BC1RGB", 8, 4, 4},
    {VK_FORMAT_BC1_RGBA_UNORM_BLOCK, "BC1", 8, 4, 4},
    {VK_FORMAT_BC2_UNORM_BLOCK, "BC2", 16, 4, 4},
    {VK_FORMAT_BC3_UNORM_BLOCK, "BC3", 16, 4, 4},
    {VK_FORMAT_BC4_UNORM_BLOCK, "BC4", 8, 4, 4},
    {VK_FORMAT_BC4_SNORM_BLOCK, "BC4S", 8, 4, 4},
    {VK_FORMAT_BC5_UNORM_BLOCK, "BC5", 16, 4, 4},
    {VK_FORMAT_BC6H_UFLOAT_BLOCK, "BC6H", 16, 4, 4},
    {VK_FORMAT_BC7_UNORM_BLOCK, "BC7", 16, 4, 4},
    {VK_FORMAT_BC7_SRGB_BLOCK, "BC7S", 16, 4, 4},
    {VK_FORMAT_D16_UNORM, "D16", 2, 1, 1},
    {VK_FORMAT_D32_SFLOAT, "D32F", 4, 1, 1},
    {VK_FORMAT_X8_D24_UNORM_PACK32, "X8D24", 4, 1, 1},
    {VK_FORMAT_D24_UNORM_S8_UINT, "D24S8", 4, 1, 1},
    {VK_FORMAT_D32_SFLOAT_S8_UINT, "D32FS8", 4, 1, 1},
    {VK_FORMAT_S8_UINT, "S8", 1, 1, 1},
};

static const FmtInfo *fmt_info(VkFormat f)
{
    for (unsigned i = 0; i < ARRAY_LEN(FMTS); i++)
        if (FMTS[i].f == f) return &FMTS[i];
    printf("FAIL unknown format %d\n", (int)f);
    exit(1);
}

static VkImageAspectFlags fmt_aspects(VkFormat f)
{
    switch (f) {
    case VK_FORMAT_D16_UNORM: case VK_FORMAT_D32_SFLOAT: case VK_FORMAT_X8_D24_UNORM_PACK32:
        return VK_IMAGE_ASPECT_DEPTH_BIT;
    case VK_FORMAT_D24_UNORM_S8_UINT: case VK_FORMAT_D32_SFLOAT_S8_UINT:
    case VK_FORMAT_D16_UNORM_S8_UINT:
        return VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT;
    case VK_FORMAT_S8_UINT:
        return VK_IMAGE_ASPECT_STENCIL_BIT;
    default:
        return VK_IMAGE_ASPECT_COLOR_BIT;
    }
}

/* Name and texel size of one aspect as it lands in a buffer copy. */
static void aspect_layout(VkFormat f, VkImageAspectFlags a, const char **name, uint32_t *bpb)
{
    const FmtInfo *fi = fmt_info(f);
    *name = fi->name;
    *bpb = fi->bpb;
    if (a == VK_IMAGE_ASPECT_STENCIL_BIT) { *name = "S8"; *bpb = 1; }
    else if (a == VK_IMAGE_ASPECT_DEPTH_BIT) {
        if (f == VK_FORMAT_D24_UNORM_S8_UINT || f == VK_FORMAT_X8_D24_UNORM_PACK32) *name = "D24";
        else if (f == VK_FORMAT_D32_SFLOAT_S8_UINT) *name = "D32F";
    }
}

static VkFormatFeatureFlags fmt_features(VkFormat f, bool buffer)
{
    VkFormatProperties fp;
    vkGetPhysicalDeviceFormatProperties(phys, f, &fp);
    return buffer ? fp.bufferFeatures : fp.optimalTilingFeatures;
}

static bool fmt_has(VkFormat f, VkFormatFeatureFlags want, const char *what)
{
    const bool ok = (fmt_features(f, false) & want) == want;
    printf("CAP fmt=%s %s=%d\n", fmt_info(f)->name, what, ok);
    return ok;
}

/* ------------------------------------------------------------------ */
/* Memory, buffers, images. */

static VkDeviceMemory mem_alloc(VkMemoryRequirements req, VkMemoryPropertyFlags need,
                                VkMemoryPropertyFlags pref)
{
    int pick = -1;
    for (uint32_t i = 0; i < memprops.memoryTypeCount; i++) {
        VkMemoryPropertyFlags fl = memprops.memoryTypes[i].propertyFlags;
        if (!(req.memoryTypeBits & (1u << i)) || (fl & need) != need) continue;
        if ((fl & pref) == pref) { pick = (int)i; break; }
        if (pick < 0) pick = (int)i;
    }
    if (pick < 0) { printf("FAIL no memory type bits=0x%x\n", req.memoryTypeBits); exit(1); }
    VkMemoryAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
                               .allocationSize = req.size, .memoryTypeIndex = (uint32_t)pick};
    VkDeviceMemory m;
    VKC(vkAllocateMemory(dev, &ai, NULL, &m));
    return m;
}

typedef struct { VkBuffer buf; VkDeviceMemory mem; uint8_t *map; VkDeviceSize size; } Buf;

static Buf buf_new(VkDeviceSize size, VkBufferUsageFlags usage)
{
    Buf b = {.size = size};
    VkBufferCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = size,
                             .usage = usage | VK_BUFFER_USAGE_TRANSFER_SRC_BIT |
                                      VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                             .sharingMode = VK_SHARING_MODE_EXCLUSIVE};
    VkMemoryRequirements req;
    VKC(vkCreateBuffer(dev, &ci, NULL, &b.buf));
    vkGetBufferMemoryRequirements(dev, b.buf, &req);
    b.mem = mem_alloc(req, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, 0);
    VKC(vkBindBufferMemory(dev, b.buf, b.mem, 0));
    VKC(vkMapMemory(dev, b.mem, 0, VK_WHOLE_SIZE, 0, (void **)&b.map));
    memset(b.map, 0, (size_t)size);
    return b;
}

static Buf buf_data(VkBufferUsageFlags usage, const void *data, size_t size)
{
    Buf b = buf_new(size, usage);
    memcpy(b.map, data, size);
    return b;
}

typedef struct {
    VkImage img; VkDeviceMemory mem;
    VkImageView view;  /* all aspects: attachments */
    VkImageView sview; /* one aspect: sampling */
    VkFormat fmt; uint32_t w, h, d, mips, layers;
    VkSampleCountFlagBits samples; VkImageAspectFlags aspect;
} Img;

enum { IMG_2D = 0, IMG_CUBE = 1, IMG_3D = 2 };

static Img img_new_ex(VkFormat f, uint32_t w, uint32_t h, uint32_t d, uint32_t mips,
                      uint32_t layers, VkSampleCountFlagBits s, VkImageUsageFlags usage, int kind)
{
    Img im = {.fmt = f, .w = w, .h = h, .d = d, .mips = mips, .layers = layers, .samples = s,
              .aspect = fmt_aspects(f)};
    VkImageCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .flags = probe_image_create_flags | (kind == IMG_CUBE ? VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT : 0),
        .imageType = kind == IMG_3D ? VK_IMAGE_TYPE_3D : VK_IMAGE_TYPE_2D, .format = f,
        .extent = {w, h, d}, .mipLevels = mips, .arrayLayers = layers, .samples = s,
        .tiling = VK_IMAGE_TILING_OPTIMAL, .usage = usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE, .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED};
    VkMemoryRequirements req;
    VKC(vkCreateImage(dev, &ci, NULL, &im.img));
    vkGetImageMemoryRequirements(dev, im.img, &req);
    im.mem = mem_alloc(req, probe_image_memory_required, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    VKC(vkBindImageMemory(dev, im.img, im.mem, 0));
    VkImageViewCreateInfo vi = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = im.img,
        .viewType = kind == IMG_3D ? VK_IMAGE_VIEW_TYPE_3D
                  : kind == IMG_CUBE ? VK_IMAGE_VIEW_TYPE_CUBE
                  : layers > 1 ? VK_IMAGE_VIEW_TYPE_2D_ARRAY : VK_IMAGE_VIEW_TYPE_2D,
        .format = f, .subresourceRange = {im.aspect, 0, mips, 0, layers}};
    if (usage & (VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT |
                 VK_IMAGE_USAGE_SAMPLED_BIT)) {
        VKC(vkCreateImageView(dev, &vi, NULL, &im.view));
        im.sview = im.view;
        if (im.aspect == (VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT) &&
            (usage & VK_IMAGE_USAGE_SAMPLED_BIT)) {
            vi.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
            VKC(vkCreateImageView(dev, &vi, NULL, &im.sview));
        }
    }
    return im;
}

static Img img_new(VkFormat f, uint32_t w, uint32_t h, uint32_t mips, uint32_t layers,
                   VkSampleCountFlagBits s, VkImageUsageFlags usage)
{
    return img_new_ex(f, w, h, 1, mips, layers, s, usage, IMG_2D);
}

enum {
    U_RT = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
    U_TEX = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
    U_DS = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
    U_XFER = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
};

/* ------------------------------------------------------------------ */
/* Command buffers and barriers. */

static VkCommandBuffer cb_begin(void)
{
    VkCommandBufferAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = cpool, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1};
    VkCommandBufferBeginInfo bi = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
                                   .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    VkCommandBuffer cb;
    VKC(vkAllocateCommandBuffers(dev, &ai, &cb));
    VKC(vkBeginCommandBuffer(cb, &bi));
    vkCmdSetBlendConstants(cb, BLEND_CONST);
    return cb;
}

static void cb_submit(VkCommandBuffer cb)
{
    VkSubmitInfo si = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1,
                       .pCommandBuffers = &cb};
    VKC(vkEndCommandBuffer(cb));
    VKC(vkQueueSubmit(queue, 1, &si, VK_NULL_HANDLE));
    VKC(vkQueueWaitIdle(queue));
}

static void barrier_sub(VkCommandBuffer cb, const Img *im, VkImageAspectFlags aspect,
                        uint32_t mip, uint32_t nmip, uint32_t layer, uint32_t nlayer,
                        VkImageLayout from, VkImageLayout to)
{
    VkImageMemoryBarrier b = {.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT,
        .dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT,
        .oldLayout = from, .newLayout = to,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = im->img, .subresourceRange = {aspect, mip, nmip, layer, nlayer}};
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
                         0, 0, NULL, 0, NULL, 1, &b);
}

static void barrier(VkCommandBuffer cb, const Img *im, VkImageLayout from, VkImageLayout to)
{
    barrier_sub(cb, im, im->aspect, 0, im->mips, 0, im->layers, from, to);
}

static void mem_barrier(VkCommandBuffer cb)
{
    VkMemoryBarrier b = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT,
        .dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT};
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
                         0, 1, &b, 0, NULL, 0, NULL);
}

static uint32_t mipdim(uint32_t v, uint32_t mip) { v >>= mip; return v ? v : 1; }

static size_t level_bytes(VkFormat f, VkImageAspectFlags a, uint32_t w, uint32_t h, uint32_t d)
{
    const FmtInfo *fi = fmt_info(f);
    const char *n; uint32_t bpb;
    aspect_layout(f, a, &n, &bpb);
    return (size_t)((w + fi->bw - 1) / fi->bw) * ((h + fi->bh - 1) / fi->bh) * d * bpb;
}

/* Upload one mip/layer (whole 3D level for 3D images), leaving it in `to`. */
static void img_upload(const Img *im, VkImageAspectFlags aspect, uint32_t mip, uint32_t layer,
                       const void *data, VkImageLayout to)
{
    const uint32_t w = mipdim(im->w, mip), h = mipdim(im->h, mip), d = mipdim(im->d, mip);
    const size_t bytes = level_bytes(im->fmt, aspect, w, h, d);
    Buf st = buf_data(0, data, bytes);
    VkCommandBuffer cb = cb_begin();
    VkBufferImageCopy c = {.imageSubresource = {aspect, mip, layer, 1}, .imageExtent = {w, h, d}};
    barrier_sub(cb, im, aspect, mip, 1, layer, 1, VK_IMAGE_LAYOUT_UNDEFINED,
                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    vkCmdCopyBufferToImage(cb, st.buf, im->img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &c);
    barrier_sub(cb, im, aspect, mip, 1, layer, 1, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, to);
    cb_submit(cb);
}

/* ------------------------------------------------------------------ */
/* Result files. */

static uint64_t fnv(const uint8_t *p, size_t n)
{
    uint64_t h = 0xcbf29ce484222325ull;
    for (size_t i = 0; i < n; i++) { h ^= p[i]; h *= 0x100000001b3ull; }
    return h;
}

static void write_result(const char *tag, uint32_t w, uint32_t h, const char *fmt, uint32_t bpb,
                         const void *data, size_t bytes)
{
    if (getenv("QUASAR_SCENE_HASH_ONLY")) {
        printf("RESULT tag=%s size=%ux%u fmt=%s bytes=%zu fnv=%016llx\n", tag, w, h, fmt, bytes,
               (unsigned long long)fnv(data, bytes));
        return;
    }
    char path[512];
    snprintf(path, sizeof(path), "%s/%s__%s__%ux%u__%s__%u.bin", out_dir, scene_name, tag, w, h,
             fmt, bpb);
    FILE *f = fopen(path, "wb");
    if (!f || fwrite(data, 1, bytes, f) != bytes) { printf("FAIL write %s\n", path); exit(1); }
    fclose(f);
    printf("RESULT tag=%s size=%ux%u fmt=%s bytes=%zu fnv=%016llx\n", tag, w, h, fmt, bytes,
           (unsigned long long)fnv(data, bytes));
}

/* Copy one aspect of one mip/layer to a buffer and write it out.  The
 * image is left in `cur`. */
static void dump_img(const char *tag, const Img *im, VkImageAspectFlags aspect, uint32_t mip,
                     uint32_t layer, VkImageLayout cur)
{
    const uint32_t w = mipdim(im->w, mip), h = mipdim(im->h, mip);
    const char *name; uint32_t bpb;
    aspect_layout(im->fmt, aspect, &name, &bpb);
    const size_t bytes = level_bytes(im->fmt, aspect, w, h, 1);
    Buf rb = buf_new(bytes, 0);
    memset(rb.map, 0xcd, bytes);
    VkCommandBuffer cb = cb_begin();
    VkBufferImageCopy c = {.imageSubresource = {aspect, mip, layer, 1}, .imageExtent = {w, h, 1}};
    if (cur != VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL)
        barrier_sub(cb, im, im->aspect, mip, 1, layer, 1, cur, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    vkCmdCopyImageToBuffer(cb, im->img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rb.buf, 1, &c);
    if (cur != VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL)
        barrier_sub(cb, im, im->aspect, mip, 1, layer, 1, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, cur);
    mem_barrier(cb);
    cb_submit(cb);
    write_result(tag, w, h, name, bpb, rb.map, bytes);
}

static void dump_all_aspects(const char *tag, const Img *im, VkImageLayout cur)
{
    char t[128];
    if (im->aspect & VK_IMAGE_ASPECT_COLOR_BIT) dump_img(tag, im, VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, cur);
    if (im->aspect & VK_IMAGE_ASPECT_DEPTH_BIT) {
        snprintf(t, sizeof(t), "%s_depth", tag);
        dump_img(t, im, VK_IMAGE_ASPECT_DEPTH_BIT, 0, 0, cur);
    }
    if (im->aspect & VK_IMAGE_ASPECT_STENCIL_BIT) {
        snprintf(t, sizeof(t), "%s_stencil", tag);
        dump_img(t, im, VK_IMAGE_ASPECT_STENCIL_BIT, 0, 0, cur);
    }
}

/* ------------------------------------------------------------------ */
/* Render passes, pipelines, descriptors. */

typedef struct {
    uint32_t ncolor; VkFormat color[8]; VkFormat depth;
    VkSampleCountFlagBits samples; bool resolve; bool load;
    VkImageLayout color_final, depth_final;
} RpDesc;

static VkRenderPass rp_new(const RpDesc *d)
{
    VkAttachmentDescription at[17];
    VkAttachmentReference cref[8], rref[8], dref;
    const VkSampleCountFlagBits s = d->samples ? d->samples : VK_SAMPLE_COUNT_1_BIT;
    uint32_t n = 0;
    for (uint32_t i = 0; i < d->ncolor; i++) {
        at[n] = (VkAttachmentDescription){.format = d->color[i], .samples = s,
            .loadOp = d->load ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR,
            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
            .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
            .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
            .initialLayout = d->load ? VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED,
            .finalLayout = d->color_final ? d->color_final : VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL};
        cref[i] = (VkAttachmentReference){n++, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    }
    if (d->depth) {
        const bool st = fmt_aspects(d->depth) & VK_IMAGE_ASPECT_STENCIL_BIT;
        at[n] = (VkAttachmentDescription){.format = d->depth, .samples = s,
            .loadOp = d->load ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR,
            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
            .stencilLoadOp = !st ? VK_ATTACHMENT_LOAD_OP_DONT_CARE
                           : d->load ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR,
            .stencilStoreOp = st ? VK_ATTACHMENT_STORE_OP_STORE : VK_ATTACHMENT_STORE_OP_DONT_CARE,
            .initialLayout = d->load ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED,
            .finalLayout = d->depth_final ? d->depth_final : VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL};
        dref = (VkAttachmentReference){n++, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    }
    if (d->resolve)
        for (uint32_t i = 0; i < d->ncolor; i++) {
            at[n] = (VkAttachmentDescription){.format = d->color[i], .samples = VK_SAMPLE_COUNT_1_BIT,
                .loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE, .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
                .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
                .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
                .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
                .finalLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL};
            rref[i] = (VkAttachmentReference){n++, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
        }
    VkSubpassDescription sp = {.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
        .colorAttachmentCount = d->ncolor, .pColorAttachments = cref,
        .pResolveAttachments = d->resolve ? rref : NULL,
        .pDepthStencilAttachment = d->depth ? &dref : NULL};
    VkSubpassDependency dep[2] = {
        {VK_SUBPASS_EXTERNAL, 0, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_GRAPHICS_BIT,
         VK_ACCESS_MEMORY_WRITE_BIT, VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT, 0},
        {0, VK_SUBPASS_EXTERNAL, VK_PIPELINE_STAGE_ALL_GRAPHICS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
         VK_ACCESS_MEMORY_WRITE_BIT, VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT, 0}};
    VkRenderPassCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
        .attachmentCount = n, .pAttachments = at, .subpassCount = 1, .pSubpasses = &sp,
        .dependencyCount = 2, .pDependencies = dep};
    VkRenderPass rp;
    VKC(vkCreateRenderPass(dev, &ci, NULL, &rp));
    return rp;
}

static VkFramebuffer fb_new(VkRenderPass rp, uint32_t n, const VkImageView *v, uint32_t w, uint32_t h)
{
    VkFramebufferCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
        .renderPass = rp, .attachmentCount = n, .pAttachments = v, .width = w, .height = h, .layers = 1};
    VkFramebuffer fb;
    VKC(vkCreateFramebuffer(dev, &ci, NULL, &fb));
    return fb;
}

static void rp_begin(VkCommandBuffer cb, VkRenderPass rp, VkFramebuffer fb, uint32_t w, uint32_t h,
                     uint32_t ncv, const VkClearValue *cv)
{
    VkRenderPassBeginInfo bi = {.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
        .renderPass = rp, .framebuffer = fb, .renderArea = {{0, 0}, {w, h}},
        .clearValueCount = ncv, .pClearValues = cv};
    vkCmdBeginRenderPass(cb, &bi, VK_SUBPASS_CONTENTS_INLINE);
}

static VkShaderModule shader(const char *name)
{
    static struct { char name[64]; VkShaderModule m; } cache[64];
    static unsigned ncache;
    for (unsigned i = 0; i < ncache; i++)
        if (!strcmp(cache[i].name, name)) return cache[i].m;
    char path[512];
    snprintf(path, sizeof(path), "%s/%s.spv", spv_dir, name);
    FILE *f = fopen(path, "rb");
    if (!f) { printf("FAIL open %s\n", path); exit(1); }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint32_t *code = malloc((size_t)n);
    if (fread(code, 1, (size_t)n, f) != (size_t)n) { printf("FAIL read %s\n", path); exit(1); }
    fclose(f);
    VkShaderModuleCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
                                   .codeSize = (size_t)n, .pCode = code};
    VkShaderModule m;
    VKC(vkCreateShaderModule(dev, &ci, NULL, &m));
    snprintf(cache[ncache].name, sizeof(cache[ncache].name), "%s", name);
    cache[ncache++].m = m;
    return m;
}

typedef struct {
    const char *vs, *fs;
    VkRenderPass rp;
    VkPrimitiveTopology topo; bool restart;
    uint32_t nbind; VkVertexInputBindingDescription bind[4];
    uint32_t nattr; VkVertexInputAttributeDescription attr[8];
    bool vertex_dynamic, vertex_library;
    VkCullModeFlags cull; VkFrontFace front;
    bool depth_clamp, depth_bias; float bias_const, bias_clamp, bias_slope;
    VkSampleCountFlagBits samples; bool sample_shading; uint32_t sample_mask; bool a2c;
    bool depth_test, depth_write; VkCompareOp depth_op;
    bool stencil; VkStencilOpState st;
    uint32_t ncolor; VkPipelineColorBlendAttachmentState blend[8];
    bool logic; VkLogicOp logic_op;
} PipeDesc;

static PipeDesc pipe_defaults(VkRenderPass rp, const char *vs, const char *fs, uint32_t ncolor)
{
    PipeDesc d = {.vs = vs, .fs = fs, .rp = rp, .topo = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
                  .front = VK_FRONT_FACE_COUNTER_CLOCKWISE, .samples = VK_SAMPLE_COUNT_1_BIT,
                  .sample_mask = ~0u, .depth_op = VK_COMPARE_OP_LESS, .ncolor = ncolor};
    for (uint32_t i = 0; i < 8; i++) d.blend[i].colorWriteMask = 0xf;
    return d;
}

/* Position (vec2 f32) + RGBA8 colour, 12 bytes: the default vertex layout. */
static void pipe_v2c(PipeDesc *d)
{
    d->nbind = 1;
    d->bind[0] = (VkVertexInputBindingDescription){0, 12, VK_VERTEX_INPUT_RATE_VERTEX};
    d->nattr = 2;
    d->attr[0] = (VkVertexInputAttributeDescription){0, 0, VK_FORMAT_R32G32_SFLOAT, 0};
    d->attr[1] = (VkVertexInputAttributeDescription){1, 0, VK_FORMAT_R8G8B8A8_UNORM, 8};
}

/* Position (vec3 f32) + RGBA8 colour, 16 bytes. */
static void pipe_v3c(PipeDesc *d)
{
    d->nbind = 1;
    d->bind[0] = (VkVertexInputBindingDescription){0, 16, VK_VERTEX_INPUT_RATE_VERTEX};
    d->nattr = 2;
    d->attr[0] = (VkVertexInputAttributeDescription){0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0};
    d->attr[1] = (VkVertexInputAttributeDescription){1, 0, VK_FORMAT_R8G8B8A8_UNORM, 12};
}

static void blend_set(VkPipelineColorBlendAttachmentState *b, VkBlendFactor sc, VkBlendFactor dc,
                      VkBlendOp oc, VkBlendFactor sa, VkBlendFactor da, VkBlendOp oa)
{
    b->blendEnable = VK_TRUE;
    b->srcColorBlendFactor = sc; b->dstColorBlendFactor = dc; b->colorBlendOp = oc;
    b->srcAlphaBlendFactor = sa; b->dstAlphaBlendFactor = da; b->alphaBlendOp = oa;
}

static VkPipeline pipe_new(const PipeDesc *d)
{
    VkPipelineShaderStageCreateInfo st[2] = {
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
         .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = shader(d->vs), .pName = "main"},
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
         .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = shader(d->fs), .pName = "main",
         .pSpecializationInfo = probe_fs_spec}};
    VkPipelineVertexInputStateCreateInfo vi = {.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
        .vertexBindingDescriptionCount = d->nbind, .pVertexBindingDescriptions = d->bind,
        .vertexAttributeDescriptionCount = d->nattr, .pVertexAttributeDescriptions = d->attr};
    VkPipelineInputAssemblyStateCreateInfo ia = {.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
        .topology = d->topo, .primitiveRestartEnable = d->restart};
    VkPipelineViewportStateCreateInfo vp = {.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
        .viewportCount = 1, .scissorCount = 1};
    VkPipelineRasterizationStateCreateInfo rs = {.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
        .depthClampEnable = d->depth_clamp, .polygonMode = VK_POLYGON_MODE_FILL,
        .cullMode = d->cull, .frontFace = d->front, .depthBiasEnable = d->depth_bias,
        .depthBiasConstantFactor = d->bias_const, .depthBiasClamp = d->bias_clamp,
        .depthBiasSlopeFactor = d->bias_slope, .lineWidth = 1.0f};
    const VkSampleMask mask = d->sample_mask;
    VkPipelineMultisampleStateCreateInfo ms = {.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
        .rasterizationSamples = d->samples, .sampleShadingEnable = d->sample_shading,
        .minSampleShading = 1.0f, .pSampleMask = d->sample_mask == ~0u ? NULL : &mask,
        .alphaToCoverageEnable = d->a2c};
    VkPipelineDepthStencilStateCreateInfo ds = {.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
        .depthTestEnable = d->depth_test, .depthWriteEnable = d->depth_write,
        .depthCompareOp = d->depth_op, .stencilTestEnable = d->stencil,
        .front = d->st, .back = d->st, .minDepthBounds = 0.0f, .maxDepthBounds = 1.0f};
    VkPipelineColorBlendStateCreateInfo cb = {.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
        .logicOpEnable = d->logic, .logicOp = d->logic_op,
        .attachmentCount = d->ncolor, .pAttachments = d->blend};
    static const VkDynamicState dyn[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR,
        VK_DYNAMIC_STATE_BLEND_CONSTANTS, VK_DYNAMIC_STATE_STENCIL_REFERENCE,
        VK_DYNAMIC_STATE_VERTEX_INPUT_EXT};
    VkPipelineDynamicStateCreateInfo dy = {.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
        .dynamicStateCount = ARRAY_LEN(dyn) - !d->vertex_dynamic, .pDynamicStates = dyn};
    VkGraphicsPipelineCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .stageCount = 2, .pStages = st, .pVertexInputState = &vi, .pInputAssemblyState = &ia,
        .pViewportState = &vp, .pRasterizationState = &rs, .pMultisampleState = &ms,
        .pDepthStencilState = &ds, .pColorBlendState = &cb, .pDynamicState = &dy,
        .layout = playout, .renderPass = d->rp, .subpass = 0};
    VkPipeline p;
    if (d->vertex_library) {
        const VkGraphicsPipelineLibraryFlagsEXT parts[] = {
            VK_GRAPHICS_PIPELINE_LIBRARY_VERTEX_INPUT_INTERFACE_BIT_EXT,
            VK_GRAPHICS_PIPELINE_LIBRARY_PRE_RASTERIZATION_SHADERS_BIT_EXT,
            VK_GRAPHICS_PIPELINE_LIBRARY_FRAGMENT_SHADER_BIT_EXT,
            VK_GRAPHICS_PIPELINE_LIBRARY_FRAGMENT_OUTPUT_INTERFACE_BIT_EXT};
        VkPipeline libraries[4];
        for (unsigned i = 0; i < ARRAY_LEN(parts); i++) {
            VkGraphicsPipelineLibraryCreateInfoEXT part = {
                .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_LIBRARY_CREATE_INFO_EXT,
                .flags = parts[i]};
            VkGraphicsPipelineCreateInfo library = ci;
            library.pNext = &part;
            library.flags = VK_PIPELINE_CREATE_LIBRARY_BIT_KHR;
            library.stageCount = i == 1 || i == 2 ? 1 : 0;
            library.pStages = i == 2 ? &st[1] : st;
            VKC(vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &library, NULL, &libraries[i]));
        }
        VkPipelineLibraryCreateInfoKHR link = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LIBRARY_CREATE_INFO_KHR,
            .libraryCount = ARRAY_LEN(libraries), .pLibraries = libraries};
        ci.pNext = &link;
        ci.stageCount = 0;
        VKC(vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &ci, NULL, &p));
        PFN_vkDestroyPipeline destroy_library = (PFN_vkDestroyPipeline)vkGetDeviceProcAddr(dev, "vkDestroyPipeline");
        if (!destroy_library) exit(1);
        for (unsigned i = 0; i < ARRAY_LEN(libraries); i++) destroy_library(dev, libraries[i], NULL);
        return p;
    }
    VKC(vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &ci, NULL, &p));
    return p;
}

static void rect(VkCommandBuffer cb, int32_t x, int32_t y, uint32_t w, uint32_t h)
{
    VkViewport v = {(float)x, (float)y, (float)w, (float)h, 0.0f, 1.0f};
    VkRect2D s = {{x, y}, {w, h}};
    vkCmdSetViewport(cb, 0, 1, &v);
    vkCmdSetScissor(cb, 0, 1, &s);
}

static void push(VkCommandBuffer cb, const float v[16])
{
    vkCmdPushConstants(cb, playout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0,
                       64, v);
}

static void push_color(VkCommandBuffer cb, float r, float g, float b, float a, float z)
{
    float v[16] = {r, g, b, a};
    v[12] = z;
    push(cb, v);
}

typedef struct {
    VkFilter filter; VkSamplerMipmapMode mip; VkSamplerAddressMode addr; VkBorderColor border;
    float aniso, bias, minlod, maxlod; bool compare; VkCompareOp cop;
} SmpDesc;

static VkSampler smp_new(SmpDesc d)
{
    VkSamplerCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .magFilter = d.filter, .minFilter = d.filter, .mipmapMode = d.mip,
        .addressModeU = d.addr, .addressModeV = d.addr, .addressModeW = d.addr,
        .mipLodBias = d.bias, .anisotropyEnable = d.aniso > 1.0f, .maxAnisotropy = d.aniso > 1.0f ? d.aniso : 1.0f,
        .compareEnable = d.compare, .compareOp = d.cop, .minLod = d.minlod,
        .maxLod = d.maxlod > 0.0f ? d.maxlod : VK_LOD_CLAMP_NONE, .borderColor = d.border};
    VkSampler s;
    VKC(vkCreateSampler(dev, &ci, NULL, &s));
    return s;
}

static VkSampler smp_simple(VkFilter f)
{
    return smp_new((SmpDesc){.filter = f, .mip = VK_SAMPLER_MIPMAP_MODE_NEAREST,
                             .addr = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE});
}

static VkDescriptorSet ds_new(VkImageView v, VkSampler s, VkImageLayout l)
{
    VkDescriptorSetAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = dpool, .descriptorSetCount = 1, .pSetLayouts = &dsl};
    VkDescriptorSet set;
    VKC(vkAllocateDescriptorSets(dev, &ai, &set));
    VkDescriptorImageInfo ii = {s, v, l};
    VkWriteDescriptorSet w = {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = set,
        .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .pImageInfo = &ii};
    vkUpdateDescriptorSets(dev, 1, &w, 0, NULL);
    return set;
}

static void ds_bind(VkCommandBuffer cb, VkDescriptorSet s)
{
    vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, playout, 0, 1, &s, 0, NULL);
}

static void bind_vb(VkCommandBuffer cb, uint32_t slot, const Buf *b, VkDeviceSize off)
{
    vkCmdBindVertexBuffers(cb, slot, 1, &b->buf, &off);
}

/* A single-colour-target scene helper: RGBA8-or-other target, clear to
 * opaque black, one render pass open on return. */
typedef struct { Img rt; VkRenderPass rp; VkFramebuffer fb; VkCommandBuffer cb; } Target;

static Target target_begin(VkFormat f, uint32_t w, uint32_t h)
{
    Target t;
    RpDesc r = {.ncolor = 1, .color = {f}};
    VkClearValue cv = {.color = {{0.0f, 0.0f, 0.0f, 1.0f}}};
    t.rt = img_new(f, w, h, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_RT);
    t.rp = rp_new(&r);
    t.fb = fb_new(t.rp, 1, &t.rt.view, w, h);
    t.cb = cb_begin();
    rp_begin(t.cb, t.rp, t.fb, w, h, 1, &cv);
    rect(t.cb, 0, 0, w, h);
    return t;
}

static void target_end(Target *t, const char *tag)
{
    vkCmdEndRenderPass(t->cb);
    cb_submit(t->cb);
    dump_img(tag, &t->rt, VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
}

/* Random texel data that is valid for the format: float formats get
 * values in [0, 1] so no NaN/Inf reaches the comparison. */
static void fill_texels(VkFormat f, uint8_t *p, size_t bytes)
{
    switch (f) {
    case VK_FORMAT_R16G16B16A16_SFLOAT: case VK_FORMAT_R16G16_SFLOAT:
    case VK_FORMAT_R16G16B16_SFLOAT: case VK_FORMAT_R16_SFLOAT:
        for (size_t i = 0; i + 1 < bytes; i += 2) {
            uint16_t h = (uint16_t)(rnd() % 0x3c01u);
            memcpy(p + i, &h, 2);
        }
        break;
    case VK_FORMAT_R32_SFLOAT: case VK_FORMAT_R32G32_SFLOAT: case VK_FORMAT_R32G32B32_SFLOAT:
    case VK_FORMAT_R32G32B32A32_SFLOAT:
        for (size_t i = 0; i + 3 < bytes; i += 4) {
            float v = (float)(rnd() & 0xffffu) / 65536.0f;
            memcpy(p + i, &v, 4);
        }
        break;
    default:
        for (size_t i = 0; i < bytes; i++) p[i] = (uint8_t)(rnd() >> 11);
    }
}

/* ------------------------------------------------------------------ */
/* 1. Textures and samplers. */

static int s_tex_sampling(int arg)
{
    (void)arg;
    uint8_t d[16 * 16 * 4];
    for (uint32_t j = 0; j < 16; j++)
        for (uint32_t i = 0; i < 16; i++) {
            uint8_t *t = d + 4 * (j * 16 + i);
            t[0] = (uint8_t)(i * 16 + (j & 1) * 8); t[1] = (uint8_t)(j * 16);
            t[2] = ((i ^ j) & 1) ? 255 : 0; t[3] = (uint8_t)(255 - (i + j) * 8);
        }
    Img tex = img_new(VK_FORMAT_R8G8B8A8_UNORM, 16, 16, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_TEX);
    img_upload(&tex, VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, d, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

    static const struct { VkFilter f; VkSamplerAddressMode am; VkBorderColor bc; float sx, ox, oy; int mode; } c[16] = {
        {VK_FILTER_NEAREST, VK_SAMPLER_ADDRESS_MODE_REPEAT, 0, 1.0f / 32, 0, 0, 0},
        {VK_FILTER_LINEAR, VK_SAMPLER_ADDRESS_MODE_REPEAT, 0, 1.0f / 32, 0, 0, 0},
        {VK_FILTER_NEAREST, VK_SAMPLER_ADDRESS_MODE_REPEAT, 0, 1.0f / 4, 0, 0, 0},
        {VK_FILTER_LINEAR, VK_SAMPLER_ADDRESS_MODE_REPEAT, 0, 1.0f / 4, 0, 0, 0},
        {VK_FILTER_LINEAR, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE, 0, 3.0f / 32, -1, -1, 0},
        {VK_FILTER_LINEAR, VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT, 0, 3.0f / 32, -1, -1, 0},
        {VK_FILTER_LINEAR, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER, VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE, 3.0f / 32, -1, -1, 0},
        {VK_FILTER_LINEAR, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER, VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK, 3.0f / 32, -1, -1, 0},
        {VK_FILTER_NEAREST, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER, VK_BORDER_COLOR_FLOAT_OPAQUE_BLACK, 3.0f / 32, -1, -1, 0},
        {VK_FILTER_LINEAR, VK_SAMPLER_ADDRESS_MODE_REPEAT, 0, 1.0f / 32, 1.0f / 64, 3.0f / 64, 0},
        {VK_FILTER_LINEAR, VK_SAMPLER_ADDRESS_MODE_REPEAT, 0, 1.0f / 64, 0.25f, 0.125f, 0},
        {VK_FILTER_LINEAR, VK_SAMPLER_ADDRESS_MODE_REPEAT, 0, 1.0f / 32, 0, 0, 1},
        {VK_FILTER_NEAREST, VK_SAMPLER_ADDRESS_MODE_REPEAT, 0, 1.0f / 32, 0, 0, 2},
        {VK_FILTER_LINEAR, VK_SAMPLER_ADDRESS_MODE_REPEAT, 0, 1.0f / 32, 0, 0, 2},
        {VK_FILTER_LINEAR, VK_SAMPLER_ADDRESS_MODE_REPEAT, 0, 1.0f / 16, 0, 0, 0},
        {VK_FILTER_NEAREST, VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT, 0, 3.0f / 32, -1, -1, 0},
    };
    Target t = target_begin(VK_FORMAT_R8G8B8A8_UNORM, 128, 128);
    PipeDesc pd = pipe_defaults(t.rp, "fstri.vert", "tex.frag", 1);
    vkCmdBindPipeline(t.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pd));
    for (int i = 0; i < 16; i++) {
        const float x = (float)(i % 4 * 32), y = (float)(i / 4 * 32);
        VkSampler s = smp_new((SmpDesc){.filter = c[i].f, .mip = VK_SAMPLER_MIPMAP_MODE_NEAREST,
                                        .addr = c[i].am, .border = c[i].bc});
        float pc[16] = {x, y, c[i].sx, c[i].sx, c[i].ox, c[i].oy, 0.0f, (float)c[i].mode};
        ds_bind(t.cb, ds_new(tex.view, s, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
        push(t.cb, pc);
        rect(t.cb, (int32_t)x, (int32_t)y, 32, 32);
        vkCmdDraw(t.cb, 3, 1, 0, 0);
    }
    target_end(&t, "color");
    return 0;
}

static int s_tex_mip(int arg)
{
    (void)arg;
    Img tex = img_new(VK_FORMAT_R8G8B8A8_UNORM, 64, 64, 7, 1, VK_SAMPLE_COUNT_1_BIT, U_TEX);
    static uint8_t d[64 * 64 * 4];
    for (uint32_t l = 0; l < 7; l++) {
        const uint32_t s = 64u >> l;
        const uint8_t a[4] = {(uint8_t)(l * 36), (uint8_t)(255 - l * 36), (uint8_t)((l & 1) * 255), 255};
        const uint8_t b[4] = {(uint8_t)(255 - l * 20), (uint8_t)(l * 20), 128, (uint8_t)(255 - l * 16)};
        for (uint32_t j = 0; j < s; j++)
            for (uint32_t i = 0; i < s; i++)
                memcpy(d + 4 * (j * s + i), (((i >> 2) ^ (j >> 2)) & 1) ? a : b, 4);
        img_upload(&tex, VK_IMAGE_ASPECT_COLOR_BIT, l, 0, d, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }
    const float aniso = feats.samplerAnisotropy ? 16.0f : 1.0f;
    printf("CAP samplerAnisotropy=%d\n", feats.samplerAnisotropy);
    const SmpDesc sd[8] = {
        {VK_FILTER_LINEAR, VK_SAMPLER_MIPMAP_MODE_LINEAR, VK_SAMPLER_ADDRESS_MODE_REPEAT},
        {VK_FILTER_LINEAR, VK_SAMPLER_MIPMAP_MODE_NEAREST, VK_SAMPLER_ADDRESS_MODE_REPEAT},
        {VK_FILTER_LINEAR, VK_SAMPLER_MIPMAP_MODE_LINEAR, VK_SAMPLER_ADDRESS_MODE_REPEAT},
        {VK_FILTER_LINEAR, VK_SAMPLER_MIPMAP_MODE_LINEAR, VK_SAMPLER_ADDRESS_MODE_REPEAT, 0, aniso},
        {VK_FILTER_LINEAR, VK_SAMPLER_MIPMAP_MODE_LINEAR, VK_SAMPLER_ADDRESS_MODE_REPEAT, 0, 1, 1.5f},
        {VK_FILTER_LINEAR, VK_SAMPLER_MIPMAP_MODE_LINEAR, VK_SAMPLER_ADDRESS_MODE_REPEAT, 0, 1, 0, 2.0f, 4.0f},
        {VK_FILTER_NEAREST, VK_SAMPLER_MIPMAP_MODE_NEAREST, VK_SAMPLER_ADDRESS_MODE_REPEAT},
        {VK_FILTER_LINEAR, VK_SAMPLER_MIPMAP_MODE_LINEAR, VK_SAMPLER_ADDRESS_MODE_REPEAT},
    };
    static const float scale[8] = {1.0f / 64, 1.0f / 64, 1.0f / 64, 1.0f / 64, 1.0f / 64, 1.0f / 64, 1.0f / 64, 1.0f / 16};
    static const int mode[8] = {2, 2, 1, 2, 2, 2, 2, 0};
    Target t = target_begin(VK_FORMAT_R8G8B8A8_UNORM, 256, 128);
    PipeDesc pd = pipe_defaults(t.rp, "fstri.vert", "tex.frag", 1);
    vkCmdBindPipeline(t.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pd));
    for (int i = 0; i < 8; i++) {
        const float x = (float)(i % 4 * 64), y = (float)(i / 4 * 64);
        float pc[16] = {x, y, scale[i], scale[i], 0.0f, 0.0f, 2.5f, (float)mode[i]};
        ds_bind(t.cb, ds_new(tex.view, smp_new(sd[i]), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
        push(t.cb, pc);
        rect(t.cb, (int32_t)x, (int32_t)y, 64, 64);
        vkCmdDraw(t.cb, 3, 1, 0, 0);
    }
    target_end(&t, "color");
    return 0;
}

static int s_tex_formats(int arg)
{
    static const VkFormat plain[] = {
        VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R8G8B8A8_SNORM, VK_FORMAT_R8G8B8A8_SRGB,
        VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_B8G8R8A8_SRGB, VK_FORMAT_R5G6B5_UNORM_PACK16,
        VK_FORMAT_B5G6R5_UNORM_PACK16, VK_FORMAT_A1R5G5B5_UNORM_PACK16,
        VK_FORMAT_R4G4B4A4_UNORM_PACK16, VK_FORMAT_B4G4R4A4_UNORM_PACK16,
        VK_FORMAT_A2B10G10R10_UNORM_PACK32, VK_FORMAT_A2R10G10B10_UNORM_PACK32,
        VK_FORMAT_R16G16B16A16_SFLOAT, VK_FORMAT_R16G16B16A16_UNORM, VK_FORMAT_R16G16_SNORM,
        VK_FORMAT_R32_SFLOAT, VK_FORMAT_R32G32B32A32_SFLOAT, VK_FORMAT_R8_UNORM,
        VK_FORMAT_R8G8_UNORM, VK_FORMAT_R16_UNORM, VK_FORMAT_B10G11R11_UFLOAT_PACK32,
        VK_FORMAT_E5B9G9R9_UFLOAT_PACK32};
    static const VkFormat bc[] = {VK_FORMAT_BC1_RGB_UNORM_BLOCK,
        VK_FORMAT_BC1_RGBA_UNORM_BLOCK, VK_FORMAT_BC2_UNORM_BLOCK, VK_FORMAT_BC3_UNORM_BLOCK,
        VK_FORMAT_BC4_UNORM_BLOCK, VK_FORMAT_BC4_SNORM_BLOCK, VK_FORMAT_BC5_UNORM_BLOCK,
        VK_FORMAT_BC6H_UFLOAT_BLOCK, VK_FORMAT_BC7_UNORM_BLOCK, VK_FORMAT_BC7_SRGB_BLOCK};
    const VkFormat *f = arg ? bc : plain;
    const int nf = arg ? (int)ARRAY_LEN(bc) : (int)ARRAY_LEN(plain);
    Img tex[32];
    bool ok[32], lin[32];
    static uint8_t d[8 * 8 * 16];
    for (int i = 0; i < nf; i++) {
        ok[i] = fmt_has(f[i], VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT, "sampled");
        lin[i] = ok[i] && fmt_has(f[i], VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT, "linear");
        rng = 0x9e3779b9u * (uint32_t)(i + 1);
        if (!ok[i]) { skipped_parts++; continue; }
        tex[i] = img_new(f[i], 8, 8, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_TEX);
        fill_texels(f[i], d, level_bytes(f[i], VK_IMAGE_ASPECT_COLOR_BIT, 8, 8, 1));
        img_upload(&tex[i], VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, d, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }
    VkSampler sn = smp_simple(VK_FILTER_NEAREST), sl = smp_simple(VK_FILTER_LINEAR);
    /* nearest cells first, then the same formats filtered linearly */
    Target t = target_begin(VK_FORMAT_R8G8B8A8_UNORM, 256, (uint32_t)((2 * nf + 7) / 8 * 32));
    PipeDesc pd = pipe_defaults(t.rp, "fstri.vert", "tex.frag", 1);
    vkCmdBindPipeline(t.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pd));
    for (int c = 0; c < 2 * nf; c++) {
        const int i = c % nf;
        if (!ok[i] || (c >= nf && !lin[i])) continue;
        const float x = (float)(c % 8 * 32), y = (float)(c / 8 * 32);
        float pc[16] = {x, y, 1.0f / 32, 1.0f / 32, 0, 0, 0, 0};
        ds_bind(t.cb, ds_new(tex[i].view, c < nf ? sn : sl, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
        push(t.cb, pc);
        rect(t.cb, (int32_t)x, (int32_t)y, 32, 32);
        vkCmdDraw(t.cb, 3, 1, 0, 0);
    }
    target_end(&t, "color");
    return 0;
}

static int s_tex_int(int arg)
{
    (void)arg;
    static const VkFormat f[5] = {VK_FORMAT_R8_UINT, VK_FORMAT_R8G8B8A8_UINT,
        VK_FORMAT_R16G16B16A16_UINT, VK_FORMAT_R32_UINT, VK_FORMAT_R32G32B32A32_UINT};
    static uint8_t d[8 * 8 * 16];
    VkSampler sn = smp_simple(VK_FILTER_NEAREST);
    Target t = target_begin(VK_FORMAT_R8G8B8A8_UNORM, 160, 32);
    PipeDesc pd = pipe_defaults(t.rp, "fstri.vert", "texu.frag", 1);
    vkCmdBindPipeline(t.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pd));
    for (int i = 0; i < 5; i++) {
        if (!fmt_has(f[i], VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT, "sampled")) { skipped_parts++; continue; }
        rng = 0x51ed270bu * (uint32_t)(i + 1);
        Img tex = img_new(f[i], 8, 8, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_TEX);
        fill_texels(f[i], d, level_bytes(f[i], VK_IMAGE_ASPECT_COLOR_BIT, 8, 8, 1));
        img_upload(&tex, VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, d, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        float pc[16] = {(float)(i * 32), 0, 1.0f / 32, 1.0f / 32};
        ds_bind(t.cb, ds_new(tex.view, sn, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
        push(t.cb, pc);
        rect(t.cb, i * 32, 0, 32, 32);
        vkCmdDraw(t.cb, 3, 1, 0, 0);
    }
    target_end(&t, "color");
    return 0;
}

static int s_tex_dims(int arg)
{
    (void)arg;
    uint8_t d[8 * 8 * 8 * 4];
    const VkImageLayout ro = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    Img cube = img_new_ex(VK_FORMAT_R8G8B8A8_UNORM, 8, 8, 1, 1, 6, VK_SAMPLE_COUNT_1_BIT, U_TEX, IMG_CUBE);
    for (uint32_t face = 0; face < 6; face++) {
        const uint32_t c = palette(face + 1);
        for (uint32_t i = 0; i < 64; i++) {
            uint32_t v = (((i & 7) ^ (i >> 3)) & 1) ? c : ((c >> 1) & 0x7f7f7f7fu) | 0xff000000u;
            v = (v & 0xffffff00u) | ((v + i * 3) & 0xffu);
            memcpy(d + 4 * i, &v, 4);
        }
        img_upload(&cube, VK_IMAGE_ASPECT_COLOR_BIT, 0, face, d, ro);
    }
    Img arr = img_new(VK_FORMAT_R8G8B8A8_UNORM, 8, 8, 1, 4, VK_SAMPLE_COUNT_1_BIT, U_TEX);
    for (uint32_t l = 0; l < 4; l++) {
        rng = 0xabcdef01u + l;
        fill_texels(VK_FORMAT_R8G8B8A8_UNORM, d, 256);
        img_upload(&arr, VK_IMAGE_ASPECT_COLOR_BIT, 0, l, d, ro);
    }
    Img vol = img_new_ex(VK_FORMAT_R8G8B8A8_UNORM, 8, 8, 8, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_TEX, IMG_3D);
    rng = 0x3d3d3d3du;
    fill_texels(VK_FORMAT_R8G8B8A8_UNORM, d, sizeof(d));
    img_upload(&vol, VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, d, ro);

    VkSampler sn = smp_simple(VK_FILTER_NEAREST), sl = smp_simple(VK_FILTER_LINEAR);
    VkSampler srep = smp_new((SmpDesc){.filter = VK_FILTER_LINEAR, .addr = VK_SAMPLER_ADDRESS_MODE_REPEAT});
    Target t = target_begin(VK_FORMAT_R8G8B8A8_UNORM, 128, 128);
    PipeDesc pc_cube = pipe_defaults(t.rp, "fstri.vert", "texcube.frag", 1);
    PipeDesc pc_arr = pipe_defaults(t.rp, "fstri.vert", "texarr.frag", 1);
    PipeDesc pc_3d = pipe_defaults(t.rp, "fstri.vert", "tex3d.frag", 1);
    VkPipeline p_cube = pipe_new(&pc_cube), p_arr = pipe_new(&pc_arr), p_3d = pipe_new(&pc_3d);
    /* major axis, U axis, V axis per cube cell */
    static const float cf[8][9] = {
        {1, 0, 0, 0, 0, -1, 0, -1, 0}, {-1, 0, 0, 0, 0, 1, 0, -1, 0},
        {0, 1, 0, 1, 0, 0, 0, 0, 1},   {0, -1, 0, 1, 0, 0, 0, 0, -1},
        {0, 0, 1, 1, 0, 0, 0, -1, 0},  {0, 0, -1, -1, 0, 0, 0, -1, 0},
        {1, 0.9f, 0.9f, 0, 0.25f, 0, 0, 0, 0.25f}, {1, 0.9f, 0.9f, 0, 0.25f, 0, 0, 0, 0.25f}};
    vkCmdBindPipeline(t.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, p_cube);
    for (int i = 0; i < 8; i++) {
        const float x = (float)(i % 4 * 32), y = (float)(i / 4 * 32);
        float pc[16] = {x, y, 1.0f / 32, 1.0f / 32, cf[i][0], cf[i][1], cf[i][2], 0,
                        cf[i][3], cf[i][4], cf[i][5], 0, 0, cf[i][6], cf[i][7], cf[i][8]};
        ds_bind(t.cb, ds_new(cube.view, i == 6 ? sn : sl, ro));
        push(t.cb, pc);
        rect(t.cb, (int32_t)x, (int32_t)y, 32, 32);
        vkCmdDraw(t.cb, 3, 1, 0, 0);
    }
    vkCmdBindPipeline(t.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, p_arr);
    for (int i = 0; i < 4; i++) {
        const float x = (float)(i * 32), y = 64;
        float pc[16] = {x, y, 1.0f / 32, 1.0f / 32, 0, 0, (float)i, 0};
        ds_bind(t.cb, ds_new(arr.view, i & 1 ? srep : sn, ro));
        push(t.cb, pc);
        rect(t.cb, (int32_t)x, (int32_t)y, 32, 32);
        vkCmdDraw(t.cb, 3, 1, 0, 0);
    }
    vkCmdBindPipeline(t.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, p_3d);
    static const float z[4][2] = {{2.5f / 8, 0}, {3.0f / 8, 0}, {0.3f, 0}, {0, 1}};
    for (int i = 0; i < 4; i++) {
        const float x = (float)(i * 32), y = 96;
        float pc[16] = {x, y, 1.0f / 32, 1.0f / 32, 0, 0, z[i][0], z[i][1]};
        ds_bind(t.cb, ds_new(vol.view, i == 0 ? sn : sl, ro));
        push(t.cb, pc);
        rect(t.cb, (int32_t)x, (int32_t)y, 32, 32);
        vkCmdDraw(t.cb, 3, 1, 0, 0);
    }
    target_end(&t, "color");
    return 0;
}

/* ------------------------------------------------------------------ */
/* 2. Depth and stencil. */

typedef struct { float x, y, z; uint32_t c; } V3C;
typedef struct { float x, y; uint32_t c; } V2C;

static const V3C DEPTH_TRIS[] = {
    {-0.9f, -0.9f, 0.2f, 0xff0000ffu}, {0.9f, -0.9f, 0.8f, 0xff0000ffu}, {-0.9f, 0.9f, 0.2f, 0xff0000ffu},
    {-0.8f, -0.8f, 0.8f, 0xff00ff00u}, {0.9f, -0.8f, 0.8f, 0xff00ff00u}, {0.0f, 0.9f, 0.1f, 0xff00ff00u},
    {-0.3f, -0.3f, 0.5f, 0xffff0000u}, {0.5f, -0.2f, 0.5f, 0xffff0000u}, {0.1f, 0.6f, 0.5f, 0xffff0000u},
    {-1.0f, -1.0f, 0.95f, 0xffffffffu}, {1.0f, -1.0f, 0.95f, 0xffffffffu}, {0.0f, 1.0f, 0.95f, 0xffffffffu},
    {-0.2f, 0.1f, 0.05f, 0xffff00ffu}, {0.2f, 0.1f, 0.05f, 0xffff00ffu}, {0.0f, 0.4f, 0.05f, 0xffff00ffu},
};

static const VkFormat DEPTH_FMTS[] = {VK_FORMAT_D16_UNORM, VK_FORMAT_D32_SFLOAT,
    VK_FORMAT_X8_D24_UNORM_PACK32, VK_FORMAT_D24_UNORM_S8_UINT, VK_FORMAT_D32_SFLOAT_S8_UINT,
    VK_FORMAT_S8_UINT};

static bool ds_supported(VkFormat f)
{
    return fmt_has(f, VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT, "ds_attachment");
}

static int s_depth(int arg)
{
    const VkFormat df = DEPTH_FMTS[arg];
    if (!ds_supported(df)) return 3;
    Img c = img_new(VK_FORMAT_R8G8B8A8_UNORM, 128, 128, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_RT);
    Img z = img_new(df, 128, 128, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_DS);
    RpDesc r1 = {.ncolor = 1, .color = {VK_FORMAT_R8G8B8A8_UNORM}, .depth = df,
                 .color_final = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                 .depth_final = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    RpDesc r2 = r1;
    r2.load = true; r2.color_final = 0; r2.depth_final = 0;
    VkRenderPass rp1 = rp_new(&r1), rp2 = rp_new(&r2);
    VkImageView v[2] = {c.view, z.view};
    VkFramebuffer fb1 = fb_new(rp1, 2, v, 128, 128), fb2 = fb_new(rp2, 2, v, 128, 128);
    Buf vb = buf_data(VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, DEPTH_TRIS, sizeof(DEPTH_TRIS));

    PipeDesc pd = pipe_defaults(rp1, "vcol.vert", "vf.frag", 1);
    pipe_v3c(&pd);
    pd.depth_test = pd.depth_write = true;
    VkPipeline p_less = pipe_new(&pd);
    PipeDesc pg = pipe_defaults(rp2, "fstri.vert", "pcol.frag", 1);
    pg.depth_test = true; pg.depth_op = VK_COMPARE_OP_GREATER;
    VkPipeline p_greater = pipe_new(&pg);
    pd.rp = rp2;
    VkPipeline p_less2 = pipe_new(&pd);

    VkClearValue cv[2] = {{.color = {{0, 0, 0, 1}}}, {.depthStencil = {1.0f, 0}}};
    VkCommandBuffer cb = cb_begin();
    rp_begin(cb, rp1, fb1, 128, 128, 2, cv);
    rect(cb, 0, 0, 128, 128);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, p_less);
    bind_vb(cb, 0, &vb, 0);
    vkCmdDraw(cb, 12, 1, 0, 0);
    vkCmdEndRenderPass(cb);
    rp_begin(cb, rp2, fb2, 128, 128, 0, NULL);
    rect(cb, 0, 0, 128, 128);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, p_greater);
    push_color(cb, 1, 1, 0, 1, 0.5f);
    vkCmdDraw(cb, 3, 1, 0, 0);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, p_less2);
    vkCmdDraw(cb, 3, 1, 12, 0);
    vkCmdEndRenderPass(cb);
    cb_submit(cb);
    dump_img("color", &c, VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    dump_all_aspects("ds", &z, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    return 0;
}

static int s_depth_ops(int arg)
{
    (void)arg;
    const VkFormat df = VK_FORMAT_D32_SFLOAT;
    Img c = img_new(VK_FORMAT_R8G8B8A8_UNORM, 128, 128, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_RT);
    Img z = img_new(df, 128, 128, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_DS);
    RpDesc r = {.ncolor = 1, .color = {VK_FORMAT_R8G8B8A8_UNORM}, .depth = df};
    VkRenderPass rp = rp_new(&r);
    VkImageView v[2] = {c.view, z.view};
    VkFramebuffer fb = fb_new(rp, 2, v, 128, 128);
    static const V3C quad[6] = {
        {-1, -1, 0.25f, 0xff404040u}, {1, -1, 0.75f, 0xff404040u}, {-1, 1, 0.25f, 0xff404040u},
        {1, -1, 0.75f, 0xff404040u}, {1, 1, 0.75f, 0xff404040u}, {-1, 1, 0.25f, 0xff404040u}};
    Buf vb = buf_data(VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, quad, sizeof(quad));
    PipeDesc pr = pipe_defaults(rp, "vcol.vert", "vf.frag", 1);
    pipe_v3c(&pr);
    pr.depth_test = pr.depth_write = true; pr.depth_op = VK_COMPARE_OP_ALWAYS;
    VkPipeline p_ref = pipe_new(&pr);
    VkClearValue cv[2] = {{.color = {{0, 0, 0, 1}}}, {.depthStencil = {1.0f, 0}}};
    VkCommandBuffer cb = cb_begin();
    rp_begin(cb, rp, fb, 128, 128, 2, cv);
    for (int i = 0; i < 16; i++) {
        PipeDesc pt = pipe_defaults(rp, "fstri.vert", "pcol.frag", 1);
        pt.depth_test = true; pt.depth_write = i >= 8; pt.depth_op = (VkCompareOp)(i % 8);
        VkPipeline p = pipe_new(&pt);
        const uint32_t col = palette((uint32_t)i);
        rect(cb, i % 4 * 32, i / 4 * 32, 32, 32);
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, p_ref);
        bind_vb(cb, 0, &vb, 0);
        vkCmdDraw(cb, 6, 1, 0, 0);
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, p);
        push_color(cb, (col & 0xff) / 255.0f, (col >> 8 & 0xff) / 255.0f, (col >> 16 & 0xff) / 255.0f,
                   1.0f, 0.5f);
        vkCmdDraw(cb, 3, 1, 0, 0);
    }
    vkCmdEndRenderPass(cb);
    cb_submit(cb);
    dump_img("color", &c, VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    dump_all_aspects("ds", &z, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    return 0;
}

static int s_depth_bias(int arg)
{
    const VkFormat df = arg ? VK_FORMAT_D32_SFLOAT : VK_FORMAT_D16_UNORM;
    printf("CAP depthBiasClamp=%d depthClamp=%d\n", feats.depthBiasClamp, feats.depthClamp);
    Img c = img_new(VK_FORMAT_R8G8B8A8_UNORM, 192, 128, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_RT);
    Img z = img_new(df, 192, 128, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_DS);
    RpDesc r = {.ncolor = 1, .color = {VK_FORMAT_R8G8B8A8_UNORM}, .depth = df};
    VkRenderPass rp = rp_new(&r);
    VkImageView v[2] = {c.view, z.view};
    VkFramebuffer fb = fb_new(rp, 2, v, 192, 128);
    static const V3C quad[12] = {
        {-1, -1, 0.2f, 0xff0080ffu}, {1, -1, 0.6f, 0xff0080ffu}, {-1, 1, 0.3f, 0xff0080ffu},
        {1, -1, 0.6f, 0xff0080ffu}, {1, 1, 0.7f, 0xff0080ffu}, {-1, 1, 0.3f, 0xff0080ffu},
        {-1, -1, -0.5f, 0xff80ff00u}, {1, -1, 1.5f, 0xff80ff00u}, {-1, 1, -0.5f, 0xff80ff00u},
        {1, -1, 1.5f, 0xff80ff00u}, {1, 1, 1.5f, 0xff80ff00u}, {-1, 1, -0.5f, 0xff80ff00u}};
    Buf vb = buf_data(VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, quad, sizeof(quad));
    static const float bias[4][3] = {{0, 0, 0}, {50, 0, 0}, {0, 1.5f, 0}, {50, 1.5f, 0.01f}};
    VkClearValue cv[2] = {{.color = {{0, 0, 0, 1}}}, {.depthStencil = {1.0f, 0}}};
    VkCommandBuffer cb = cb_begin();
    rp_begin(cb, rp, fb, 192, 128, 2, cv);
    bind_vb(cb, 0, &vb, 0);
    for (int i = 0; i < 6; i++) {
        PipeDesc pd = pipe_defaults(rp, "vcol.vert", "vf.frag", 1);
        pipe_v3c(&pd);
        pd.depth_test = pd.depth_write = true; pd.depth_op = VK_COMPARE_OP_ALWAYS;
        if (i < 4) {
            pd.depth_bias = true;
            pd.bias_const = bias[i][0]; pd.bias_slope = bias[i][1];
            pd.bias_clamp = feats.depthBiasClamp ? bias[i][2] : 0.0f;
        } else {
            pd.depth_clamp = i == 4 && feats.depthClamp;
        }
        rect(cb, i % 3 * 64, i / 3 * 64, 64, 64);
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pd));
        vkCmdDraw(cb, 6, 1, i < 4 ? 0 : 6, 0);
    }
    vkCmdEndRenderPass(cb);
    cb_submit(cb);
    dump_img("color", &c, VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    dump_all_aspects("ds", &z, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    return 0;
}

static int s_stencil(int arg)
{
    const VkFormat df = DEPTH_FMTS[arg];
    if (!ds_supported(df)) return 3;
    Img c = img_new(VK_FORMAT_R8G8B8A8_UNORM, 128, 128, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_RT);
    Img z = img_new(df, 128, 128, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_DS);
    RpDesc r = {.ncolor = 1, .color = {VK_FORMAT_R8G8B8A8_UNORM}, .depth = df};
    VkRenderPass rp = rp_new(&r);
    VkImageView v[2] = {c.view, z.view};
    VkFramebuffer fb = fb_new(rp, 2, v, 128, 128);
    static const V3C tris[9] = {
        {-0.9f, -0.9f, 0, ~0u}, {0.6f, -0.9f, 0, ~0u}, {-0.9f, 0.6f, 0, ~0u},
        {-0.2f, -0.6f, 0, ~0u}, {0.9f, -0.2f, 0, ~0u}, {0.1f, 0.9f, 0, ~0u},
        {-0.6f, -0.2f, 0, ~0u}, {0.4f, 0.1f, 0, ~0u}, {-0.3f, 0.8f, 0, ~0u}};
    Buf vb = buf_data(VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, tris, sizeof(tris));
    static const VkStencilOp ops[3] = {VK_STENCIL_OP_REPLACE, VK_STENCIL_OP_INCREMENT_AND_CLAMP,
                                       VK_STENCIL_OP_INVERT};
    VkPipeline pw[3];
    for (int i = 0; i < 3; i++) {
        PipeDesc pd = pipe_defaults(rp, "vcol.vert", "vf.frag", 1);
        pipe_v3c(&pd);
        pd.blend[0].colorWriteMask = 0;
        pd.stencil = true;
        pd.st = (VkStencilOpState){.failOp = VK_STENCIL_OP_KEEP, .passOp = ops[i],
            .depthFailOp = VK_STENCIL_OP_KEEP, .compareOp = VK_COMPARE_OP_ALWAYS,
            .compareMask = 0xff, .writeMask = i == 2 ? 0x0f : 0xff, .reference = 0};
        pw[i] = pipe_new(&pd);
    }
    PipeDesc pe = pipe_defaults(rp, "fstri.vert", "pcol.frag", 1);
    pe.stencil = true;
    pe.st = (VkStencilOpState){.failOp = VK_STENCIL_OP_KEEP, .passOp = VK_STENCIL_OP_KEEP,
        .depthFailOp = VK_STENCIL_OP_KEEP, .compareOp = VK_COMPARE_OP_EQUAL,
        .compareMask = 0xff, .writeMask = 0};
    VkPipeline p_eq = pipe_new(&pe);
    static const struct { uint32_t ref; float c[4]; } eq[6] = {
        {1, {1, 0, 0, 1}}, {2, {0, 1, 0, 1}}, {0x0e, {0, 0, 1, 1}}, {0x0f, {1, 1, 1, 1}},
        {0x0d, {0, 1, 1, 1}}, {0x0c, {1, 0, 1, 1}}};
    VkClearValue cv[2] = {{.color = {{0, 0, 0, 1}}}, {.depthStencil = {1.0f, 0}}};
    VkCommandBuffer cb = cb_begin();
    rp_begin(cb, rp, fb, 128, 128, 2, cv);
    rect(cb, 0, 0, 128, 128);
    bind_vb(cb, 0, &vb, 0);
    for (int i = 0; i < 3; i++) {
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pw[i]);
        vkCmdSetStencilReference(cb, VK_STENCIL_FACE_FRONT_AND_BACK, 1);
        vkCmdDraw(cb, 3, 1, (uint32_t)i * 3, 0);
    }
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, p_eq);
    for (int i = 0; i < 6; i++) {
        vkCmdSetStencilReference(cb, VK_STENCIL_FACE_FRONT_AND_BACK, eq[i].ref);
        push_color(cb, eq[i].c[0], eq[i].c[1], eq[i].c[2], eq[i].c[3], 0.0f);
        vkCmdDraw(cb, 3, 1, 0, 0);
    }
    vkCmdEndRenderPass(cb);
    cb_submit(cb);
    dump_img("color", &c, VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    dump_all_aspects("ds", &z, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    return 0;
}

static int s_depth_sample(int arg)
{
    const VkFormat df = arg ? VK_FORMAT_D32_SFLOAT : VK_FORMAT_D16_UNORM;
    if (!fmt_has(df, VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT | VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT,
                 "sampled_ds"))
        return 3;
    const bool lin = fmt_has(df, VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT, "linear");
    const VkImageLayout ro = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    Img z = img_new(df, 128, 128, 1, 1, VK_SAMPLE_COUNT_1_BIT,
                    U_DS | VK_IMAGE_USAGE_SAMPLED_BIT);
    RpDesc r = {.ncolor = 0, .depth = df, .depth_final = ro};
    VkRenderPass rp = rp_new(&r);
    VkFramebuffer fb = fb_new(rp, 1, &z.view, 128, 128);
    Buf vb = buf_data(VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, DEPTH_TRIS, sizeof(DEPTH_TRIS));
    PipeDesc pd = pipe_defaults(rp, "vcol.vert", "vf.frag", 0);
    pipe_v3c(&pd);
    pd.depth_test = pd.depth_write = true;
    VkClearValue cv = {.depthStencil = {1.0f, 0}};
    VkCommandBuffer cb = cb_begin();
    rp_begin(cb, rp, fb, 128, 128, 1, &cv);
    rect(cb, 0, 0, 128, 128);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pd));
    bind_vb(cb, 0, &vb, 0);
    vkCmdDraw(cb, 9, 1, 0, 0);
    vkCmdEndRenderPass(cb);
    cb_submit(cb);

    float pc[16] = {0, 0, 1.0f / 128, 1.0f / 128};
    Target t = target_begin(VK_FORMAT_R32_SFLOAT, 128, 128);
    PipeDesc pr = pipe_defaults(t.rp, "fstri.vert", "depthread.frag", 1);
    vkCmdBindPipeline(t.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pr));
    ds_bind(t.cb, ds_new(z.sview, smp_simple(VK_FILTER_NEAREST), ro));
    push(t.cb, pc);
    vkCmdDraw(t.cb, 3, 1, 0, 0);
    target_end(&t, "read");

    Target s = target_begin(VK_FORMAT_R8G8B8A8_UNORM, 128, 128);
    PipeDesc ps = pipe_defaults(s.rp, "fstri.vert", "shadow.frag", 1);
    vkCmdBindPipeline(s.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&ps));
    ds_bind(s.cb, ds_new(z.sview, smp_new((SmpDesc){.filter = lin ? VK_FILTER_LINEAR : VK_FILTER_NEAREST,
        .addr = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE, .compare = true,
        .cop = VK_COMPARE_OP_LESS_OR_EQUAL}), ro));
    push(s.cb, pc);
    vkCmdDraw(s.cb, 3, 1, 0, 0);
    target_end(&s, "shadow");
    dump_all_aspects("ds", &z, ro);
    return 0;
}

/* ------------------------------------------------------------------ */
/* 3. Blending. */

static const VkFormat BLEND_FMTS[] = {VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R8G8B8A8_SRGB,
    VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_R16G16B16A16_SFLOAT, VK_FORMAT_A2B10G10R10_UNORM_PACK32,
    VK_FORMAT_R5G6B5_UNORM_PACK16, VK_FORMAT_B10G11R11_UFLOAT_PACK32};

static int s_blend_factors(int arg)
{
    const VkFormat f = BLEND_FMTS[arg];
    if (!fmt_has(f, VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT, "blend")) return 3;
    printf("CAP dualSrcBlend=%d\n", feats.dualSrcBlend);
    Target t = target_begin(f, 152, 152);
    PipeDesc pb = pipe_defaults(t.rp, "fstri.vert", "bg.frag", 1);
    vkCmdBindPipeline(t.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pb));
    vkCmdDraw(t.cb, 3, 1, 0, 0);
    for (int s = 0; s < 19; s++)
        for (int d = 0; d < 19; d++) {
            const bool dual = s >= VK_BLEND_FACTOR_SRC1_COLOR || d >= VK_BLEND_FACTOR_SRC1_COLOR;
            if (dual && !feats.dualSrcBlend) { skipped_parts++; continue; }
            PipeDesc pd = pipe_defaults(t.rp, "fstri.vert", dual ? "dual.frag" : "src.frag", 1);
            blend_set(&pd.blend[0], (VkBlendFactor)s, (VkBlendFactor)d, VK_BLEND_OP_ADD,
                      (VkBlendFactor)s, (VkBlendFactor)d, VK_BLEND_OP_ADD);
            vkCmdBindPipeline(t.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pd));
            rect(t.cb, d * 8, s * 8, 8, 8);
            vkCmdDraw(t.cb, 3, 1, 0, 0);
        }
    target_end(&t, "color");
    return 0;
}

static int s_blend_ops(int arg)
{
    const VkFormat f = arg ? VK_FORMAT_R16G16B16A16_SFLOAT : VK_FORMAT_R8G8B8A8_UNORM;
    static const VkBlendFactor fp[8][2] = {
        {VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_ONE},
        {VK_BLEND_FACTOR_SRC_ALPHA, VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA},
        {VK_BLEND_FACTOR_DST_COLOR, VK_BLEND_FACTOR_SRC_COLOR},
        {VK_BLEND_FACTOR_CONSTANT_COLOR, VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_ALPHA},
        {VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_ZERO},
        {VK_BLEND_FACTOR_ZERO, VK_BLEND_FACTOR_ONE},
        {VK_BLEND_FACTOR_DST_ALPHA, VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR},
        {VK_BLEND_FACTOR_SRC_ALPHA_SATURATE, VK_BLEND_FACTOR_ONE}};
    static const struct { VkBlendOp op; VkBlendFactor s, d; } alpha[8] = {
        {VK_BLEND_OP_ADD, VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_ZERO},
        {VK_BLEND_OP_ADD, VK_BLEND_FACTOR_ZERO, VK_BLEND_FACTOR_ONE},
        {VK_BLEND_OP_ADD, VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_ONE},
        {VK_BLEND_OP_SUBTRACT, VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_ONE},
        {VK_BLEND_OP_REVERSE_SUBTRACT, VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_ONE},
        {VK_BLEND_OP_MIN, VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_ONE},
        {VK_BLEND_OP_MAX, VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_ONE},
        {VK_BLEND_OP_ADD, VK_BLEND_FACTOR_DST_ALPHA, VK_BLEND_FACTOR_SRC_ALPHA}};
    static const VkBlendFactor cst[8][2] = {
        {VK_BLEND_FACTOR_CONSTANT_COLOR, VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_COLOR},
        {VK_BLEND_FACTOR_CONSTANT_ALPHA, VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_ALPHA},
        {VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_COLOR, VK_BLEND_FACTOR_CONSTANT_COLOR},
        {VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_ALPHA, VK_BLEND_FACTOR_CONSTANT_ALPHA},
        {VK_BLEND_FACTOR_CONSTANT_COLOR, VK_BLEND_FACTOR_CONSTANT_ALPHA},
        {VK_BLEND_FACTOR_DST_COLOR, VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA},
        {VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR, VK_BLEND_FACTOR_DST_ALPHA},
        {VK_BLEND_FACTOR_SRC_COLOR, VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR}};
    static const uint8_t masks[8] = {1, 2, 4, 8, 3, 5, 0xa, 0xe};
    Target t = target_begin(f, 128, 128);
    PipeDesc pb = pipe_defaults(t.rp, "fstri.vert", "bg.frag", 1);
    vkCmdBindPipeline(t.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pb));
    vkCmdDraw(t.cb, 3, 1, 0, 0);
    for (int row = 0; row < 8; row++)
        for (int col = 0; col < 8; col++) {
            PipeDesc pd = pipe_defaults(t.rp, "fstri.vert", "src.frag", 1);
            VkPipelineColorBlendAttachmentState *b = &pd.blend[0];
            if (row < 5) {
                const VkBlendOp op = (VkBlendOp)row;
                blend_set(b, fp[col][0], fp[col][1], op, fp[col][0], fp[col][1], op);
            } else if (row == 5) {
                blend_set(b, VK_BLEND_FACTOR_SRC_ALPHA, VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
                          VK_BLEND_OP_ADD, alpha[col].s, alpha[col].d, alpha[col].op);
            } else if (row == 6) {
                blend_set(b, cst[col][0], cst[col][1], VK_BLEND_OP_ADD, cst[col][0], cst[col][1],
                          VK_BLEND_OP_ADD);
            } else {
                blend_set(b, VK_BLEND_FACTOR_SRC_ALPHA, VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
                          VK_BLEND_OP_ADD, VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_ZERO, VK_BLEND_OP_ADD);
                b->colorWriteMask = masks[col];
            }
            vkCmdBindPipeline(t.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pd));
            rect(t.cb, col * 16, row * 16, 16, 16);
            vkCmdDraw(t.cb, 3, 1, 0, 0);
        }
    target_end(&t, "color");
    return 0;
}

static int s_blend_logic(int arg)
{
    (void)arg;
    printf("CAP logicOp=%d\n", feats.logicOp);
    if (!feats.logicOp) return 3;
    Target t = target_begin(VK_FORMAT_R8G8B8A8_UNORM, 128, 128);
    PipeDesc pb = pipe_defaults(t.rp, "fstri.vert", "bg.frag", 1);
    vkCmdBindPipeline(t.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pb));
    vkCmdDraw(t.cb, 3, 1, 0, 0);
    for (int i = 0; i < 16; i++) {
        PipeDesc pd = pipe_defaults(t.rp, "fstri.vert", "src.frag", 1);
        pd.logic = true; pd.logic_op = (VkLogicOp)i;
        vkCmdBindPipeline(t.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pd));
        rect(t.cb, i % 4 * 32, i / 4 * 32, 32, 32);
        vkCmdDraw(t.cb, 3, 1, 0, 0);
    }
    target_end(&t, "color");
    return 0;
}

/* ------------------------------------------------------------------ */
/* 4. MSAA. */

static Buf msaa_geometry(uint32_t *count)
{
    static V3C v[3 + 36];
    uint32_t n = 0;
    v[n++] = (V3C){-0.95f, -0.9f, 0.5f, 0xff202080u};
    v[n++] = (V3C){0.9f, -0.7f, 0.5f, 0xff208020u};
    v[n++] = (V3C){-0.6f, 0.95f, 0.5f, 0xff802020u};
    static const float dir[12][2] = {{1, 0.13f}, {0.87f, 0.5f}, {0.5f, 0.87f}, {0.13f, 1},
        {-0.5f, 0.87f}, {-0.87f, 0.5f}, {-1, -0.13f}, {-0.87f, -0.5f}, {-0.5f, -0.87f},
        {0.13f, -1}, {0.5f, -0.87f}, {0.87f, -0.5f}};
    for (int i = 0; i < 12; i++) {
        const uint32_t c = palette((uint32_t)i);
        const float dx = dir[i][0], dy = dir[i][1];
        v[n++] = (V3C){0.05f * dy, -0.05f * dx, 0.5f, c};
        v[n++] = (V3C){0.95f * dx, 0.95f * dy, 0.5f, c};
        v[n++] = (V3C){-0.05f * dy + 0.9f * dx, 0.05f * dx + 0.9f * dy, 0.5f, c};
    }
    *count = n;
    return buf_data(VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, v, sizeof(V3C) * n);
}

/* Reads every sample of `ms` (in SHADER_READ_ONLY) into a (w*samples)xh
 * image of the same format. */
static void dump_samples(const char *tag, const Img *ms)
{
    const uint32_t n = (uint32_t)ms->samples;
    Target t = target_begin(ms->fmt, ms->w * n, ms->h);
    PipeDesc pd = pipe_defaults(t.rp, "fstri.vert", "msfetch.frag", 1);
    float pc[16] = {(float)ms->w};
    vkCmdBindPipeline(t.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pd));
    ds_bind(t.cb, ds_new(ms->view, smp_simple(VK_FILTER_NEAREST), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
    push(t.cb, pc);
    vkCmdDraw(t.cb, 3, 1, 0, 0);
    target_end(&t, tag);
}

enum { MS_PLAIN, MS_DEPTH, MS_SHADING, MS_MASK, MS_CMDRESOLVE, MS_F16, MS_RGBX };

static int s_msaa(int arg)
{
    const int kind = arg >> 4;
    const VkSampleCountFlagBits s = (VkSampleCountFlagBits)(arg & 15);
    const VkFormat f = kind == MS_F16 ? VK_FORMAT_R16G16B16A16_SFLOAT
                     : kind == MS_RGBX ? VK_FORMAT_R5G6B5_UNORM_PACK16 : VK_FORMAT_R8G8B8A8_UNORM;
    const bool rs_ok = (props.limits.framebufferColorSampleCounts & s) &&
                       (props.limits.sampledImageColorSampleCounts & s);
    printf("CAP samples=%d color_ok=%d\n", (int)s, rs_ok);
    if (!rs_ok || !fmt_has(f, VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT, "rt")) return 3;
    if (kind == MS_SHADING) {
        printf("CAP sampleRateShading=%d\n", feats.sampleRateShading);
        if (!feats.sampleRateShading) return 3;
    }
    const VkFormat df = kind == MS_DEPTH ? VK_FORMAT_D32_SFLOAT : VK_FORMAT_UNDEFINED;
    Img ms = img_new(f, 128, 128, 1, 1, s, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
                                            VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
    Img res = img_new(f, 128, 128, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_RT | VK_IMAGE_USAGE_TRANSFER_DST_BIT);
    Img zs = {0};
    RpDesc r = {.ncolor = 1, .color = {f}, .depth = df, .samples = s,
                .resolve = kind != MS_CMDRESOLVE,
                .color_final = kind == MS_CMDRESOLVE ? VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL
                                                     : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkRenderPass rp = rp_new(&r);
    VkImageView v[3];
    uint32_t nv = 0;
    v[nv++] = ms.view;
    if (df) {
        zs = img_new(df, 128, 128, 1, 1, s, U_DS);
        v[nv++] = zs.view;
    }
    if (r.resolve) v[nv++] = res.view;
    VkFramebuffer fb = fb_new(rp, nv, v, 128, 128);
    uint32_t count;
    Buf geo = msaa_geometry(&count);
    Buf dvb = buf_data(VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, DEPTH_TRIS, sizeof(DEPTH_TRIS));
    VkClearValue cv[3] = {{.color = {{0, 0, 0, 1}}}, {.depthStencil = {1.0f, 0}}, {.color = {{0, 0, 0, 1}}}};
    VkCommandBuffer cb = cb_begin();
    rp_begin(cb, rp, fb, 128, 128, nv, cv);
    rect(cb, 0, 0, 128, 128);
    PipeDesc pd = pipe_defaults(rp, "vcol.vert", "vf.frag", 1);
    pipe_v3c(&pd);
    pd.samples = s;
    if (kind == MS_DEPTH) {
        pd.depth_test = pd.depth_write = true;
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pd));
        bind_vb(cb, 0, &dvb, 0);
        vkCmdDraw(cb, 15, 1, 0, 0);
    } else if (kind == MS_SHADING) {
        PipeDesc ps = pipe_defaults(rp, "fstri.vert", "sampleid.frag", 1);
        ps.samples = s; ps.sample_shading = true;
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&ps));
        vkCmdDraw(cb, 3, 1, 0, 0);
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pd));
        bind_vb(cb, 0, &geo, 0);
        vkCmdDraw(cb, 3, 1, 0, 0);
    } else if (kind == MS_MASK) {
        PipeDesc pm = pipe_defaults(rp, "fstri.vert", "pcol.frag", 1);
        pm.samples = s; pm.sample_mask = 0x5;
        rect(cb, 0, 0, 64, 128);
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pm));
        push_color(cb, 1, 0, 0, 1, 0);
        vkCmdDraw(cb, 3, 1, 0, 0);
        PipeDesc pa = pipe_defaults(rp, "fstri.vert", "a2c.frag", 1);
        pa.samples = s; pa.a2c = true;
        rect(cb, 64, 0, 64, 128);
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pa));
        vkCmdDraw(cb, 3, 1, 0, 0);
    } else {
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pd));
        bind_vb(cb, 0, &geo, 0);
        vkCmdDraw(cb, count, 1, 0, 0);
        if (kind == MS_RGBX) {
            PipeDesc pb = pipe_defaults(rp, "fstri.vert", "src.frag", 1);
            pb.samples = s;
            blend_set(&pb.blend[0], VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA, VK_BLEND_FACTOR_DST_ALPHA,
                      VK_BLEND_OP_ADD, VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_ZERO, VK_BLEND_OP_ADD);
            rect(cb, 0, 64, 128, 64);
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pb));
            vkCmdDraw(cb, 3, 1, 0, 0);
        }
    }
    vkCmdEndRenderPass(cb);
    if (kind == MS_CMDRESOLVE) {
        VkImageResolve rr = {.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                             .dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                             .extent = {128, 128, 1}};
        barrier(cb, &res, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        vkCmdResolveImage(cb, ms.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, res.img,
                          VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &rr);
        barrier(cb, &res, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        barrier(cb, &ms, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }
    cb_submit(cb);
    dump_img("resolved", &res, VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    dump_samples("samples", &ms);
    return 0;
}

/* ------------------------------------------------------------------ */
/* 5. Indexed, instanced, indirect draws and vertex formats. */

static V2C *quad_grid(uint32_t pad, uint32_t *nverts)
{
    const uint32_t n = pad + 256;
    V2C *v = calloc(n, sizeof(V2C));
    for (uint32_t i = 0; i < pad; i++) v[i] = (V2C){5.0f, 5.0f, 0xff00ffffu};
    for (uint32_t q = 0; q < 64; q++) {
        const float x0 = -1.0f + (float)(q % 8) * 0.25f + 0.03f, y0 = -1.0f + (float)(q / 8) * 0.25f + 0.03f;
        const float x1 = x0 + 0.19f, y1 = y0 + 0.19f;
        V2C *o = v + pad + q * 4;
        o[0] = (V2C){x0, y0, palette(q)};
        o[1] = (V2C){x1, y0, palette(q + 5)};
        o[2] = (V2C){x0, y1, palette(q + 9)};
        o[3] = (V2C){x1, y1, palette(q + 13)};
    }
    *nverts = n;
    return v;
}

static int s_draw_indexed(int arg)
{
    const bool i32 = arg != 0;
    const uint32_t pad = i32 ? 70000 : 1000;
    uint32_t nv;
    V2C *verts = quad_grid(pad, &nv);
    Buf vb = buf_data(VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, verts, nv * sizeof(V2C));
    uint32_t idx32[2 + 384];
    uint16_t idx16[2 + 384];
    idx32[0] = idx32[1] = 0xdead; idx16[0] = idx16[1] = 0xdead;
    for (uint32_t q = 0; q < 64; q++) {
        /* odd quads start their second triangle at vertex 3: provoking vertex check */
        static const uint32_t ka[6] = {0, 1, 2, 1, 3, 2}, kb[6] = {0, 1, 2, 3, 2, 1};
        for (int j = 0; j < 6; j++) {
            const uint32_t local = q * 4 + ((q & 1) ? kb[j] : ka[j]);
            idx32[2 + q * 6 + j] = local;
            idx16[2 + q * 6 + j] = (uint16_t)local;
        }
    }
    Buf ib = i32 ? buf_data(VK_BUFFER_USAGE_INDEX_BUFFER_BIT, idx32, sizeof(idx32))
                 : buf_data(VK_BUFFER_USAGE_INDEX_BUFFER_BIT, idx16, sizeof(idx16));
    Target t = target_begin(VK_FORMAT_R8G8B8A8_UNORM, 128, 128);
    PipeDesc pd = pipe_defaults(t.rp, "vcol.vert", "vf.frag", 1);
    pipe_v2c(&pd);
    vkCmdBindPipeline(t.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pd));
    bind_vb(t.cb, 0, &vb, 24);
    vkCmdBindIndexBuffer(t.cb, ib.buf, i32 ? 8 : 4, i32 ? VK_INDEX_TYPE_UINT32 : VK_INDEX_TYPE_UINT16);
    vkCmdDrawIndexed(t.cb, 32 * 6, 1, 0, (int32_t)pad - 2, 0);
    vkCmdDrawIndexed(t.cb, 30 * 6, 1, 32 * 6, (int32_t)pad - 2, 0);
    free(verts);
    target_end(&t, "color");
    return 0;
}

static int s_draw_restart(int arg)
{
    (void)arg;
    V2C v[80];
    for (uint32_t b = 0; b < 8; b++)
        for (uint32_t i = 0; i < 10; i++) {
            const float x = -0.95f + (float)(i / 2) * 0.45f + (float)(b & 1) * 0.1f;
            const float y = -0.95f + (float)b * 0.24f + (float)(i & 1) * 0.2f;
            v[b * 10 + i] = (V2C){x, y, palette(b * 3 + i)};
        }
    uint16_t i16[4 * 11];
    uint32_t i32[4 * 11];
    for (uint32_t b = 0; b < 4; b++) {
        for (uint32_t i = 0; i < 10; i++) {
            i16[b * 11 + i] = (uint16_t)(b * 10 + i);
            i32[b * 11 + i] = (b + 4) * 10 + i;
        }
        i16[b * 11 + 10] = 0xffff;
        i32[b * 11 + 10] = 0xffffffffu;
    }
    Buf vb = buf_data(VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, v, sizeof(v));
    Buf ib16 = buf_data(VK_BUFFER_USAGE_INDEX_BUFFER_BIT, i16, sizeof(i16));
    Buf ib32 = buf_data(VK_BUFFER_USAGE_INDEX_BUFFER_BIT, i32, sizeof(i32));
    Target t = target_begin(VK_FORMAT_R8G8B8A8_UNORM, 128, 128);
    PipeDesc pd = pipe_defaults(t.rp, "vcol.vert", "vf.frag", 1);
    pipe_v2c(&pd);
    pd.topo = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP; pd.restart = true;
    vkCmdBindPipeline(t.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pd));
    bind_vb(t.cb, 0, &vb, 0);
    vkCmdBindIndexBuffer(t.cb, ib16.buf, 0, VK_INDEX_TYPE_UINT16);
    vkCmdDrawIndexed(t.cb, 44, 1, 0, 0, 0);
    vkCmdBindIndexBuffer(t.cb, ib32.buf, 0, VK_INDEX_TYPE_UINT32);
    vkCmdDrawIndexed(t.cb, 44, 1, 0, 0, 0);
    target_end(&t, "color");
    return 0;
}

typedef struct { float ox, oy; uint32_t c; } Inst;

static void inst_setup(PipeDesc *pd, Buf *vb, Buf *ib, Buf *instb)
{
    static const V2C tri[6] = {{-0.1f, -0.1f, 0xffffffffu}, {0.1f, -0.1f, 0xff808080u}, {0.0f, 0.12f, 0xff404040u},
                               {-0.12f, 0.1f, 0xff2080ffu}, {0.0f, -0.12f, 0xffff8020u}, {0.12f, 0.1f, 0xff20ff80u}};
    static const uint16_t idx[3] = {0, 1, 2};
    Inst in[16];
    for (int i = 0; i < 16; i++)
        in[i] = (Inst){-0.75f + (float)(i % 4) * 0.5f, -0.75f + (float)(i / 4) * 0.5f, palette((uint32_t)i)};
    *vb = buf_data(VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, tri, sizeof(tri));
    *ib = buf_data(VK_BUFFER_USAGE_INDEX_BUFFER_BIT, idx, sizeof(idx));
    *instb = buf_data(VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, in, sizeof(in));
    pd->nbind = 2;
    pd->bind[0] = (VkVertexInputBindingDescription){0, 12, VK_VERTEX_INPUT_RATE_VERTEX};
    pd->bind[1] = (VkVertexInputBindingDescription){1, 12, VK_VERTEX_INPUT_RATE_INSTANCE};
    pd->nattr = 3;
    pd->attr[0] = (VkVertexInputAttributeDescription){0, 0, VK_FORMAT_R32G32_SFLOAT, 0};
    pd->attr[1] = (VkVertexInputAttributeDescription){1, 1, VK_FORMAT_R8G8B8A8_UNORM, 8};
    pd->attr[2] = (VkVertexInputAttributeDescription){2, 1, VK_FORMAT_R32G32_SFLOAT, 0};
}

static int s_draw_instanced(int arg)
{
    (void)arg;
    Buf vb, ib, instb;
    Target t = target_begin(VK_FORMAT_R8G8B8A8_UNORM, 128, 128);
    PipeDesc pd = pipe_defaults(t.rp, "inst.vert", "vf.frag", 1);
    inst_setup(&pd, &vb, &ib, &instb);
    vkCmdBindPipeline(t.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pd));
    bind_vb(t.cb, 0, &vb, 0);
    bind_vb(t.cb, 1, &instb, 0);
    vkCmdBindIndexBuffer(t.cb, ib.buf, 0, VK_INDEX_TYPE_UINT16);
    vkCmdDraw(t.cb, 3, 10, 0, 3);
    vkCmdDrawIndexed(t.cb, 3, 3, 0, 3, 13);
    vkCmdDraw(t.cb, 3, 1, 3, 0);
    target_end(&t, "color");
    return 0;
}

static int s_draw_indirect(int arg)
{
    (void)arg;
    printf("CAP multiDrawIndirect=%d drawIndirectFirstInstance=%d\n", feats.multiDrawIndirect,
           feats.drawIndirectFirstInstance);
    const uint32_t fi = feats.drawIndirectFirstInstance ? 1 : 0;
    Buf vb, ib, instb;
    uint32_t args[4 + 12 + 10] = {
        0xdead, 0xdead, 0xdead, 0xdead,
        3, 2, 0, 0 * fi, 3, 3, 3, 2 * fi, 3, 1, 0, 5 * fi,
        3, 4, 0, 3, 6 * fi, 3, 2, 0, 0, 10 * fi};
    Buf indb = buf_data(VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT, args, sizeof(args));
    Target t = target_begin(VK_FORMAT_R8G8B8A8_UNORM, 128, 128);
    PipeDesc pd = pipe_defaults(t.rp, "inst.vert", "vf.frag", 1);
    inst_setup(&pd, &vb, &ib, &instb);
    vkCmdBindPipeline(t.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pd));
    bind_vb(t.cb, 0, &vb, 0);
    bind_vb(t.cb, 1, &instb, 0);
    vkCmdBindIndexBuffer(t.cb, ib.buf, 0, VK_INDEX_TYPE_UINT16);
    if (feats.multiDrawIndirect) {
        vkCmdDrawIndirect(t.cb, indb.buf, 16, 3, 16);
        vkCmdDrawIndexedIndirect(t.cb, indb.buf, 64, 2, 20);
    } else {
        for (int i = 0; i < 3; i++) vkCmdDrawIndirect(t.cb, indb.buf, 16 + 16 * i, 1, 16);
        for (int i = 0; i < 2; i++) vkCmdDrawIndexedIndirect(t.cb, indb.buf, 64 + 20 * i, 1, 20);
    }
    vkCmdDrawIndirect(t.cb, indb.buf, 16, 0, 16);
    target_end(&t, "color");
    return 0;
}

static int s_draw_topology(int arg)
{
    (void)arg;
    static V2C v[256];
    uint32_t first[7], n = 0;
    first[0] = n; /* points on pixel centres of a 64x64 cell */
    for (uint32_t i = 0; i < 64; i++)
        v[n++] = (V2C){-1.0f + (float)(2 * (3 + (i % 8) * 8) + 1) / 64.0f,
                       -1.0f + (float)(2 * (3 + (i / 8) * 8) + 1) / 64.0f, palette(i)};
    first[1] = n; /* line list: spokes */
    for (uint32_t i = 0; i < 16; i++) {
        static const float dx[16] = {1, 0.92f, 0.71f, 0.38f, 0, -0.38f, -0.71f, -0.92f, -1, -0.92f, -0.71f, -0.38f, 0, 0.38f, 0.71f, 0.92f};
        v[n++] = (V2C){0.0f, 0.0f, palette(i)};
        v[n++] = (V2C){0.95f * dx[i], 0.95f * dx[(i + 4) % 16], palette(i + 3)};
    }
    first[2] = n; /* line strip: zigzag */
    for (uint32_t i = 0; i < 12; i++)
        v[n++] = (V2C){-0.9f + (float)i * 0.16f, (i & 1) ? 0.8f : -0.7f + (float)i * 0.05f, palette(i)};
    first[3] = n; /* triangle strip */
    for (uint32_t i = 0; i < 12; i++)
        v[n++] = (V2C){-0.9f + (float)(i / 2) * 0.35f, (i & 1) ? 0.6f : -0.6f + (float)i * 0.03f, palette(i)};
    first[4] = n; /* triangle fan */
    v[n++] = (V2C){0.0f, 0.0f, 0xffffffffu};
    for (uint32_t i = 0; i < 10; i++) {
        static const float c[10][2] = {{0.9f, 0}, {0.73f, 0.53f}, {0.28f, 0.86f}, {-0.28f, 0.86f},
            {-0.73f, 0.53f}, {-0.9f, 0}, {-0.73f, -0.53f}, {-0.28f, -0.86f}, {0.28f, -0.86f}, {0.73f, -0.53f}};
        v[n++] = (V2C){c[i][0], c[i][1], palette(i)};
    }
    first[5] = n; /* cull: two CW, two CCW */
    static const V2C cull[12] = {
        {-0.9f, -0.9f, 0xff0000ffu}, {-0.1f, -0.9f, 0xff0000ffu}, {-0.5f, -0.1f, 0xff0000ffu},
        {0.1f, -0.9f, 0xff00ff00u}, {0.5f, -0.1f, 0xff00ff00u}, {0.9f, -0.9f, 0xff00ff00u},
        {-0.9f, 0.1f, 0xffff0000u}, {-0.5f, 0.9f, 0xffff0000u}, {-0.1f, 0.1f, 0xffff0000u},
        {0.1f, 0.1f, 0xffffffffu}, {0.9f, 0.1f, 0xffffffffu}, {0.5f, 0.9f, 0xffffffffu}};
    memcpy(v + n, cull, sizeof(cull));
    n += 12;
    first[6] = n;
    Buf vb = buf_data(VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, v, sizeof(V2C) * n);
    static const VkPrimitiveTopology topo[6] = {VK_PRIMITIVE_TOPOLOGY_POINT_LIST,
        VK_PRIMITIVE_TOPOLOGY_LINE_LIST, VK_PRIMITIVE_TOPOLOGY_LINE_STRIP,
        VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_FAN,
        VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
    Target t = target_begin(VK_FORMAT_R8G8B8A8_UNORM, 192, 128);
    bind_vb(t.cb, 0, &vb, 0);
    for (int i = 0; i < 6; i++) {
        PipeDesc pd = pipe_defaults(t.rp, "vcol.vert", "vf.frag", 1);
        pipe_v2c(&pd);
        pd.topo = topo[i];
        if (i == 5) { pd.cull = VK_CULL_MODE_BACK_BIT; pd.front = VK_FRONT_FACE_CLOCKWISE; }
        vkCmdBindPipeline(t.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pd));
        rect(t.cb, i % 3 * 64, i / 3 * 64, 64, 64);
        vkCmdDraw(t.cb, first[i + 1] - first[i], 1, first[i], 0);
    }
    target_end(&t, "color");
    return 0;
}

static int s_vtx_formats(int arg)
{
    (void)arg;
    static const struct { VkFormat f; uint32_t size; const char *vs; } vf[] = {
        {VK_FORMAT_R8_UNORM, 1, "vcol.vert"}, {VK_FORMAT_R8G8_UNORM, 2, "vcol.vert"},
        {VK_FORMAT_R8G8_SNORM, 2, "vcol.vert"}, {VK_FORMAT_R8G8B8_UNORM, 3, "vcol.vert"},
        {VK_FORMAT_R8G8B8A8_UNORM, 4, "vcol.vert"}, {VK_FORMAT_R8G8B8A8_SNORM, 4, "vcol.vert"},
        {VK_FORMAT_R8G8B8A8_USCALED, 4, "vcols.vert"}, {VK_FORMAT_R8G8B8A8_SSCALED, 4, "vcols.vert"},
        {VK_FORMAT_B8G8R8A8_UNORM, 4, "vcol.vert"}, {VK_FORMAT_R16_UNORM, 2, "vcol.vert"},
        {VK_FORMAT_R16G16_UNORM, 4, "vcol.vert"}, {VK_FORMAT_R16G16_SNORM, 4, "vcol.vert"},
        {VK_FORMAT_R16G16_USCALED, 4, "vcols.vert"}, {VK_FORMAT_R16G16B16A16_UNORM, 8, "vcol.vert"},
        {VK_FORMAT_R16G16B16A16_SNORM, 8, "vcol.vert"}, {VK_FORMAT_R16G16_SFLOAT, 4, "vcol.vert"},
        {VK_FORMAT_R16G16B16_SFLOAT, 6, "vcol.vert"}, {VK_FORMAT_R16G16B16A16_SFLOAT, 8, "vcol.vert"},
        {VK_FORMAT_R32_SFLOAT, 4, "vcol.vert"}, {VK_FORMAT_R32G32_SFLOAT, 8, "vcol.vert"},
        {VK_FORMAT_R32G32B32_SFLOAT, 12, "vcol.vert"}, {VK_FORMAT_R32G32B32A32_SFLOAT, 16, "vcol.vert"},
        {VK_FORMAT_A2B10G10R10_UNORM_PACK32, 4, "vcol.vert"}, {VK_FORMAT_A2R10G10B10_UNORM_PACK32, 4, "vcol.vert"},
        {VK_FORMAT_A2B10G10R10_SNORM_PACK32, 4, "vcol.vert"}, {VK_FORMAT_A2B10G10R10_USCALED_PACK32, 4, "vcols.vert"},
        {VK_FORMAT_B10G11R11_UFLOAT_PACK32, 4, "vcol.vert"},
        {VK_FORMAT_R8G8B8A8_UINT, 4, "vcolu.vert"}, {VK_FORMAT_R16G16_UINT, 4, "vcolu.vert"},
        {VK_FORMAT_R32_UINT, 4, "vcolu.vert"}, {VK_FORMAT_R32G32B32_UINT, 12, "vcolu.vert"},
        {VK_FORMAT_R32G32B32A32_UINT, 16, "vcolu.vert"}, {VK_FORMAT_A2B10G10R10_UINT_PACK32, 4, "vcolu.vert"},
        {VK_FORMAT_R8G8B8A8_SINT, 4, "vcoli.vert"}, {VK_FORMAT_R16G16_SINT, 4, "vcoli.vert"},
        {VK_FORMAT_R32_SINT, 4, "vcoli.vert"}};
    static const float pos[6][2] = {{-1, -1}, {1, -1}, {-1, 1}, {1, -1}, {1, 1}, {-1, 1}};
    Buf pb = buf_data(VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, pos, sizeof(pos));
    Target t = target_begin(VK_FORMAT_R8G8B8A8_UNORM, 128, 80);
    bind_vb(t.cb, 0, &pb, 0);
    for (unsigned i = 0; i < ARRAY_LEN(vf); i++) {
        const bool ok = (fmt_features(vf[i].f, true) & VK_FORMAT_FEATURE_VERTEX_BUFFER_BIT) != 0;
        printf("CAP vfmt=%d vertex=%d\n", (int)vf[i].f, ok);
        if (!ok) { skipped_parts++; continue; }
        const uint32_t stride = (vf[i].size + 3) & ~3u;
        uint8_t data[6 * 16];
        rng = 0x7f4a7c15u * (i + 1);
        for (int k = 0; k < 6; k++) fill_texels(vf[i].f, data + k * stride, vf[i].size);
        Buf cbuf = buf_data(VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, data, 6 * stride);
        PipeDesc pd = pipe_defaults(t.rp, vf[i].vs, "vc.frag", 1);
        pd.nbind = 2;
        pd.bind[0] = (VkVertexInputBindingDescription){0, 8, VK_VERTEX_INPUT_RATE_VERTEX};
        pd.bind[1] = (VkVertexInputBindingDescription){1, stride, VK_VERTEX_INPUT_RATE_VERTEX};
        pd.nattr = 2;
        pd.attr[0] = (VkVertexInputAttributeDescription){0, 0, VK_FORMAT_R32G32_SFLOAT, 0};
        pd.attr[1] = (VkVertexInputAttributeDescription){1, 1, vf[i].f, 0};
        vkCmdBindPipeline(t.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pd));
        bind_vb(t.cb, 1, &cbuf, 0);
        rect(t.cb, (int32_t)(i % 8 * 16), (int32_t)(i / 8 * 16), 16, 16);
        vkCmdDraw(t.cb, 6, 1, 0, 0);
    }
    target_end(&t, "color");
    return 0;
}

/* ------------------------------------------------------------------ */
/* 6. MRT, clears, copies, blits. */

static int s_mrt4(int arg)
{
    (void)arg;
    static const VkFormat f[4] = {VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R16G16B16A16_SFLOAT,
                                  VK_FORMAT_R32_SFLOAT, VK_FORMAT_R8G8_UNORM};
    printf("CAP independentBlend=%d\n", feats.independentBlend);
    bool blend_ok[4];
    for (int i = 0; i < 4; i++) {
        if (!fmt_has(f[i], VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT, "rt")) return 3;
        blend_ok[i] = fmt_has(f[i], VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT, "blend");
    }
    Img rt[4];
    VkImageView v[4];
    RpDesc r = {.ncolor = 4};
    for (int i = 0; i < 4; i++) {
        rt[i] = img_new(f[i], 128, 128, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_RT);
        v[i] = rt[i].view;
        r.color[i] = f[i];
    }
    VkRenderPass rp = rp_new(&r);
    VkFramebuffer fb = fb_new(rp, 4, v, 128, 128);
    PipeDesc pa = pipe_defaults(rp, "fstri.vert", "mrt4.frag", 4);
    PipeDesc pb = pa;
    if (feats.independentBlend) {
        blend_set(&pb.blend[0], VK_BLEND_FACTOR_SRC_ALPHA, VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
                  VK_BLEND_OP_ADD, VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_ZERO, VK_BLEND_OP_ADD);
        if (blend_ok[1])
            blend_set(&pb.blend[1], VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_ONE, VK_BLEND_OP_ADD,
                      VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_ONE, VK_BLEND_OP_ADD);
        pb.blend[2].colorWriteMask = 0x1;
        if (blend_ok[3])
            blend_set(&pb.blend[3], VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_ONE, VK_BLEND_OP_MAX,
                      VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_ONE, VK_BLEND_OP_MAX);
    } else {
        for (int i = 0; i < 4; i++) pb.blend[i].colorWriteMask = 0x5;
    }
    VkClearValue cv[4] = {{.color = {{0, 0, 0, 1}}}, {.color = {{0.5f, 0.25f, 0, 1}}},
                          {.color = {{-2, 0, 0, 0}}}, {.color = {{0, 1, 0, 0}}}};
    VkCommandBuffer cb = cb_begin();
    rp_begin(cb, rp, fb, 128, 128, 4, cv);
    rect(cb, 0, 0, 128, 128);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pa));
    float pc[16] = {0};
    push(cb, pc);
    vkCmdDraw(cb, 3, 1, 0, 0);
    rect(cb, 0, 0, 64, 128);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pb));
    pc[0] = 7; pc[1] = 3;
    push(cb, pc);
    vkCmdDraw(cb, 3, 1, 0, 0);
    vkCmdEndRenderPass(cb);
    cb_submit(cb);
    for (int i = 0; i < 4; i++) {
        char tag[16];
        snprintf(tag, sizeof(tag), "rt%d", i);
        dump_img(tag, &rt[i], VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    }
    return 0;
}

static int s_mrt8(int arg)
{
    (void)arg;
    printf("CAP maxColorAttachments=%u independentBlend=%d\n", props.limits.maxColorAttachments,
           feats.independentBlend);
    if (props.limits.maxColorAttachments < 8) return 3;
    Img rt[8];
    VkImageView v[8];
    RpDesc r = {.ncolor = 8};
    VkClearValue cv[8];
    for (int i = 0; i < 8; i++) {
        rt[i] = img_new(VK_FORMAT_R8G8B8A8_UNORM, 64, 64, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_RT);
        v[i] = rt[i].view;
        r.color[i] = VK_FORMAT_R8G8B8A8_UNORM;
        cv[i] = (VkClearValue){.color = {{(float)i / 8.0f, 0, 1.0f - (float)i / 8.0f, 1}}};
    }
    VkRenderPass rp = rp_new(&r);
    VkFramebuffer fb = fb_new(rp, 8, v, 64, 64);
    PipeDesc pa = pipe_defaults(rp, "fstri.vert", "mrt8.frag", 8);
    PipeDesc pb = pa;
    for (int i = 0; i < 8; i++) {
        if (!feats.independentBlend) { pb.blend[i].colorWriteMask = 0x3; continue; }
        if (i & 1)
            blend_set(&pb.blend[i], VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_ONE, VK_BLEND_OP_ADD,
                      VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_ZERO, VK_BLEND_OP_ADD);
        else
            pb.blend[i].colorWriteMask = (VkColorComponentFlags)(1u << (i / 2));
    }
    VkCommandBuffer cb = cb_begin();
    rp_begin(cb, rp, fb, 64, 64, 8, cv);
    rect(cb, 0, 16, 64, 48);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pa));
    float pc[16] = {0};
    push(cb, pc);
    vkCmdDraw(cb, 3, 1, 0, 0);
    rect(cb, 32, 0, 32, 64);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pb));
    pc[0] = 5; pc[1] = 9;
    push(cb, pc);
    vkCmdDraw(cb, 3, 1, 0, 0);
    vkCmdEndRenderPass(cb);
    cb_submit(cb);
    for (int i = 0; i < 8; i++) {
        char tag[16];
        snprintf(tag, sizeof(tag), "rt%d", i);
        dump_img(tag, &rt[i], VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    }
    return 0;
}

static bool fmt_is_uint(VkFormat f)
{
    return f == VK_FORMAT_R8_UINT || f == VK_FORMAT_R32G32B32A32_UINT || f == VK_FORMAT_R8G8B8A8_UINT ||
           f == VK_FORMAT_R32_UINT;
}

static const VkFormat CLEAR_FMTS[] = {VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R8G8B8A8_SRGB,
    VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_R16G16B16A16_SFLOAT, VK_FORMAT_R32G32B32A32_SFLOAT,
    VK_FORMAT_A2B10G10R10_UNORM_PACK32, VK_FORMAT_B10G11R11_UFLOAT_PACK32,
    VK_FORMAT_R5G6B5_UNORM_PACK16, VK_FORMAT_R8_UNORM, VK_FORMAT_R32_SFLOAT, VK_FORMAT_R8_UINT,
    VK_FORMAT_R32G32B32A32_UINT};

static VkClearColorValue clear_value(VkFormat f, int k)
{
    static const float fv[5][4] = {{0.25f, 0.5f, 0.75f, 0.625f}, {0, 0, 0, 0}, {1, 1, 1, 1},
                                   {0, 0, 0, 1}, {1, 0, 1, 0.5f}};
    static const uint32_t uv[5][4] = {{200, 17, 3, 255}, {0, 0, 0, 0}, {255, 255, 255, 255},
                                      {1, 2, 3, 4}, {0x12345678u, 0xffffffffu, 7, 0x80000000u}};
    VkClearColorValue v;
    if (fmt_is_uint(f)) memcpy(v.uint32, uv[k], 16);
    else memcpy(v.float32, fv[k], 16);
    return v;
}

static int s_clear_rp(int arg)
{
    (void)arg;
    static const V2C tri[3] = {{-0.3f, -0.3f, 0xff00ff00u}, {0.4f, -0.2f, 0xff00ff00u}, {0.0f, 0.5f, 0xff00ff00u}};
    Buf vb = buf_data(VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, tri, sizeof(tri));
    for (unsigned fi = 0; fi < ARRAY_LEN(CLEAR_FMTS); fi++) {
        const VkFormat f = CLEAR_FMTS[fi];
        if (!fmt_has(f, VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT, "rt")) { skipped_parts++; continue; }
        RpDesc r = {.ncolor = 1, .color = {f}};
        VkRenderPass rp = rp_new(&r);
        PipeDesc pd = pipe_defaults(rp, "vcol.vert", "vf.frag", 1);
        pipe_v2c(&pd);
        VkPipeline p = fmt_is_uint(f) ? VK_NULL_HANDLE : pipe_new(&pd);
        for (int k = 0; k < 5; k++) {
            Img im = img_new(f, 64, 64, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_RT);
            VkFramebuffer fb = fb_new(rp, 1, &im.view, 64, 64);
            VkClearValue cv = {.color = clear_value(f, k)};
            VkCommandBuffer cb = cb_begin();
            rp_begin(cb, rp, fb, 64, 64, 1, &cv);
            if (p) {
                rect(cb, 0, 0, 64, 64);
                vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, p);
                bind_vb(cb, 0, &vb, 0);
                vkCmdDraw(cb, 3, 1, 0, 0);
            }
            vkCmdEndRenderPass(cb);
            cb_submit(cb);
            char tag[48];
            snprintf(tag, sizeof(tag), "%s_cv%d", fmt_info(f)->name, k);
            dump_img(tag, &im, VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        }
    }
    return 0;
}

static int s_clear_att(int arg)
{
    (void)arg;
    VkFormat df = VK_FORMAT_D32_SFLOAT_S8_UINT;
    if (!ds_supported(df)) df = VK_FORMAT_D24_UNORM_S8_UINT;
    if (!ds_supported(df)) return 3;
    Img c = img_new(VK_FORMAT_R8G8B8A8_UNORM, 128, 128, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_RT);
    Img z = img_new(df, 128, 128, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_DS);
    RpDesc r = {.ncolor = 1, .color = {VK_FORMAT_R8G8B8A8_UNORM}, .depth = df};
    VkRenderPass rp = rp_new(&r);
    VkImageView v[2] = {c.view, z.view};
    VkFramebuffer fb = fb_new(rp, 2, v, 128, 128);
    PipeDesc pb = pipe_defaults(rp, "fstri.vert", "bg.frag", 1);
    PipeDesc py = pipe_defaults(rp, "fstri.vert", "pcol.frag", 1);
    py.depth_test = true;
    PipeDesc ps = pipe_defaults(rp, "fstri.vert", "pcol.frag", 1);
    ps.stencil = true;
    ps.st = (VkStencilOpState){.failOp = VK_STENCIL_OP_KEEP, .passOp = VK_STENCIL_OP_KEEP,
        .depthFailOp = VK_STENCIL_OP_KEEP, .compareOp = VK_COMPARE_OP_EQUAL, .compareMask = 0xff};
    VkClearValue cv[2] = {{.color = {{0, 0, 0, 1}}}, {.depthStencil = {1.0f, 0}}};
    VkCommandBuffer cb = cb_begin();
    rp_begin(cb, rp, fb, 128, 128, 2, cv);
    rect(cb, 0, 0, 128, 128);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pb));
    vkCmdDraw(cb, 3, 1, 0, 0);
    VkClearAttachment ca[2] = {
        {VK_IMAGE_ASPECT_COLOR_BIT, 0, {.color = {{0.75f, 0.25f, 0.5f, 1}}}},
        {VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT, 0, {.depthStencil = {0.25f, 7}}}};
    VkClearRect cr[3] = {{{{10, 10}, {50, 40}}, 0, 1}, {{{70, 60}, {40, 50}}, 0, 1},
                         {{{20, 70}, {60, 40}}, 0, 1}};
    vkCmdClearAttachments(cb, 1, &ca[0], 2, cr);
    vkCmdClearAttachments(cb, 1, &ca[1], 1, &cr[2]);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&py));
    push_color(cb, 1, 1, 0, 1, 0.5f);
    vkCmdDraw(cb, 3, 1, 0, 0);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&ps));
    vkCmdSetStencilReference(cb, VK_STENCIL_FACE_FRONT_AND_BACK, 7);
    rect(cb, 0, 0, 64, 128);
    push_color(cb, 0, 1, 1, 1, 0.0f);
    vkCmdDraw(cb, 3, 1, 0, 0);
    vkCmdEndRenderPass(cb);
    cb_submit(cb);
    dump_img("color", &c, VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    dump_all_aspects("ds", &z, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    return 0;
}

static int s_clear_img(int arg)
{
    (void)arg;
    static const VkFormat f[6] = {VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R16G16B16A16_SFLOAT,
        VK_FORMAT_R32G32B32A32_SFLOAT, VK_FORMAT_B10G11R11_UFLOAT_PACK32, VK_FORMAT_R8_UINT,
        VK_FORMAT_R32G32B32A32_UINT};
    for (int i = 0; i < 6; i++) {
        Img im = img_new(f[i], 64, 64, 4, 2, VK_SAMPLE_COUNT_1_BIT, U_XFER);
        const VkImageLayout dst = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        VkClearColorValue a = clear_value(f[i], 0), b = clear_value(f[i], 4), c = clear_value(f[i], 3);
        VkImageSubresourceRange all = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 4, 0, 2};
        VkImageSubresourceRange r1 = {VK_IMAGE_ASPECT_COLOR_BIT, 1, 1, 1, 1};
        VkImageSubresourceRange r2 = {VK_IMAGE_ASPECT_COLOR_BIT, 2, 2, 0, 2};
        VkCommandBuffer cb = cb_begin();
        barrier(cb, &im, VK_IMAGE_LAYOUT_UNDEFINED, dst);
        vkCmdClearColorImage(cb, im.img, dst, &a, 1, &all);
        mem_barrier(cb);
        vkCmdClearColorImage(cb, im.img, dst, &b, 1, &r1);
        vkCmdClearColorImage(cb, im.img, dst, &c, 1, &r2);
        cb_submit(cb);
        for (uint32_t m = 0; m < 4; m++)
            for (uint32_t l = 0; l < 2; l++) {
                char tag[48];
                snprintf(tag, sizeof(tag), "%s_m%u_l%u", fmt_info(f[i])->name, m, l);
                dump_img(tag, &im, VK_IMAGE_ASPECT_COLOR_BIT, m, l, dst);
            }
    }
    return 0;
}

static int s_clear_ds(int arg)
{
    (void)arg;
    for (unsigned i = 0; i < ARRAY_LEN(DEPTH_FMTS); i++) {
        const VkFormat f = DEPTH_FMTS[i];
        if (!ds_supported(f)) { skipped_parts++; continue; }
        Img im = img_new(f, 64, 64, 2, 1, VK_SAMPLE_COUNT_1_BIT, U_DS | VK_IMAGE_USAGE_TRANSFER_DST_BIT);
        const VkImageLayout dst = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        VkClearDepthStencilValue a = {0.5f, 3}, b = {0.125f, 200};
        VkImageSubresourceRange all = {im.aspect, 0, 2, 0, 1}, m1 = {im.aspect, 1, 1, 0, 1};
        VkCommandBuffer cb = cb_begin();
        barrier(cb, &im, VK_IMAGE_LAYOUT_UNDEFINED, dst);
        vkCmdClearDepthStencilImage(cb, im.img, dst, &a, 1, &all);
        mem_barrier(cb);
        vkCmdClearDepthStencilImage(cb, im.img, dst, &b, 1, &m1);
        cb_submit(cb);
        for (uint32_t m = 0; m < 2; m++) {
            char tag[48];
            if (im.aspect & VK_IMAGE_ASPECT_DEPTH_BIT) {
                snprintf(tag, sizeof(tag), "%s_m%u_depth", fmt_info(f)->name, m);
                dump_img(tag, &im, VK_IMAGE_ASPECT_DEPTH_BIT, m, 0, dst);
            }
            if (im.aspect & VK_IMAGE_ASPECT_STENCIL_BIT) {
                snprintf(tag, sizeof(tag), "%s_m%u_stencil", fmt_info(f)->name, m);
                dump_img(tag, &im, VK_IMAGE_ASPECT_STENCIL_BIT, m, 0, dst);
            }
        }
    }
    return 0;
}

static int s_copy_img(int arg)
{
    (void)arg;
    const VkImageLayout src = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, dst = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    Img a = img_new(VK_FORMAT_R8G8B8A8_UNORM, 64, 64, 3, 2, VK_SAMPLE_COUNT_1_BIT, U_XFER);
    /* Upload with row padding: rowLength 80, imageHeight 70, offset 256. */
    Buf st = buf_new(256 + 80 * 70 * 4 * 2, 0);
    rng = 0xc0ffee11u;
    fill_texels(VK_FORMAT_R8G8B8A8_UNORM, st.map, (size_t)st.size);
    VkBufferImageCopy up[2] = {
        {.bufferOffset = 256, .bufferRowLength = 80, .bufferImageHeight = 70,
         .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {64, 64, 1}},
        {.bufferOffset = 256 + 80 * 70 * 4, .bufferRowLength = 40, .bufferImageHeight = 0,
         .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 1, 1, 1}, .imageExtent = {32, 32, 1}}};
    Img b = img_new(VK_FORMAT_R8G8B8A8_UNORM, 64, 64, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_XFER);
    Img c = img_new(VK_FORMAT_R32_UINT, 64, 64, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_XFER);
    VkCommandBuffer cb = cb_begin();
    barrier(cb, &a, VK_IMAGE_LAYOUT_UNDEFINED, dst);
    vkCmdCopyBufferToImage(cb, st.buf, a.img, dst, 2, up);
    barrier(cb, &a, dst, src);
    barrier(cb, &b, VK_IMAGE_LAYOUT_UNDEFINED, dst);
    barrier(cb, &c, VK_IMAGE_LAYOUT_UNDEFINED, dst);
    VkClearColorValue black = {{0, 0, 0, 1}};
    VkImageSubresourceRange one = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    vkCmdClearColorImage(cb, b.img, dst, &black, 1, &one);
    mem_barrier(cb);
    VkImageCopy cp[2] = {
        {.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .srcOffset = {5, 7, 0},
         .dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .dstOffset = {20, 3, 0},
         .extent = {33, 17, 1}},
        {.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 1, 1, 1}, .srcOffset = {0, 0, 0},
         .dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .dstOffset = {0, 40, 0},
         .extent = {32, 24, 1}}};
    vkCmdCopyImage(cb, a.img, src, b.img, dst, 2, cp);
    VkImageCopy whole = {.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                         .dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .extent = {64, 64, 1}};
    vkCmdCopyImage(cb, a.img, src, c.img, dst, 1, &whole);
    cb_submit(cb);
    dump_img("a_m0_l0", &a, VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, src);
    dump_img("a_m1_l1", &a, VK_IMAGE_ASPECT_COLOR_BIT, 1, 1, src);
    dump_img("b", &b, VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, dst);
    dump_img("c_r32ui", &c, VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, dst);

    /* Image to buffer with padding. */
    Buf rb = buf_new(100 + 70 * 64 * 4, 0);
    memset(rb.map, 0xcd, (size_t)rb.size);
    cb = cb_begin();
    VkBufferImageCopy down = {.bufferOffset = 100, .bufferRowLength = 70,
        .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {64, 64, 1}};
    vkCmdCopyImageToBuffer(cb, a.img, src, rb.buf, 1, &down);
    mem_barrier(cb);
    cb_submit(cb);
    write_result("a_to_padded_buffer", (uint32_t)rb.size, 1, "BUF", 1, rb.map, (size_t)rb.size);

    /* BC1 block copies. */
    if (fmt_has(VK_FORMAT_BC1_RGBA_UNORM_BLOCK, VK_FORMAT_FEATURE_TRANSFER_SRC_BIT |
                                                    VK_FORMAT_FEATURE_TRANSFER_DST_BIT, "bc1_xfer")) {
        Img d1 = img_new(VK_FORMAT_BC1_RGBA_UNORM_BLOCK, 64, 64, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_XFER);
        Img d2 = img_new(VK_FORMAT_BC1_RGBA_UNORM_BLOCK, 64, 64, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_XFER);
        Img e = img_new(VK_FORMAT_R32G32_UINT, 16, 16, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_XFER);
        static uint8_t d[16 * 16 * 8];
        rng = 0xbc1bc1bcu;
        fill_texels(VK_FORMAT_BC1_RGBA_UNORM_BLOCK, d, sizeof(d));
        img_upload(&d1, VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, d, src);
        memset(d, 0, sizeof(d));
        img_upload(&d2, VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, d, dst);
        cb = cb_begin();
        barrier(cb, &e, VK_IMAGE_LAYOUT_UNDEFINED, dst);
        VkImageCopy bc = {.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .srcOffset = {8, 4, 0},
                          .dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .dstOffset = {32, 16, 0},
                          .extent = {16, 24, 1}};
        vkCmdCopyImage(cb, d1.img, src, d2.img, dst, 1, &bc);
        VkImageCopy bc2 = {.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                           .dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .extent = {64, 64, 1}};
        vkCmdCopyImage(cb, d1.img, src, e.img, dst, 1, &bc2);
        cb_submit(cb);
        dump_img("bc1_region", &d2, VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, dst);
        dump_img("bc1_as_rg32ui", &e, VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, dst);
    } else {
        skipped_parts++;
    }
    return 0;
}

static int s_copy_buf(int arg)
{
    (void)arg;
    Buf a = buf_new(4096, 0), b = buf_new(1 << 20, 0);
    rng = 0xb0ffe7u;
    fill_texels(VK_FORMAT_R8G8B8A8_UNORM, a.map, 4096);
    memset(b.map, 0xab, 1 << 20);
    uint8_t upd[64];
    for (int i = 0; i < 64; i++) upd[i] = (uint8_t)(i * 7 + 1);
    VkCommandBuffer cb = cb_begin();
    vkCmdFillBuffer(cb, a.buf, 64, 256, 0x11223344u);
    vkCmdFillBuffer(cb, b.buf, 4096, (1 << 20) - 8192, 0xcafef00du);
    vkCmdUpdateBuffer(cb, a.buf, 512, 64, upd);
    mem_barrier(cb);
    VkBufferCopy r[3] = {{0, 1024, 128}, {512, 2052, 64}, {100, 3001, 333}};
    vkCmdCopyBuffer(cb, a.buf, b.buf, 3, r);
    VkBufferCopy big = {4096, 600000, 200000};
    mem_barrier(cb);
    vkCmdCopyBuffer(cb, b.buf, b.buf, 1, &big);
    mem_barrier(cb);
    cb_submit(cb);
    write_result("a", 4096, 1, "BUF", 1, a.map, 4096);
    write_result("b", 1 << 20, 1, "BUF", 1, b.map, 1 << 20);
    return 0;
}

static int s_blit(int arg)
{
    (void)arg;
    const VkImageLayout src = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, dst = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    if (!fmt_has(VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_FEATURE_BLIT_SRC_BIT | VK_FORMAT_FEATURE_BLIT_DST_BIT, "blit"))
        return 3;
    Img s = img_new(VK_FORMAT_R8G8B8A8_UNORM, 64, 64, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_XFER | VK_IMAGE_USAGE_SAMPLED_BIT);
    static uint8_t d[64 * 64 * 4];
    for (uint32_t y = 0; y < 64; y++)
        for (uint32_t x = 0; x < 64; x++) {
            uint8_t *p = d + 4 * (y * 64 + x);
            p[0] = (uint8_t)(x * 4); p[1] = (uint8_t)(y * 4);
            p[2] = ((x / 8 + y / 8) & 1) ? 230 : 20; p[3] = (uint8_t)(255 - x * 2);
        }
    img_upload(&s, VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, d, src);
    static const struct { VkFormat f; uint32_t w, h; VkFilter filt; int32_t sx0, sy0, sx1, sy1; const char *tag; } b[5] = {
        {VK_FORMAT_R8G8B8A8_UNORM, 128, 128, VK_FILTER_LINEAR, 0, 0, 64, 64, "up_linear"},
        {VK_FORMAT_R8G8B8A8_UNORM, 37, 23, VK_FILTER_NEAREST, 0, 0, 64, 64, "down_nearest"},
        {VK_FORMAT_R8G8B8A8_UNORM, 64, 64, VK_FILTER_NEAREST, 64, 0, 0, 64, "flip_x"},
        {VK_FORMAT_R16G16B16A16_SFLOAT, 64, 64, VK_FILTER_NEAREST, 0, 0, 64, 64, "to_rgba16f"},
        {VK_FORMAT_R8G8B8A8_SRGB, 32, 32, VK_FILTER_LINEAR, 0, 0, 64, 64, "to_srgb_half"}};
    for (int i = 0; i < 5; i++) {
        if (!fmt_has(b[i].f, VK_FORMAT_FEATURE_BLIT_DST_BIT, "blit_dst")) { skipped_parts++; continue; }
        Img o = img_new(b[i].f, b[i].w, b[i].h, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_XFER);
        VkCommandBuffer cb = cb_begin();
        barrier(cb, &o, VK_IMAGE_LAYOUT_UNDEFINED, dst);
        VkImageBlit r = {.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                         .srcOffsets = {{b[i].sx0, b[i].sy0, 0}, {b[i].sx1, b[i].sy1, 1}},
                         .dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                         .dstOffsets = {{0, 0, 0}, {(int32_t)b[i].w, (int32_t)b[i].h, 1}}};
        vkCmdBlitImage(cb, s.img, src, o.img, dst, 1, &r, b[i].filt);
        cb_submit(cb);
        dump_img(b[i].tag, &o, VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, dst);
    }
    return 0;
}

static int s_mipgen(int arg)
{
    (void)arg;
    const VkImageLayout src = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, dst = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    Img im = img_new(VK_FORMAT_R8G8B8A8_UNORM, 128, 128, 8, 1, VK_SAMPLE_COUNT_1_BIT, U_XFER);
    static uint8_t d[128 * 128 * 4];
    for (uint32_t y = 0; y < 128; y++)
        for (uint32_t x = 0; x < 128; x++) {
            uint8_t *p = d + 4 * (y * 128 + x);
            p[0] = (uint8_t)(x * 2); p[1] = (uint8_t)(y * 2);
            p[2] = ((x ^ y) & 4) ? 255 : 0; p[3] = (uint8_t)(x + y);
        }
    img_upload(&im, VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, d, src);
    VkCommandBuffer cb = cb_begin();
    for (uint32_t m = 1; m < 8; m++) {
        barrier_sub(cb, &im, VK_IMAGE_ASPECT_COLOR_BIT, m, 1, 0, 1, VK_IMAGE_LAYOUT_UNDEFINED, dst);
        VkImageBlit r = {.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, m - 1, 0, 1},
                         .srcOffsets = {{0, 0, 0}, {(int32_t)mipdim(128, m - 1), (int32_t)mipdim(128, m - 1), 1}},
                         .dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, m, 0, 1},
                         .dstOffsets = {{0, 0, 0}, {(int32_t)mipdim(128, m), (int32_t)mipdim(128, m), 1}}};
        vkCmdBlitImage(cb, im.img, src, im.img, dst, 1, &r, VK_FILTER_LINEAR);
        barrier_sub(cb, &im, VK_IMAGE_ASPECT_COLOR_BIT, m, 1, 0, 1, dst, src);
    }
    cb_submit(cb);
    for (uint32_t m = 0; m < 8; m++) {
        char tag[16];
        snprintf(tag, sizeof(tag), "m%u", m);
        dump_img(tag, &im, VK_IMAGE_ASPECT_COLOR_BIT, m, 0, src);
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* Bisection probes: one feature at a time on a 64x64 RGBA8 target. */

enum {
    DBG_DEPTH_ATT = 1, DBG_DEPTH_TEST = 2, DBG_DRAW = 4, DBG_INDEXED = 8, DBG_VOFF = 16,
    DBG_IOFF = 32, DBG_BIGCOUNT = 64, DBG_V3 = 128,
};

static int s_dbg(int arg)
{
    const VkFormat df = (arg & DBG_DEPTH_ATT) ? VK_FORMAT_D32_SFLOAT : VK_FORMAT_UNDEFINED;
    Img c = img_new(VK_FORMAT_R8G8B8A8_UNORM, 64, 64, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_RT);
    Img z = {0};
    RpDesc r = {.ncolor = 1, .color = {VK_FORMAT_R8G8B8A8_UNORM}, .depth = df};
    VkRenderPass rp = rp_new(&r);
    VkImageView v[2] = {c.view};
    if (df) {
        z = img_new(df, 64, 64, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_DS);
        v[1] = z.view;
    }
    VkFramebuffer fb = fb_new(rp, df ? 2 : 1, v, 64, 64);
    const uint32_t pad = (arg & DBG_VOFF) ? 998 : 0;
    const char *nq_env = getenv("QUASAR_DBG_QUADS");
    const uint32_t nquads = nq_env ? (uint32_t)(atoi(nq_env) > 16 ? 16 : atoi(nq_env)) : (arg & DBG_BIGCOUNT) ? 16 : 1;
    V3C *vs = calloc(pad + nquads * 4, sizeof(V3C));
    uint16_t idx[2 + 16 * 6];
    for (uint32_t q = 0; q < nquads; q++) {
        const float x0 = -0.9f + (float)(q % 4) * 0.45f, y0 = -0.9f + (float)(q / 4) * 0.45f;
        V3C *o = vs + pad + q * 4;
        o[0] = (V3C){x0, y0, 0.5f, palette(q)};
        o[1] = (V3C){x0 + 0.4f, y0, 0.5f, palette(q)};
        o[2] = (V3C){x0, y0 + 0.4f, 0.5f, palette(q)};
        o[3] = (V3C){x0 + 0.4f, y0 + 0.4f, 0.5f, palette(q)};
        static const uint16_t k[6] = {0, 1, 2, 1, 3, 2};
        for (int j = 0; j < 6; j++) idx[2 + q * 6 + j] = (uint16_t)(q * 4 + k[j]);
    }
    /* non-indexed draws need the vertices expanded */
    V3C *flat = calloc(nquads * 6, sizeof(V3C));
    for (uint32_t i = 0; i < nquads * 6; i++) flat[i] = vs[pad + idx[2 + i]];
    Buf vb = (arg & DBG_INDEXED) ? buf_data(VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, vs, (pad + nquads * 4) * sizeof(V3C))
                                 : buf_data(VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, flat, nquads * 6 * sizeof(V3C));
    Buf ib = buf_data(VK_BUFFER_USAGE_INDEX_BUFFER_BIT, idx, sizeof(idx));
    PipeDesc pd = pipe_defaults(rp, "vcol.vert", "vf.frag", 1);
    if (arg & DBG_V3) pipe_v3c(&pd);
    else {
        pipe_v3c(&pd);
        pd.attr[0].format = VK_FORMAT_R32G32_SFLOAT;
    }
    pd.depth_test = pd.depth_write = (arg & DBG_DEPTH_TEST) != 0;
    VkClearValue cv[2] = {{.color = {{0.25f, 0.5f, 0.75f, 1.0f}}}, {.depthStencil = {1.0f, 0}}};
    VkCommandBuffer cb = cb_begin();
    rp_begin(cb, rp, fb, 64, 64, df ? 2 : 1, cv);
    rect(cb, 0, 0, 64, 64);
    if (arg & DBG_DRAW) {
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pd));
        bind_vb(cb, 0, &vb, 0);
        if (arg & DBG_INDEXED) {
            vkCmdBindIndexBuffer(cb, ib.buf, (arg & DBG_IOFF) ? 4 : 0, VK_INDEX_TYPE_UINT16);
            vkCmdDrawIndexed(cb, nquads * 6, 1, (arg & DBG_IOFF) ? 0 : 2, (int32_t)pad, 0);
        } else {
            vkCmdDraw(cb, nquads * 6, 1, 0, 0);
        }
    }
    vkCmdEndRenderPass(cb);
    cb_submit(cb);
    dump_img("color", &c, VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    if (df) dump_all_aspects("ds", &z, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    return 0;
}

/* Every core format's optimal/linear/buffer features, one line each ("caps" scene). */
static int s_caps(int arg)
{
    (void)arg;
    for (int f = 1; f <= 184; f++) {
        VkFormatProperties fp;
        vkGetPhysicalDeviceFormatProperties(phys, (VkFormat)f, &fp);
        printf("FMT %3d opt=%08x lin=%08x buf=%08x\n", f, fp.optimalTilingFeatures,
               fp.linearTilingFeatures, fp.bufferFeatures);
    }
    printf("LIMITS maxImageDimension2D=%u maxSamplerAnisotropy=%.1f framebufferColorSampleCounts=0x%x "
           "framebufferDepthSampleCounts=0x%x sampledImageColorSampleCounts=0x%x maxColorAttachments=%u\n",
           props.limits.maxImageDimension2D, props.limits.maxSamplerAnisotropy,
           props.limits.framebufferColorSampleCounts, props.limits.framebufferDepthSampleCounts,
           props.limits.sampledImageColorSampleCounts, props.limits.maxColorAttachments);
    return 0;
}

/* One blended draw over bg.frag: "blend<S>_<D>" with VkBlendFactor numbers,
 * op ADD for colour and alpha, 64x64 RGBA8 (or env QUASAR_BLEND_FMT=16 for RGBA16F). */
static int s_blend1(int arg)
{
    const VkFormat f = getenv("QUASAR_BLEND_FMT") ? VK_FORMAT_R16G16B16A16_SFLOAT : VK_FORMAT_R8G8B8A8_UNORM;
    Target t = target_begin(f, 64, 64);
    PipeDesc pb = pipe_defaults(t.rp, "fstri.vert", "bg.frag", 1);
    vkCmdBindPipeline(t.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pb));
    vkCmdDraw(t.cb, 3, 1, 0, 0);
    PipeDesc pd = pipe_defaults(t.rp, "fstri.vert", (arg >> 8) >= 15 || (arg & 255) >= 15 ? "dual.frag" : "src.frag", 1);
    blend_set(&pd.blend[0], (VkBlendFactor)(arg >> 8), (VkBlendFactor)(arg & 255), VK_BLEND_OP_ADD,
              (VkBlendFactor)(arg >> 8), (VkBlendFactor)(arg & 255), VK_BLEND_OP_ADD);
    vkCmdBindPipeline(t.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pd));
    vkCmdDraw(t.cb, 3, 1, 0, 0);
    target_end(&t, "color");
    return 0;
}

/* Alpha path probe: upload RGBA8 texels with alpha = x*4, then read them back
 * (a) through vkCmdCopyImageToBuffer and (b) raw, through a buffer aliased
 * onto the image memory (tiling moves whole texels, so byte 3 of each texel
 * is still its alpha).  arg bit 0: add COLOR_ATTACHMENT usage (DCC-eligible). */
static int s_dbg_alpha(int arg)
{
    VkImageUsageFlags usage = U_XFER | VK_IMAGE_USAGE_SAMPLED_BIT;
    if (arg & 1) usage |= VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    VkImageCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D,
        .format = VK_FORMAT_R8G8B8A8_UNORM, .extent = {64, 64, 1}, .mipLevels = 1, .arrayLayers = 1,
        .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = VK_IMAGE_TILING_OPTIMAL, .usage = usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE, .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED};
    Img im = {.fmt = VK_FORMAT_R8G8B8A8_UNORM, .w = 64, .h = 64, .d = 1, .mips = 1, .layers = 1,
              .samples = VK_SAMPLE_COUNT_1_BIT, .aspect = VK_IMAGE_ASPECT_COLOR_BIT};
    VkMemoryRequirements req;
    VKC(vkCreateImage(dev, &ci, NULL, &im.img));
    vkGetImageMemoryRequirements(dev, im.img, &req);
    im.mem = mem_alloc(req, 0, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    VKC(vkBindImageMemory(dev, im.img, im.mem, 0));
    VkBufferCreateInfo bci = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = 64 * 64 * 4,
        .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT, .sharingMode = VK_SHARING_MODE_EXCLUSIVE};
    VkBuffer alias;
    VKC(vkCreateBuffer(dev, &bci, NULL, &alias));
    VKC(vkBindBufferMemory(dev, alias, im.mem, 0));
    static uint8_t d[64 * 64 * 4];
    for (uint32_t i = 0; i < 64 * 64; i++) {
        d[4 * i + 0] = (uint8_t)i; d[4 * i + 1] = (uint8_t)(i >> 4);
        d[4 * i + 2] = 0x5a; d[4 * i + 3] = (uint8_t)((i % 64) * 4);
    }
    img_upload(&im, VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, d, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    dump_img("copy", &im, VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    Buf rb = buf_new(64 * 64 * 4, 0);
    VkCommandBuffer cb = cb_begin();
    VkBufferCopy r = {0, 0, 64 * 64 * 4};
    vkCmdCopyBuffer(cb, alias, rb.buf, 1, &r);
    mem_barrier(cb);
    cb_submit(cb);
    write_result("raw", 64 * 64, 1, "BUF", 1, rb.map, 64 * 64 * 4);
    unsigned a_ok = 0, a_ff = 0;
    for (uint32_t i = 0; i < 64 * 64; i++) {
        a_ok += rb.map[4 * i + 3] == (uint8_t)((i % 64) * 4) || rb.map[4 * i + 3] != 0xff;
        a_ff += rb.map[4 * i + 3] == 0xff;
    }
    printf("ALPHA raw_alpha_ff=%u of 4096\n", a_ff);
    return 0;
}

/* ------------------------------------------------------------------ */

typedef struct { const char *name; int (*fn)(int); int arg; } Scene;
static const Scene SCENES[] = {
    {"tex_sampling", s_tex_sampling, 0},
    {"tex_mip", s_tex_mip, 0},
    {"tex_formats", s_tex_formats, 0},
    {"tex_bc", s_tex_formats, 1},
    {"tex_int", s_tex_int, 0},
    {"tex_dims", s_tex_dims, 0},
    {"depth_d16", s_depth, 0},
    {"depth_d32f", s_depth, 1},
    {"depth_x8d24", s_depth, 2},
    {"depth_d24s8", s_depth, 3},
    {"depth_d32fs8", s_depth, 4},
    {"depth_ops", s_depth_ops, 0},
    {"depth_bias_d16", s_depth_bias, 0},
    {"depth_bias_d32f", s_depth_bias, 1},
    {"stencil_d24s8", s_stencil, 3},
    {"stencil_d32fs8", s_stencil, 4},
    {"stencil_s8", s_stencil, 5},
    {"depth_sample_d16", s_depth_sample, 0},
    {"depth_sample_d32f", s_depth_sample, 1},
    {"blend_factors_rgba8", s_blend_factors, 0},
    {"blend_factors_srgb", s_blend_factors, 1},
    {"blend_factors_bgra8", s_blend_factors, 2},
    {"blend_factors_rgba16f", s_blend_factors, 3},
    {"blend_factors_rgb10a2", s_blend_factors, 4},
    {"blend_factors_r5g6b5", s_blend_factors, 5},
    {"blend_factors_r11g11b10f", s_blend_factors, 6},
    {"blend_ops_rgba8", s_blend_ops, 0},
    {"blend_ops_rgba16f", s_blend_ops, 1},
    {"blend_logic", s_blend_logic, 0},
    {"msaa_2x", s_msaa, (MS_PLAIN << 4) | 2},
    {"msaa_4x", s_msaa, (MS_PLAIN << 4) | 4},
    {"msaa_8x", s_msaa, (MS_PLAIN << 4) | 8},
    {"msaa_depth_4x", s_msaa, (MS_DEPTH << 4) | 4},
    {"msaa_shading_4x", s_msaa, (MS_SHADING << 4) | 4},
    {"msaa_mask_4x", s_msaa, (MS_MASK << 4) | 4},
    {"msaa_cmdresolve_4x", s_msaa, (MS_CMDRESOLVE << 4) | 4},
    {"msaa_f16_4x", s_msaa, (MS_F16 << 4) | 4},
    {"msaa_rgbx_2x", s_msaa, (MS_RGBX << 4) | 2},
    {"msaa_rgbx_4x", s_msaa, (MS_RGBX << 4) | 4},
    {"msaa_rgbx_8x", s_msaa, (MS_RGBX << 4) | 8},
    {"draw_indexed16", s_draw_indexed, 0},
    {"draw_indexed32", s_draw_indexed, 1},
    {"draw_restart", s_draw_restart, 0},
    {"draw_instanced", s_draw_instanced, 0},
    {"draw_indirect", s_draw_indirect, 0},
    {"draw_topology", s_draw_topology, 0},
    {"vtx_formats", s_vtx_formats, 0},
    {"mrt4", s_mrt4, 0},
    {"mrt8", s_mrt8, 0},
    {"clear_rp", s_clear_rp, 0},
    {"clear_att", s_clear_att, 0},
    {"clear_img", s_clear_img, 0},
    {"clear_ds", s_clear_ds, 0},
    {"copy_img", s_copy_img, 0},
    {"copy_buf", s_copy_buf, 0},
    {"blit", s_blit, 0},
    {"mipgen", s_mipgen, 0},
};

/* "dbg<N>" runs s_dbg with the DBG_* bits in N (not part of "list"). */

/* Android Vulkan HAL ABI (hardware/libhardware/include/hardware/hwvulkan.h), the entry
 * adrenotools and the platform loader use: HMI -> methods->open("vk0") -> GetInstanceProcAddr. */
struct hal_module;
struct hal_methods {
    int (*open)(const struct hal_module *module, const char *id, void **device);
};
struct hal_module {
    uint32_t tag;
    uint16_t module_api_version, hal_api_version;
    const char *id, *name, *author;
    struct hal_methods *methods;
    void *dso;
    uint64_t reserved[32 - 7];
};
struct hal_vulkan_device {
    uint32_t tag, version;
    struct hal_module *module;
    uint64_t reserved[12];
    int (*close)(void *device);
    PFN_vkEnumerateInstanceExtensionProperties EnumerateInstanceExtensionProperties;
    PFN_vkCreateInstance CreateInstance;
    PFN_vkGetInstanceProcAddr GetInstanceProcAddr;
};

static bool probe_astc_ldr;

static void init_vulkan(const char *driver)
{
    const bool system = !strcmp(driver, "system") || !strncmp(driver, "loader:", 7);
    const bool hal = !strncmp(driver, "hal:", 4);
    const char *path = !strncmp(driver, "loader:", 7) ? driver + 7 :
                       system ? "libvulkan.so" : hal ? driver + 4 : driver;
    void *lib = probe_loader_override ? probe_loader_override : dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!lib) { printf("FAIL dlopen %s: %s\n", driver, dlerror()); exit(1); }
    if (hal) {
        struct hal_module *hmi = dlsym(lib, "HMI");
        struct hal_vulkan_device *vkdev = NULL;
        if (!hmi || !hmi->methods || !hmi->methods->open) { printf("FAIL no HMI\n"); exit(1); }
        printf("HAL id=%s name=\"%s\" author=\"%s\" api=0x%x\n", hmi->id, hmi->name, hmi->author,
               hmi->module_api_version);
        const int r = hmi->methods->open(hmi, "vk0", (void **)&vkdev);
        if (r || !vkdev || !vkdev->GetInstanceProcAddr) { printf("FAIL HAL open=%d\n", r); exit(1); }
        gipa = vkdev->GetInstanceProcAddr;
    } else {
        gipa = (PFN_vkGetInstanceProcAddr)dlsym(lib, system ? "vkGetInstanceProcAddr" : "vk_icdGetInstanceProcAddr");
    }
    if (!gipa) { printf("FAIL no entry point\n"); exit(1); }
    p_vkCreateInstance = (PFN_vkCreateInstance)gipa(NULL, "vkCreateInstance");
    if (!p_vkCreateInstance && system)
        p_vkCreateInstance = (PFN_vkCreateInstance)dlsym(lib, "vkCreateInstance");
    if (!p_vkCreateInstance) { printf("FAIL missing vkCreateInstance\n"); exit(1); }
    VkApplicationInfo app = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
                             .pApplicationName = "quasar-scenes", .apiVersion = probe_api_version};
    VkInstanceCreateInfo ici = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app,
        .enabledExtensionCount = probe_instance_extension_count, .ppEnabledExtensionNames = probe_instance_extensions};
    VKC(p_vkCreateInstance(&ici, NULL, &inst));
#define LOADI(n) n = (PFN_##n)gipa(inst, #n); if (!n) { printf("FAIL missing %s\n", #n); exit(1); }
    INST_FUNCS(LOADI)
    uint32_t n = 1;
    const VkResult er = vkEnumeratePhysicalDevices(inst, &n, &phys);
    if ((er != VK_SUCCESS && er != VK_INCOMPLETE) || !n) { printf("FAIL no physical device\n"); exit(1); }
    vkGetPhysicalDeviceProperties(phys, &props);
    vkGetPhysicalDeviceMemoryProperties(phys, &memprops);
    printf("device=\"%s\" api=%u.%u.%u driver=0x%x\n", props.deviceName, VK_VERSION_MAJOR(props.apiVersion),
           VK_VERSION_MINOR(props.apiVersion), VK_VERSION_PATCH(props.apiVersion), props.driverVersion);

    VkQueueFamilyProperties qf[8];
    uint32_t nq = 8;
    vkGetPhysicalDeviceQueueFamilyProperties(phys, &nq, qf);
    qfam = ~0u;
    for (uint32_t i = 0; i < nq && qfam == ~0u; i++)
        if (qf[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) qfam = i;
    if (qfam == ~0u) { printf("FAIL no graphics queue\n"); exit(1); }
    if (probe_async_upload) {
        probe_upload_family = ~0u;
        for (uint32_t i = 0; i < nq && probe_upload_family == ~0u; i++)
            if ((qf[i].queueFlags & VK_QUEUE_COMPUTE_BIT) && !(qf[i].queueFlags & VK_QUEUE_GRAPHICS_BIT))
                probe_upload_family = i;
        if (probe_upload_family == ~0u) { printf("SKIP no dedicated compute queue\n"); exit(3); }
    }

    VkPhysicalDeviceFeatures have;
    vkGetPhysicalDeviceFeatures(phys, &have);
    if (probe_check_device_capabilities) probe_check_device_capabilities();
#define WANT(x) feats.x = have.x;
    WANT(dualSrcBlend) WANT(independentBlend) WANT(sampleRateShading) WANT(logicOp)
    WANT(multiDrawIndirect) WANT(drawIndirectFirstInstance) WANT(depthClamp)
    WANT(depthBiasClamp) WANT(samplerAnisotropy) WANT(textureCompressionBC)
    if (probe_fragment_stores) { WANT(fragmentStoresAndAtomics) }
    if (probe_astc_ldr) { WANT(textureCompressionASTC_LDR) }
    if (probe_clip_cull) {
        WANT(shaderClipDistance) WANT(shaderCullDistance)
    }
#undef WANT
    printf("CAP features dualSrcBlend=%d independentBlend=%d sampleRateShading=%d logicOp=%d "
           "multiDrawIndirect=%d drawIndirectFirstInstance=%d depthClamp=%d depthBiasClamp=%d "
           "samplerAnisotropy=%d textureCompressionBC=%d\n",
           feats.dualSrcBlend, feats.independentBlend, feats.sampleRateShading, feats.logicOp,
           feats.multiDrawIndirect, feats.drawIndirectFirstInstance, feats.depthClamp,
           feats.depthBiasClamp, feats.samplerAnisotropy, feats.textureCompressionBC);

    VkPhysicalDeviceVulkan12Features minmax_features = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES};
    if (probe_filter_minmax) {
        if (probe_api_version < VK_API_VERSION_1_2 || props.apiVersion < VK_API_VERSION_1_2) {
            printf("SKIP samplerFilterMinmax requires Vulkan 1.2\n");
            exit(3);
        }
        PFN_vkGetPhysicalDeviceFeatures2 query_features =
            (PFN_vkGetPhysicalDeviceFeatures2)gipa(inst, "vkGetPhysicalDeviceFeatures2");
        if (!query_features) { printf("FAIL missing vkGetPhysicalDeviceFeatures2\n"); exit(1); }
        VkPhysicalDeviceFeatures2 supported = {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &minmax_features};
        query_features(phys, &supported);
        printf("CAP samplerFilterMinmax=%u\n", minmax_features.samplerFilterMinmax);
        if (!minmax_features.samplerFilterMinmax) { printf("SKIP samplerFilterMinmax unsupported\n"); exit(3); }
        /* Enable only the feature the reduction probe uses, preserving other test chains. */
        minmax_features = (VkPhysicalDeviceVulkan12Features){
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
            .pNext = probe_device_features, .samplerFilterMinmax = VK_TRUE};
    }

    const float prio = 1.0f;
    VkDeviceQueueCreateInfo qi[2] = {
        {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
         .queueFamilyIndex = qfam, .queueCount = 1, .pQueuePriorities = &prio},
        {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
         .queueFamilyIndex = probe_upload_family, .queueCount = 1, .pQueuePriorities = &prio}};
    VkDeviceCreateInfo dci = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
                              .queueCreateInfoCount = probe_async_upload ? 2 : 1,
                              .pQueueCreateInfos = qi, .pEnabledFeatures = &feats,
                              .pNext = probe_filter_minmax ? &minmax_features : probe_device_features,
                              .enabledExtensionCount = probe_device_extension_count,
                              .ppEnabledExtensionNames = probe_device_extensions};
    VKC(vkCreateDevice(phys, &dci, NULL, &dev));
#define LOADD(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n); if (!n) { printf("FAIL missing %s\n", #n); exit(1); }
    DEV_FUNCS(LOADD)
    vkGetDeviceQueue(dev, qfam, 0, &queue);
    if (probe_async_upload) vkGetDeviceQueue(dev, probe_upload_family, 0, &probe_upload_queue);

    VkCommandPoolCreateInfo pci = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .queueFamilyIndex = qfam};
    VKC(vkCreateCommandPool(dev, &pci, NULL, &cpool));
    VkDescriptorPoolSize ps = {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1024};
    VkDescriptorPoolCreateInfo dpi = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
                                      .maxSets = 1024, .poolSizeCount = 1, .pPoolSizes = &ps};
    VKC(vkCreateDescriptorPool(dev, &dpi, NULL, &dpool));
    VkDescriptorSetLayoutBinding b = {0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1,
                                      VK_SHADER_STAGE_FRAGMENT_BIT, NULL};
    VkDescriptorSetLayoutCreateInfo dli = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
                                           .bindingCount = 1, .pBindings = &b};
    VKC(vkCreateDescriptorSetLayout(dev, &dli, NULL, &dsl));
    VkPushConstantRange pr = {VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, 64};
    VkPipelineLayoutCreateInfo pli = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1, .pSetLayouts = &dsl, .pushConstantRangeCount = 1, .pPushConstantRanges = &pr};
    VKC(vkCreatePipelineLayout(dev, &pli, NULL, &playout));
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc == 2 && !strcmp(argv[1], "list")) {
        for (unsigned i = 0; i < ARRAY_LEN(SCENES); i++) printf("%s\n", SCENES[i].name);
        return 0;
    }
    if (argc != 5) {
        printf("usage: vkscenes <icd.so|system> <spv_dir> <out_dir> <scene>\n       vkscenes list\n");
        return 2;
    }
    spv_dir = argv[2];
    out_dir = argv[3];
    scene_name = argv[4];
    const Scene *sc = NULL;
    Scene dbg = {scene_name, s_dbg, 0};
    for (unsigned i = 0; i < ARRAY_LEN(SCENES); i++)
        if (!strcmp(SCENES[i].name, scene_name)) sc = &SCENES[i];
    Scene caps = {scene_name, s_caps, 0};
    if (!sc && !strcmp(scene_name, "caps"))
        sc = &caps;
    Scene blend1 = {scene_name, s_blend1, 0};
    if (!sc && !strncmp(scene_name, "blend", 5) && strchr(scene_name, '_')) {
        blend1.arg = (atoi(scene_name + 5) << 8) | atoi(strchr(scene_name, '_') + 1);
        sc = &blend1;
    }
    Scene alpha = {scene_name, s_dbg_alpha, 0};
    if (!sc && !strncmp(scene_name, "alpha", 5)) {
        alpha.arg = atoi(scene_name + 5);
        sc = &alpha;
    }
    if (!sc && !strncmp(scene_name, "dbg", 3)) {
        dbg.arg = atoi(scene_name + 3);
        sc = &dbg;
    }
    if (!sc) { printf("FAIL unknown scene %s\n", scene_name); return 2; }
    /* QUASAR_UNIFIED_LAYOUTS=1: enable VK_KHR_unified_image_layouts like vkd3d-proton does, so every
     * scene runs through the driver's layout-agnostic image path. */
    static VkPhysicalDeviceUnifiedImageLayoutsFeaturesKHR unified = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_UNIFIED_IMAGE_LAYOUTS_FEATURES_KHR, .unifiedImageLayouts = VK_TRUE};
    static const char *const unified_ext[] = {"VK_KHR_unified_image_layouts"};
    if (getenv("QUASAR_UNIFIED_LAYOUTS") && !probe_device_features && !probe_device_extension_count) {
        probe_device_extensions = unified_ext;
        probe_device_extension_count = 1;
        probe_device_features = &unified;
    }
    init_vulkan(argv[1]);
    const int r = sc->fn(sc->arg);
    printf("SCENE %s status=%s skipped_parts=%d\n", scene_name, r == 3 ? "SKIP" : r ? "FAIL" : "DONE",
           skipped_parts);
    fflush(stdout);
    /* LLVM's profile runtime writes its counters at normal process exit. */
    if (getenv("QUASAR_PGO_TRAIN"))
        exit(r);
    _exit(r);
}
