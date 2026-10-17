/* SPDX-License-Identifier: MIT */
#define QUASAR_IMAGE_MEMORY_NO_MAIN
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#include "vk-image-memory-probe.c"
#pragma clang diagnostic pop
#include <math.h>

static void check_gather_features(void)
{
    VkPhysicalDeviceFeatures supported;
    vkGetPhysicalDeviceFeatures(phys, &supported);
    feats.shaderImageGatherExtended = supported.shaderImageGatherExtended;
    PFN_vkGetPhysicalDeviceFeatures2 query = (PFN_vkGetPhysicalDeviceFeatures2)gipa(inst, "vkGetPhysicalDeviceFeatures2");
    VkPhysicalDeviceShaderDemoteToHelperInvocationFeatures demote = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_DEMOTE_TO_HELPER_INVOCATION_FEATURES};
    VkPhysicalDeviceFeatures2 f = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &demote};
    if (!query) exit(3);
    query(phys, &f);
    if (!demote.shaderDemoteToHelperInvocation || !supported.shaderImageGatherExtended) {
        printf("texture_gather_probe=SKIP unsupported_features\n"); exit(3);
    }
}

static float source_value(unsigned kind, int x, int y, unsigned channel)
{
    x = x < 0 ? 0 : x >= 13 ? 12 : x;
    y = y < 0 ? 0 : y >= 9 ? 8 : y;
    if (kind == 4) return ((x + 3 * y) % 15 + 1) / 16.0f;
    unsigned byte = ((unsigned)x * 17 + (unsigned)y * 29 + channel * 53 + 11) & 255;
    if (kind == 3) return (float)byte;
    float value = byte / 255.0f;
    if (kind == 2) value = (float)(_Float16)value;
    if (kind == 1 && channel < 3)
        value = value <= 0.04045f ? value / 12.92f : powf((value + 0.055f) / 1.055f, 2.4f);
    return value;
}

int main(int argc, char **argv)
{
    if (argc != 4) return 2;
    const char *names[] = {"rgba8", "srgb8", "rgba16f", "uint8", "depth"};
    unsigned kind = 0;
    for (; kind < ARRAY_LEN(names) && strcmp(names[kind], argv[3]); ++kind) {}
    if (kind == ARRAY_LEN(names)) return 2;
    const VkFormat formats[] = {VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R8G8B8A8_SRGB,
        VK_FORMAT_R16G16B16A16_SFLOAT, VK_FORMAT_R8G8B8A8_UINT, VK_FORMAT_D32_SFLOAT};
    spv_dir = argv[2]; setvbuf(stdout, NULL, _IONBF, 0);
    probe_api_version = VK_API_VERSION_1_3;
    probe_check_device_capabilities = check_gather_features;
    VkPhysicalDeviceShaderDemoteToHelperInvocationFeatures demote = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_DEMOTE_TO_HELPER_INVOCATION_FEATURES,
        .shaderDemoteToHelperInvocation = VK_TRUE};
    probe_device_features = &demote;
    init_vulkan(argv[1]);
#define LOAD_GATHER(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n); if (!n) return 1;
    EXTRA_FUNCS(LOAD_GATHER)
