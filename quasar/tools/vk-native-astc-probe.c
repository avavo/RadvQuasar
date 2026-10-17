/* SPDX-License-Identifier: MIT */
#define QUASAR_IMAGE_MEMORY_NO_MAIN
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#include "vk-image-memory-probe.c"
#pragma clang diagnostic pop
#include <math.h>

typedef struct {
    uint32_t mip, layer, w, h, compressed, decoded;
    uint8_t *blocks, *rgba;
} AstcRegion;

static float component(const uint8_t *rgba, unsigned channel, bool srgb)
{
    float value = rgba[channel] / 255.0f;
    return srgb && channel < 3 ? value <= 0.04045f ? value / 12.92f
        : powf((value + 0.055f) / 1.055f, 2.4f) : value;
}

static float expected(const AstcRegion *r, unsigned x, unsigned y, unsigned channel,
                      bool srgb, bool linear)
{
    float sum = 0;
    for (unsigned dy = 0; dy < (linear ? 2u : 1u); ++dy)
    for (unsigned dx = 0; dx < (linear ? 2u : 1u); ++dx) {
        unsigned sx = x + dx < r->w ? x + dx : r->w - 1;
        unsigned sy = y + dy < r->h ? y + dy : r->h - 1;
        float weight = linear ? (dx ? 0.25f : 0.75f) * (dy ? 0.25f : 0.75f) : 1;
        sum += weight * component(r->rgba + ((size_t)sy * r->w + sx) * 4, channel, srgb);
    }
    return sum * 255.0f;
}

static void read_exact(FILE *f, void *data, size_t size)
{
    if (fread(data, 1, size, f) != size) { fprintf(stderr, "invalid ASTC fixture\n"); exit(2); }
}

