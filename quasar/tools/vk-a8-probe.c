/* Quasar 0.2.3: VK_FORMAT_A8_UNORM_KHR operations, with R8_UNORM as the control.
 *
 *   vk-a8-probe <icd.so|system> <spv_dir> <a8|r8>
 *
 * DXVK 2.x maps DXGI_FORMAT_A8_UNORM to VK_FORMAT_A8_UNORM_KHR when the driver reports sampled,
 * colour-attachment and storage support for it, and to R8_UNORM + (0,0,0,R) otherwise. Each case
 * checks one operation against a CPU oracle: transfer round trip, sampling, rendering, render
 * then sample, load-op clear (full and partial), vkCmdClearColorImage, blit from RGBA8 and
 * alpha blending. The single stored byte is the A component for A8 and the R component for R8. */
#define main quasar_scenes_main
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#pragma clang diagnostic ignored "-Wunused-but-set-variable"
#pragma clang diagnostic ignored "-Wunused-function"
#include "vk-scenes.c"
#pragma clang diagnostic pop
#undef main

#ifndef VK_FORMAT_A8_UNORM_KHR
#define VK_FORMAT_A8_UNORM_KHR ((VkFormat)1000470001)
#endif

#define A8_FUNCS(X) X(vkDestroyImageView) X(vkDestroyImage) X(vkFreeMemory) X(vkDestroyBuffer) \
    X(vkUnmapMemory) X(vkDestroyPipeline) X(vkDestroyFramebuffer) X(vkDestroyRenderPass) \
    X(vkDestroySampler) X(vkResetDescriptorPool) X(vkDestroyDevice)
#define A8_DECL(n) static PFN_##n n;
A8_FUNCS(A8_DECL)

static VkFormat fmt;
static bool is_a8;
static PFN_vkCmdCopyBufferToImage2 a8_copy2;
static unsigned cases_run, cases_failed, cases_skipped;
static uint64_t wrong_total, guard_total;
#include "vk-async-upload.inc"

static uint8_t a8_pattern(uint32_t x, uint32_t y)
{
    return (uint8_t)((x * 7u + y * 13u + (x ^ y)) & 255u);
}

static uint8_t unorm8(float v)
{
    if (v <= 0.0f) return 0;
    if (v >= 1.0f) return 255;
    return (uint8_t)(v * 255.0f + 0.5f);
}

/* The byte a colour write of (r, g, b, a) leaves in the single-component target. */
static uint8_t stored(float r, float a)
{
    return unorm8(is_a8 ? a : r);
}

static void report(const char *name, uint32_t w, uint32_t h, uint64_t wrong, uint64_t guards,
                   uint32_t first, int want, int got)
{
    printf("A8CASE format=%s case=%s size=%ux%u wrong=%llu guard_violations=%llu first=%u expected=%d actual=%d\n",
           is_a8 ? "A8_UNORM_KHR" : "R8_UNORM", name, w, h, (unsigned long long)wrong,
           (unsigned long long)guards, first, want, got);
    cases_run++;
    cases_failed += wrong || guards;
    wrong_total += wrong;
    guard_total += guards;
}

typedef struct { uint8_t *data; Buf b; size_t size; } Readback;

