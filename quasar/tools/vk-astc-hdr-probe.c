#include <math.h>
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#define QUASAR_IMAGE_MEMORY_NO_MAIN
#include "vk-image-memory-probe.c"
#pragma clang diagnostic pop

int main(int argc, char **argv)
{
    if (argc != 4) return 2;
    bool request_hdr = !strcmp(argv[3], "hdr");
    VkFormat format = request_hdr || !strcmp(argv[3], "hdrraw") ? VK_FORMAT_ASTC_4x4_SFLOAT_BLOCK : VK_FORMAT_ASTC_4x4_UNORM_BLOCK;
    const unsigned width = 16, height = 16;
    const uint16_t colours[4][4] = {
        {0x3c00, 0x4000, 0x4400, 0x3c00},
        {0x1000, 0x0400, 0x3800, 0x3c00},
        {0x4c00, 0x6400, 0x7bff, 0x3c00},
        {0x3400, 0x4200, 0x5000, 0x3c00}
    };
    spv_dir = argv[2];
    probe_astc_ldr = true;
    VkPhysicalDeviceVulkan13Features hdr = {.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, .textureCompressionASTC_HDR=VK_TRUE};
    if (request_hdr) probe_device_features = &hdr;
    init_vulkan(argv[1]);
#define LOAD_EXTRA(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n); if (!n) return 2;
    EXTRA_FUNCS(LOAD_EXTRA)
#undef LOAD_EXTRA
    VkFormatProperties fp;
    vkGetPhysicalDeviceFormatProperties(phys, format, &fp);
    if (!(fp.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT)) {
        printf("astc_hdr_probe=UNSUPPORTED no_submit=1 format=%u\n", format);
        return 3;
    }
    Buf upload = buf_new(16 * 16 + 512, 0), readback = buf_new(width * height * 16 + 512, 0);
    for (unsigned b = 0; b < 16; b++) {
        uint32_t block[4] = {0xfffffffc, 0xffffffff, 0, 0};
        block[2] = colours[b % 4][0] | (uint32_t)colours[b % 4][1] << 16;
        block[3] = colours[b % 4][2] | (uint32_t)colours[b % 4][3] << 16;
        memcpy(upload.map + 256 + b * 16, block, 16);
    }
    Img texture = img_new(format, width, height, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_TEX);
    VkCommandBuffer cb = cb_begin();
    barrier(cb, &texture, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkBufferImageCopy copy = {.bufferOffset=256, .imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1}, .imageExtent={width,height,1}};
    vkCmdCopyBufferToImage(cb, upload.buf, texture.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
    barrier(cb, &texture, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    finish(cb);
    VkSampler sampler = smp_simple(VK_FILTER_NEAREST);
    Target target = target_begin(VK_FORMAT_R32G32B32A32_SFLOAT, width, height);
    PipeDesc pd = pipe_defaults(target.rp, "fstri.vert", "tex.frag", 1);
    VkPipeline pipeline = pipe_new(&pd);
    vkCmdBindPipeline(target.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    ds_bind(target.cb, ds_new(texture.view, sampler, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
    float pc[16] = {0,0,1.0f/width,1.0f/height};
    push(target.cb, pc);
    vkCmdDraw(target.cb, 3, 1, 0, 0);
    vkCmdEndRenderPass(target.cb);
    finish(target.cb);
    read_image(&target.rt, &readback, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    unsigned wrong = 0, guards = 0;
    for (unsigned y = 0; y < height; y++) for (unsigned x = 0; x < width; x++) {
        unsigned b = y / 4 * 4 + x / 4;
        for (unsigned c = 0; c < 4; c++) {
            float actual;
            memcpy(&actual, readback.map + 256 + (y * width + x) * 16 + c * 4, 4);
            uint16_t bits = colours[b % 4][c];
            unsigned exponent = bits >> 10 & 31, mantissa = bits & 1023;
            float expected = exponent ? ldexpf(1 + mantissa / 1024.0f, (int)exponent - 15) : ldexpf(mantissa / 1024.0f, -14);
            wrong += !isfinite(actual) || actual != expected;
            if (x % 4 == 0 && y == 0) printf("HDR block=%u channel=%u expected=%g actual=%g\n", b, c, expected, actual);
        }
    }
    for (unsigned i = 0; i < 256; i++) guards += readback.map[i] != 0xa5 || readback.map[256 + width * height * 16 + i] != 0xa5;
    printf("astc_hdr_probe=%s wrong=%u guard_violations=%u format=%u gpu_tested=1\n", wrong || guards ? "FAIL" : "PASS", wrong, guards, format);
    return wrong || guards ? 1 : 0;
}