int main(int argc, char **argv)
{
    if ((argc != 5 && argc != 6) || (strcmp(argv[4], "nearest") && strcmp(argv[4], "linear")) ||
        (argc == 6 && strcmp(argv[5], "rgba-control"))) return 2;
    bool linear = !strcmp(argv[4], "linear"), control = argc == 6;
    setvbuf(stdout, NULL, _IONBF, 0);
    spv_dir = argv[2];
    FILE *f = fopen(argv[3], "rb");
    if (!f) return 2;
    uint32_t head[7];
    read_exact(f, head, sizeof(head));
    if (head[0] != 0x31435441 || head[1] < VK_FORMAT_ASTC_4x4_UNORM_BLOCK ||
        head[1] > VK_FORMAT_ASTC_12x12_SRGB_BLOCK || !head[2] || head[2] > 256 ||
        !head[3] || head[3] > 256 || !head[4] || head[4] > 8 || head[5] != 3 ||
        head[6] != head[4] * head[5]) return 2;
    AstcRegion regions[24] = {0};
    for (unsigned i = 0; i < head[6]; ++i) {
        AstcRegion *r = &regions[i];
        uint32_t fields[6];
        read_exact(f, fields, sizeof(fields));
        r->mip = fields[0]; r->layer = fields[1]; r->w = fields[2]; r->h = fields[3];
        r->compressed = fields[4]; r->decoded = fields[5];
        if (r->mip != i / head[5] || r->layer != i % head[5] ||
            r->w != mipdim(head[2], r->mip) || r->h != mipdim(head[3], r->mip) ||
            !r->compressed || r->compressed > r->decoded * 4 ||
            r->decoded != r->w * r->h * 4) return 2;
        r->blocks = malloc(r->compressed); r->rgba = malloc(r->decoded);
        if (!r->blocks || !r->rgba) return 2;
        read_exact(f, r->blocks, r->compressed); read_exact(f, r->rgba, r->decoded);
    }
    if (fgetc(f) != EOF) return 2;
    fclose(f);
    const bool srgb = (head[1] - VK_FORMAT_ASTC_4x4_UNORM_BLOCK) & 1;
    const VkFormat format = control ? srgb ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM
                                    : (VkFormat)head[1];
    probe_astc_ldr = !control;
    init_vulkan(argv[1]);
#define LOAD_ASTC(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n); if (!n) return 1;
    EXTRA_FUNCS(LOAD_ASTC)
#undef LOAD_ASTC
    VkPhysicalDeviceFeatures features;
    vkGetPhysicalDeviceFeatures(phys, &features);
    const VkFormatFeatureFlags required = VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT |
        VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT | VK_FORMAT_FEATURE_TRANSFER_SRC_BIT |
        VK_FORMAT_FEATURE_TRANSFER_DST_BIT;
    unsigned formats = 0;
    for (unsigned v = VK_FORMAT_ASTC_4x4_UNORM_BLOCK; v <= VK_FORMAT_ASTC_12x12_SRGB_BLOCK; ++v)
        formats += (fmt_features((VkFormat)v, false) & required) == required;
    printf("ASTC_CAP feature=%u formats=%u control=%u\n", features.textureCompressionASTC_LDR, formats, control);
    if ((fmt_features(format, false) & required) != required) {
        printf("native_astc_probe=SKIP unsupported_format=%u\n", format);
        return 3;
    }
    VkBufferImageCopy copies[24];
    VkImageCopy image_copies[24];
    size_t length = 256;
    for (unsigned i = 0; i < head[6]; ++i) {
        const AstcRegion *r = &regions[i];
        copies[i] = (VkBufferImageCopy){.bufferOffset = length,
            .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, r->mip, r->layer, 1},
            .imageExtent = {r->w, r->h, 1}};
        image_copies[i] = (VkImageCopy){.srcSubresource = copies[i].imageSubresource,
            .dstSubresource = copies[i].imageSubresource, .extent = copies[i].imageExtent};
        length = (length + (control ? r->decoded : r->compressed) + 255) & ~(size_t)255;
    }
    Buf upload = buf_new(length + 256, 0), raw = buf_new(length + 256, 0);
    memset(upload.map, 0xa5, (size_t)upload.size);
    memset(raw.map, 0xa5, (size_t)raw.size);
    for (unsigned i = 0; i < head[6]; ++i)
        memcpy(upload.map + copies[i].bufferOffset, control ? regions[i].rgba : regions[i].blocks,
               control ? regions[i].decoded : regions[i].compressed);
    Img src = img_new(format, head[2], head[3], head[4], head[5], VK_SAMPLE_COUNT_1_BIT, U_TEX | U_XFER);
    Img tex = img_new(format, head[2], head[3], head[4], head[5], VK_SAMPLE_COUNT_1_BIT, U_TEX | U_XFER);
    VkCommandBuffer cb = cb_begin();
    barrier(cb, &src, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    vkCmdCopyBufferToImage(cb, upload.buf, src.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, head[6], copies);
    barrier(cb, &src, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    barrier(cb, &tex, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    vkCmdCopyImage(cb, src.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, tex.img,
                   VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, head[6], image_copies);
    barrier(cb, &tex, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    vkCmdCopyImageToBuffer(cb, tex.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, raw.buf, head[6], copies);
    barrier(cb, &tex, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    mem_barrier(cb); finish(cb);
    unsigned failed = 0, cases = 0;
    if (memcmp(upload.map, raw.map, length + 256)) {
        printf("FAIL raw_copy_or_padding_guard\n"); ++failed;
    }
    VkSampler sampler = smp_new((SmpDesc){.filter = linear ? VK_FILTER_LINEAR : VK_FILTER_NEAREST,
        .mip = VK_SAMPLER_MIPMAP_MODE_NEAREST, .aniso = 1, .addr = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE});
    for (unsigned i = 0; i < head[6]; ++i) {
        const AstcRegion *r = &regions[i];
        VkImageViewCreateInfo vi = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
            .image = tex.img, .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = format,
            .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, head[4], r->layer, 1}};
        VkImageView view;
        VKC(vkCreateImageView(dev, &vi, NULL, &view));
        Img dst = img_new(VK_FORMAT_R8G8B8A8_UNORM, r->w, r->h, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_RT);
        VkRenderPass rp = rp_new(&(RpDesc){.ncolor = 1, .color = {dst.fmt}});
        VkFramebuffer fb = fb_new(rp, 1, &dst.view, r->w, r->h);
        PipeDesc pd = pipe_defaults(rp, "fstri.vert", "astc-native.frag", 1);
        VkPipeline pipe = pipe_new(&pd);
        Buf readback = buf_new(r->decoded + 512, 0);
        memset(readback.map, 0xa5, (size_t)readback.size);
        cb = cb_begin();
        rp_begin(cb, rp, fb, r->w, r->h, 0, NULL); rect(cb, 0, 0, r->w, r->h);
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe);
        ds_bind(cb, ds_new(view, sampler, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
        float pc[16] = {(float)r->w, (float)r->h, (float)r->mip, linear ? 1 : 0};
        push(cb, pc); vkCmdDraw(cb, 3, 1, 0, 0); vkCmdEndRenderPass(cb);
        VkBufferImageCopy copy = {.bufferOffset = 256,
            .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {r->w, r->h, 1}};
        vkCmdCopyImageToBuffer(cb, dst.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback.buf, 1, &copy);
        mem_barrier(cb); finish(cb);
        unsigned wrong = 0, guards = 0;
        float max_error = 0;
        for (unsigned y = 0; y < r->h; ++y)
        for (unsigned x = 0; x < r->w; ++x)
        for (unsigned c = 0; c < 4; ++c) {
            float error = fabsf(readback.map[256 + ((size_t)y * r->w + x) * 4 + c] -
                                expected(r, x, y, c, srgb, linear));
            if (error > max_error) max_error = error;
            wrong += error > (srgb && c < 3 ? 3.0f : 1.6f);
        }
        for (unsigned k = 0; k < 256; ++k)
            guards += readback.map[k] != 0xa5 || readback.map[256 + r->decoded + k] != 0xa5;
        printf("ASTC format=%u mip=%u layer=%u extent=%ux%u filter=%s wrong=%u guards=%u max_error=%.5f\n",
               head[1], r->mip, r->layer, r->w, r->h, argv[4], wrong, guards, max_error);
        failed += wrong != 0 || guards != 0; ++cases;
        VKC(vkResetDescriptorPool(dev, dpool, 0)); vkDestroyPipeline(dev, pipe, NULL);
        vkDestroyImageView(dev, view, NULL); vkDestroyFramebuffer(dev, fb, NULL);
        vkDestroyRenderPass(dev, rp, NULL); drop_image(&dst); drop_buffer(&readback);
    }
    vkDestroySampler(dev, sampler, NULL); drop_image(&src); drop_image(&tex);
    drop_buffer(&upload); drop_buffer(&raw); vkDestroyDevice(dev, NULL);
    for (unsigned i = 0; i < head[6]; ++i) { free(regions[i].blocks); free(regions[i].rgba); }
    printf("native_astc_probe=%s cases=%u failed=%u control=%u\n", failed ? "FAIL" : "PASS", cases, failed, control);
    return failed != 0;
}