/* Copies the image (in layout `from`) to a host buffer with 256-byte guards on both sides. */
static Readback read_image(Img *im, VkImageLayout from, uint32_t texel)
{
    size_t size = (size_t)im->w * im->h * texel;
    Readback r = {.size = size, .b = buf_new(size + 512, 0)};
    memset(r.b.map, 0xa5, size + 512);
    VkCommandBuffer cb = cb_begin();
    barrier(cb, im, from, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    VkBufferImageCopy copy = {.bufferOffset = 256,
        .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {im->w, im->h, 1}};
    vkCmdCopyImageToBuffer(cb, im->img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, r.b.buf, 1, &copy);
    barrier(cb, im, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, from);
    mem_barrier(cb);
    cb_submit(cb);
    r.data = r.b.map + 256;
    return r;
}

static uint64_t guards_of(const Readback *r)
{
    uint64_t g = 0;
    for (size_t i = 0; i < 256; i++)
        g += (r->b.map[i] != 0xa5) + (r->b.map[256 + r->size + i] != 0xa5);
    return g;
}

static void free_readback(Readback *r)
{
    vkUnmapMemory(dev, r->b.mem);
    vkDestroyBuffer(dev, r->b.buf, NULL);
    vkFreeMemory(dev, r->b.mem, NULL);
}

static void free_img(Img *im)
{
    if (im->view) vkDestroyImageView(dev, im->view, NULL);
    vkDestroyImage(dev, im->img, NULL);
    vkFreeMemory(dev, im->mem, NULL);
}

typedef uint8_t (*expect_fn)(uint32_t x, uint32_t y, const void *ctx);

static void check_bytes(const char *name, Img *im, VkImageLayout from, expect_fn expect,
                        const void *ctx, int tolerance)
{
    Readback r = read_image(im, from, 1);
    uint64_t wrong = 0;
    uint32_t first = 0;
    int want_first = -1, got_first = -1;
    for (uint32_t y = 0; y < im->h; y++)
        for (uint32_t x = 0; x < im->w; x++) {
            const int want = expect(x, y, ctx), got = r.data[(size_t)y * im->w + x];
            if (abs(want - got) > tolerance) {
                if (!wrong) { first = y * im->w + x; want_first = want; got_first = got; }
                wrong++;
            }
        }
    report(name, im->w, im->h, wrong, guards_of(&r), first, want_first, got_first);
    free_readback(&r);
}

/* RGBA8 target written by sampling the single-component texture. The expectation is the full
 * RGBA word: (0,0,0,p) for A8 and (p,0,0,255) for R8. */
static void check_sampled(const char *name, Img *rgba, expect_fn expect, const void *ctx)
{
    Readback r = read_image(rgba, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, 4);
    uint64_t wrong = 0;
    uint32_t first = 0;
    int want_first = -1, got_first = -1;
    for (uint32_t y = 0; y < rgba->h; y++)
        for (uint32_t x = 0; x < rgba->w; x++) {
            const uint32_t p = expect(x, y, ctx);
            const uint32_t want = is_a8 ? p << 24 : 0xff000000u | p;
            uint32_t got;
            memcpy(&got, r.data + ((size_t)y * rgba->w + x) * 4, 4);
            if (got != want) {
                if (!wrong) { first = y * rgba->w + x; want_first = (int)want; got_first = (int)got; }
                wrong++;
            }
        }
    report(name, rgba->w, rgba->h, wrong, guards_of(&r), first, want_first, got_first);
    free_readback(&r);
}

static uint8_t expect_pattern(uint32_t x, uint32_t y, const void *ctx)
{
    (void)ctx;
    return a8_pattern(x, y);
}

/* a8pat.frag writes (1 - p, 0.5, 0.25, p). */
static uint8_t expect_rendered(uint32_t x, uint32_t y, const void *ctx)
{
    (void)ctx;
    const uint8_t p = a8_pattern(x, y);
    return is_a8 ? p : (uint8_t)(255u - p);
}

typedef struct { uint8_t clear, draw; uint32_t x0, x1; } Partial;

static uint8_t expect_partial(uint32_t x, uint32_t y, const void *ctx)
{
    const Partial *p = ctx;
    (void)y;
    return x >= p->x0 && x < p->x1 ? p->draw : p->clear;
}

static uint8_t expect_const(uint32_t x, uint32_t y, const void *ctx)
{
    (void)x; (void)y;
    return *(const uint8_t *)ctx;
}

static Img new_target(uint32_t w, uint32_t h, VkImageUsageFlags extra)
{
    return img_new(fmt, w, h, 1, 1, VK_SAMPLE_COUNT_1_BIT,
                   U_RT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | extra);
}

static void upload_pattern(Img *im)
{
    const uint32_t pitch = im->w + 8;
    Buf b = buf_new(256 + (VkDeviceSize)pitch * im->h, 0);
    for (uint32_t y = 0; y < im->h; y++)
        for (uint32_t x = 0; x < im->w; x++)
            b.map[256 + (size_t)y * pitch + x] = a8_pattern(x, y);
    VkCommandBuffer cb = probe_upload_begin();
    barrier(cb, im, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkBufferImageCopy copy = {.bufferOffset = 256, .bufferRowLength = pitch,
        .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {im->w, im->h, 1}};
    if (a8_copy2) {
        VkBufferImageCopy2 region = {.sType = VK_STRUCTURE_TYPE_BUFFER_IMAGE_COPY_2,
            .bufferOffset = copy.bufferOffset, .bufferRowLength = copy.bufferRowLength,
            .imageSubresource = copy.imageSubresource, .imageExtent = copy.imageExtent};
        VkCopyBufferToImageInfo2 info = {.sType = VK_STRUCTURE_TYPE_COPY_BUFFER_TO_IMAGE_INFO_2,
            .srcBuffer = b.buf, .dstImage = im->img, .dstImageLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            .regionCount = 1, .pRegions = &region};
        a8_copy2(cb, &info);
    } else {
        vkCmdCopyBufferToImage(cb, b.buf, im->img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
    }
    if (probe_async_upload) probe_upload_finish(cb, im);
    else {
        barrier(cb, im, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        cb_submit(cb);
    }
    vkUnmapMemory(dev, b.mem);
    vkDestroyBuffer(dev, b.buf, NULL);
    vkFreeMemory(dev, b.mem, NULL);
}

/* Samples `src` 1:1 (nearest) into a fresh RGBA8 target. */
static Img sample_into_rgba(Img *src, VkSampler sampler)
{
    Img dst = img_new(VK_FORMAT_R8G8B8A8_UNORM, src->w, src->h, 1, 1, VK_SAMPLE_COUNT_1_BIT,
                      U_RT | VK_IMAGE_USAGE_SAMPLED_BIT);
    RpDesc desc = {.ncolor = 1, .color = {dst.fmt}, .color_final = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkRenderPass rp = rp_new(&desc);
    VkFramebuffer fb = fb_new(rp, 1, &dst.view, dst.w, dst.h);
    PipeDesc pd = pipe_defaults(rp, "fstri.vert", "tex.frag", 1);
    VkPipeline pipe = pipe_new(&pd);
    VkClearValue cv = {.color = {{0, 0, 0, 1}}};
    VkCommandBuffer cb = cb_begin();
    rp_begin(cb, rp, fb, dst.w, dst.h, 1, &cv);
    rect(cb, 0, 0, dst.w, dst.h);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe);
    ds_bind(cb, ds_new(src->view, sampler, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
    float pc[16] = {0, 0, 1.0f / dst.w, 1.0f / dst.h};
    push(cb, pc);
    vkCmdDraw(cb, 3, 1, 0, 0);
    vkCmdEndRenderPass(cb);
    cb_submit(cb);
    VKC(vkResetDescriptorPool(dev, dpool, 0));
    vkDestroyPipeline(dev, pipe, NULL);
    vkDestroyFramebuffer(dev, fb, NULL);
    vkDestroyRenderPass(dev, rp, NULL);
    return dst;
}

/* One render pass on `target`: load-op clear to `clear`, then optionally a draw with `fs` over
 * columns [x0, x1) (whole width when x1 == 0). Leaves the target in SHADER_READ_ONLY. */
static void render(Img *target, const VkClearColorValue *clear, const char *fs, uint32_t x0,
                   uint32_t x1, bool blend, const float *color)
{
    RpDesc desc = {.ncolor = 1, .color = {fmt}, .color_final = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkRenderPass rp = rp_new(&desc);
    VkFramebuffer fb = fb_new(rp, 1, &target->view, target->w, target->h);
    VkPipeline pipe = VK_NULL_HANDLE;
    VkClearValue cv = {.color = *clear};
    VkCommandBuffer cb = cb_begin();
    rp_begin(cb, rp, fb, target->w, target->h, 1, &cv);
    if (fs) {
        PipeDesc pd = pipe_defaults(rp, "fstri.vert", fs, 1);
        if (blend) {
            pd.blend[0] = (VkPipelineColorBlendAttachmentState){.blendEnable = VK_TRUE,
                .srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA,
                .dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
                .colorBlendOp = VK_BLEND_OP_ADD,
                .srcAlphaBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA,
                .dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
                .alphaBlendOp = VK_BLEND_OP_ADD, .colorWriteMask = 0xf};
        }
        pipe = pipe_new(&pd);
        const uint32_t end = x1 ? x1 : target->w;
        rect(cb, (int32_t)x0, 0, end - x0, target->h);
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe);
        float pc[16] = {0};
        if (color) memcpy(pc, color, 4 * sizeof(float));
        push(cb, pc);
        vkCmdDraw(cb, 3, 1, 0, 0);
    }
    vkCmdEndRenderPass(cb);
    cb_submit(cb);
    if (pipe) vkDestroyPipeline(dev, pipe, NULL);
    vkDestroyFramebuffer(dev, fb, NULL);
    vkDestroyRenderPass(dev, rp, NULL);
}

static void run_size(uint32_t w, uint32_t h, VkSampler sampler)
{
    const VkClearColorValue clear = {.float32 = {0.8f, 0.1f, 0.2f, 0.6f}};
    const uint8_t clear_byte = stored(0.8f, 0.6f);

    /* 1. buffer -> image -> buffer. */
    Img tex = img_new(fmt, w, h, 1, 1, VK_SAMPLE_COUNT_1_BIT,
                      U_TEX | VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
    upload_pattern(&tex);
    check_bytes("copy_roundtrip", &tex, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, expect_pattern, NULL, 0);

    /* 2. sample the uploaded texture. */
    Img s = sample_into_rgba(&tex, sampler);
    check_sampled("upload_sample", &s, expect_pattern, NULL);
    free_img(&s);
    free_img(&tex);

    /* 3. render into the target, 4. sample what was rendered. */
    Img rt = new_target(w, h, 0);
    render(&rt, &clear, "a8pat.frag", 0, 0, false, NULL);
    check_bytes("render", &rt, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, expect_rendered, NULL, 0);
    s = sample_into_rgba(&rt, sampler);
    check_sampled("render_sample", &s, expect_rendered, NULL);
    free_img(&s);
    free_img(&rt);

    /* 5. load-op clear only, 6. clear + constant draw over the left half. */
    rt = new_target(w, h, 0);
    render(&rt, &clear, NULL, 0, 0, false, NULL);
    check_bytes("loadop_clear", &rt, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, expect_const, &clear_byte, 0);
    s = sample_into_rgba(&rt, sampler);
    check_sampled("loadop_clear_sample", &s, expect_const, &clear_byte);
    free_img(&s);
    free_img(&rt);

    rt = new_target(w, h, 0);
    const float color[4] = {0.25f, 0.6f, 0.9f, 0.2f};
    Partial part = {.clear = clear_byte, .draw = stored(0.25f, 0.2f), .x0 = 0, .x1 = w / 2 ? w / 2 : 1};
    render(&rt, &clear, "pcol.frag", part.x0, part.x1, false, color);
    check_bytes("clear_partial_draw", &rt, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, expect_partial, &part, 0);
    s = sample_into_rgba(&rt, sampler);
    check_sampled("clear_partial_draw_sample", &s, expect_partial, &part);
    free_img(&s);
    free_img(&rt);

    /* 7. vkCmdClearColorImage. */
    rt = new_target(w, h, 0);
    VkCommandBuffer cb = cb_begin();
    barrier(cb, &rt, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkImageSubresourceRange range = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    vkCmdClearColorImage(cb, rt.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &clear, 1, &range);
    barrier(cb, &rt, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    cb_submit(cb);
    check_bytes("clear_color_image", &rt, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, expect_const, &clear_byte, 0);
    s = sample_into_rgba(&rt, sampler);
    check_sampled("clear_color_image_sample", &s, expect_const, &clear_byte);
    free_img(&s);
    free_img(&rt);

    /* 8. blit RGBA8 (R = 1 - p, A = p) -> target. */
    Img src = img_new(VK_FORMAT_R8G8B8A8_UNORM, w, h, 1, 1, VK_SAMPLE_COUNT_1_BIT,
                      U_RT | VK_IMAGE_USAGE_SAMPLED_BIT);
    {
        RpDesc desc = {.ncolor = 1, .color = {src.fmt}, .color_final = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL};
        VkRenderPass rp = rp_new(&desc);
        VkFramebuffer fb = fb_new(rp, 1, &src.view, w, h);
        PipeDesc pd = pipe_defaults(rp, "fstri.vert", "a8pat.frag", 1);
        VkPipeline pipe = pipe_new(&pd);
        VkClearValue cv = {.color = {{0, 0, 0, 0}}};
        cb = cb_begin();
        rp_begin(cb, rp, fb, w, h, 1, &cv);
        rect(cb, 0, 0, w, h);
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe);
        float pc[16] = {0};
        push(cb, pc);
        vkCmdDraw(cb, 3, 1, 0, 0);
        vkCmdEndRenderPass(cb);
        cb_submit(cb);
        vkDestroyPipeline(dev, pipe, NULL);
        vkDestroyFramebuffer(dev, fb, NULL);
        vkDestroyRenderPass(dev, rp, NULL);
    }
    rt = new_target(w, h, 0);
    cb = cb_begin();
    barrier(cb, &rt, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkImageBlit blit = {.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
        .srcOffsets = {{0, 0, 0}, {(int32_t)w, (int32_t)h, 1}},
        .dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
        .dstOffsets = {{0, 0, 0}, {(int32_t)w, (int32_t)h, 1}}};
    vkCmdBlitImage(cb, src.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rt.img,
                   VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit, VK_FILTER_NEAREST);
    barrier(cb, &rt, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    cb_submit(cb);
    check_bytes("blit_from_rgba8", &rt, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, expect_rendered, NULL, 0);
    free_img(&rt);
    free_img(&src);

    /* 9. alpha blend (src alpha 0.2) over the clear: out = 0.2 * src + 0.8 * dst per component. */
    rt = new_target(w, h, 0);
    const float bcolor[4] = {0.3f, 0.6f, 0.9f, 0.2f};
    const uint8_t blended = is_a8 ? unorm8(0.2f * 0.2f + 0.8f * (clear_byte / 255.0f))
                                  : unorm8(0.3f * 0.2f + 0.8f * (clear_byte / 255.0f));
    render(&rt, &clear, "pcol.frag", 0, 0, true, bcolor);
    check_bytes("blend_over_clear", &rt, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, expect_const, &blended, 1);
    free_img(&rt);
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if ((argc != 4 && argc != 5) || (strcmp(argv[3], "a8") && strcmp(argv[3], "r8"))) return 2;
    bool core = argc == 5 && !strcmp(argv[4], "core-large");
    if (argc == 5 && !core) return 2;
    const char *async_upload = getenv("BCN_UPLOAD_QUEUE");
    if (async_upload) {
        if (!core || strcmp(async_upload, "compute")) return 2;
        probe_async_upload = true;
    }
    if (core) probe_api_version = VK_API_VERSION_1_3;
    is_a8 = !strcmp(argv[3], "a8");
    fmt = is_a8 ? VK_FORMAT_A8_UNORM_KHR : VK_FORMAT_R8_UNORM;
    spv_dir = argv[2];

    static const char *const exts[] = {"VK_KHR_create_renderpass2", "VK_KHR_depth_stencil_resolve",
                                       "VK_KHR_dynamic_rendering", "VK_KHR_maintenance5"};
    static VkPhysicalDeviceDynamicRenderingFeatures dyn = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES, .dynamicRendering = VK_TRUE};
    static VkPhysicalDeviceMaintenance5FeaturesKHR m5 = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_5_FEATURES_KHR, .pNext = &dyn,
        .maintenance5 = VK_TRUE};
    if (is_a8) {
        probe_device_extensions = exts;
        probe_device_extension_count = ARRAY_LEN(exts);
        probe_device_features = &m5;
    }
    init_vulkan(argv[1]);
    if (core) {
        a8_copy2 = (PFN_vkCmdCopyBufferToImage2)vkGetDeviceProcAddr(dev, "vkCmdCopyBufferToImage2");
        if (!a8_copy2) return 2;
    }
#define A8_LOAD(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n); if (!n) return 1;
    A8_FUNCS(A8_LOAD)
    probe_upload_setup();

    VkFormatProperties fp;
    vkGetPhysicalDeviceFormatProperties(phys, fmt, &fp);
    printf("A8FORMAT format=%s optimal=0x%x linear=0x%x buffer=0x%x\n", is_a8 ? "A8_UNORM_KHR" : "R8_UNORM",
           fp.optimalTilingFeatures, fp.linearTilingFeatures, fp.bufferFeatures);
    const VkFormatFeatureFlags need = VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT |
                                      VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT |
                                      VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT |
                                      VK_FORMAT_FEATURE_BLIT_DST_BIT | VK_FORMAT_FEATURE_TRANSFER_SRC_BIT |
                                      VK_FORMAT_FEATURE_TRANSFER_DST_BIT;
    if ((fp.optimalTilingFeatures & need) != need) {
        printf("a8_probe=SKIP format=%s missing_features=0x%x\n", is_a8 ? "A8_UNORM_KHR" : "R8_UNORM",
               need & ~fp.optimalTilingFeatures);
        return 3;
    }

    VkSampler sampler = smp_simple(VK_FILTER_NEAREST);
    const uint32_t sizes[][2] = {{64, 64}, {257, 129}, {1280, 720}};
    for (unsigned i = 0; i < ARRAY_LEN(sizes); i++)
        run_size(sizes[i][0], sizes[i][1], sampler);
    if (core) {
        run_size(1024, 512, sampler);
        run_size(2048, 2048, sampler);
    }
    vkDestroySampler(dev, sampler, NULL);
    probe_upload_cleanup();
    vkDestroyDevice(dev, NULL);
    printf("a8_probe=%s format=%s cases=%u failed=%u skipped=%u wrong=%llu guard_violations=%llu gpu_tested=1 game_tested=0\n",
           cases_failed ? "FAIL" : "PASS", is_a8 ? "A8_UNORM_KHR" : "R8_UNORM", cases_run, cases_failed,
           cases_skipped, (unsigned long long)wrong_total, (unsigned long long)guard_total);
    return cases_failed ? 1 : 0;
}