#undef LOAD_GATHER
    VkFormat format = formats[kind];
    if (!(fmt_features(format, false) & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT) ||
        !(fmt_features(VK_FORMAT_R32G32B32A32_SFLOAT, false) & VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT)) {
        printf("texture_gather_probe=SKIP unsupported_format\n"); return 3;
    }
    size_t texel = kind == 2 ? 8 : 4;
    Buf data = buf_new(13 * 9 * texel, 0);
    for (unsigned y = 0; y < 9; ++y)
    for (unsigned x = 0; x < 13; ++x)
    for (unsigned c = 0; c < (kind == 4 ? 1u : 4u); ++c) {
        size_t offset = ((size_t)y * 13 + x) * texel;
        if (kind == 4) { float value = source_value(kind, x, y, c); memcpy(data.map + offset, &value, 4); }
        else if (kind == 2) { _Float16 value = (_Float16)source_value(kind, x, y, c); memcpy(data.map + offset + c * 2, &value, 2); }
        else data.map[offset + c] = (x * 17 + y * 29 + c * 53 + 11) & 255;
    }
    Img src = img_new(format, 13, 9, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_TEX);
    VkCommandBuffer cb = cb_begin();
    barrier(cb, &src, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkBufferImageCopy upload = {.imageSubresource = {src.aspect, 0, 0, 1}, .imageExtent = {13, 9, 1}};
    vkCmdCopyBufferToImage(cb, data.buf, src.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &upload);
    barrier(cb, &src, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL); finish(cb);
    VkSampler sampler = smp_new((SmpDesc){.filter = VK_FILTER_NEAREST, .mip = VK_SAMPLER_MIPMAP_MODE_NEAREST,
        .addr = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE, .compare = kind == 4, .cop = VK_COMPARE_OP_LESS});
    const unsigned width = 48, height = 40;
    unsigned failed = 0, cases = 0;
    for (unsigned component = 0; component < (kind == 4 ? 1u : 4u); ++component)
    for (unsigned offset = 0; offset < 2; ++offset)
    for (unsigned cut = 0; cut < 2; ++cut) {
        Img dst = img_new(VK_FORMAT_R32G32B32A32_SFLOAT, width, height, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_RT);
        VkRenderPass rp = rp_new(&(RpDesc){.ncolor = 1, .color = {dst.fmt}});
        VkFramebuffer fb = fb_new(rp, 1, &dst.view, width, height);
        char shader_name[80]; snprintf(shader_name, sizeof(shader_name), "gather-%u-%u-%u-%u.frag", kind, component, offset, cut);
        PipeDesc pd = pipe_defaults(rp, "fstri.vert", shader_name, 1);
        VkPipeline pipe = pipe_new(&pd);
        Buf rb = buf_new((size_t)width * height * 16 + 512, 0);
        memset(rb.map, 0xa5, (size_t)rb.size);
        cb = cb_begin();
        VkClearValue clear = {.color.float32 = {-1, -1, -1, -1}};
        rp_begin(cb, rp, fb, width, height, 1, &clear); rect(cb, 0, 0, width, height);
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe);
        ds_bind(cb, ds_new(src.view, sampler, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
        vkCmdDraw(cb, 3, 1, 0, 0); vkCmdEndRenderPass(cb);
        VkBufferImageCopy read = {.bufferOffset = 256,
            .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {width, height, 1}};
        vkCmdCopyImageToBuffer(cb, dst.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rb.buf, 1, &read);
        mem_barrier(cb); finish(cb);
        unsigned wrong = 0, guards = 0;
        float max_error = 0;
        const int dx[] = {0, 1, 1, 0}, dy[] = {1, 1, 0, 0};
        for (unsigned y = 0; y < height; ++y)
        for (unsigned x = 0; x < width; ++x)
        for (unsigned c = 0; c < 4; ++c) {
            float actual; memcpy(&actual, rb.map + 256 + (((size_t)y * width + x) * 4 + c) * 4, 4);
            int sx = (int)floorf(x * 0.5f - 1.75f) + dx[c] + (int)offset;
            int sy = (int)floorf(y * 0.5f - 0.25f) + dy[c] - (int)offset;
            float want = source_value(kind, sx, sy, component);
            if (kind == 4) want = 0.4375f < want;
            if (cut && ((x ^ y) & 1) == 0) want = -1;
            float error = fabsf(actual - want);
            if (error > max_error) max_error = error;
            wrong += !isfinite(actual) || error > (kind == 1 ? 0.003f : 0.0001f);
        }
        for (unsigned k = 0; k < 256; ++k)
            guards += rb.map[k] != 0xa5 || rb.map[rb.size - 256 + k] != 0xa5;
        printf("GATHER kind=%s component=%u offset=%u demote=%u wrong=%u guards=%u max_error=%.7f\n",
               names[kind], component, offset, cut, wrong, guards, max_error);
        ++cases; failed += wrong != 0 || guards != 0;
        VKC(vkResetDescriptorPool(dev, dpool, 0)); vkDestroyPipeline(dev, pipe, NULL);
        vkDestroyFramebuffer(dev, fb, NULL); vkDestroyRenderPass(dev, rp, NULL); drop_image(&dst); drop_buffer(&rb);
    }
    vkDestroySampler(dev, sampler, NULL); drop_image(&src); drop_buffer(&data); vkDestroyDevice(dev, NULL);
    printf("texture_gather_probe=%s cases=%u failed=%u\n", failed ? "FAIL" : "PASS", cases, failed);
    return failed != 0;
}
