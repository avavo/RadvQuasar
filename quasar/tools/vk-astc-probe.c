#include <math.h>
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#define QUASAR_IMAGE_MEMORY_NO_MAIN
#include "vk-image-memory-probe.c"
#pragma clang diagnostic pop

static void read_exact(const char *path, void *data, size_t size)
{
    FILE *file = fopen(path, "rb");
    if (!file) { perror(path); exit(2); }
    size_t count = fread(data, 1, size, file);
    int extra = fgetc(file), error = ferror(file), closed = fclose(file);
    if (count != size || extra != EOF || error || closed) { fprintf(stderr, "Invalid input size: %s\n", path); exit(2); }
}

int main(int argc, char **argv)
{
    if (argc != 5 && argc != 6) { fprintf(stderr, "usage: %s <driver|system> <spv-dir> <64x128.astc> <arm-decoded.rgba> [srgb]\n", argv[0]); return 2; }
    bool srgb = argc == 6 && !strcmp(argv[5], "srgb");
    if (argc == 6 && !srgb) return 2;
    VkFormat format = srgb ? VK_FORMAT_ASTC_4x4_SRGB_BLOCK : VK_FORMAT_ASTC_4x4_UNORM_BLOCK;
    const size_t payload_size = 512 * 16, pixel_size = 64 * 128 * 4;
    uint8_t *compressed = malloc(payload_size + 16), *expected = malloc(pixel_size);
    if (!compressed || !expected) return 2;
    read_exact(argv[3], compressed, payload_size + 16);
    const uint8_t header[16] = {0x13,0xab,0xa1,0x5c,4,4,1,64,0,0,128,0,0,1,0,0};
    if (memcmp(compressed, header, 16)) { fprintf(stderr, "Expected ASTC 4x4 64x128x1\n"); return 2; }
    read_exact(argv[4], expected, pixel_size);
    if (srgb) {
        for (size_t i = 0; i < pixel_size; i++) {
            if (i % 4 == 3) continue;
            float s = expected[i] / 255.0f;
            float linear = s <= 0.04045f ? s / 12.92f : powf((s + 0.055f) / 1.055f, 2.4f);
            expected[i] = (uint8_t)lroundf(linear * 255.0f);
        }
    }
    probe_astc_ldr = true;
    spv_dir = argv[2];
    init_vulkan(argv[1]);
#define LOAD_EXTRA(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n); if (!n) return 2;
    EXTRA_FUNCS(LOAD_EXTRA)
#undef LOAD_EXTRA
    if (!feats.textureCompressionASTC_LDR) { printf("astc_probe=UNSUPPORTED no_submit=1\n"); return 3; }
    VkFormatProperties fp;
    vkGetPhysicalDeviceFormatProperties(phys, format, &fp);
    if (!(fp.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT)) { printf("astc_probe=UNSUPPORTED no_submit=1\n"); return 3; }
    Buf upload = buf_new(payload_size + 512, 0), readback = buf_new(pixel_size + 512, 0);
    memcpy(upload.map + 256, compressed + 16, payload_size);
    Img texture = img_new(format, 64, 128, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_TEX);
    VkCommandBuffer cb = cb_begin();
    barrier(cb, &texture, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkBufferImageCopy copy = {.bufferOffset = 256, .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT,0,0,1}, .imageExtent = {64,128,1}};
    vkCmdCopyBufferToImage(cb, upload.buf, texture.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
    barrier(cb, &texture, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    finish(cb);
    VkSampler sampler = smp_simple(VK_FILTER_NEAREST);
    Target target = target_begin(VK_FORMAT_R8G8B8A8_UNORM, 64, 128);
    PipeDesc pd = pipe_defaults(target.rp, "fstri.vert", "tex.frag", 1);
    VkPipeline pipeline = pipe_new(&pd);
    vkCmdBindPipeline(target.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    ds_bind(target.cb, ds_new(texture.view, sampler, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
    float pc[16] = {0,0,1.0f/64,1.0f/128};
    push(target.cb, pc);
    vkCmdDraw(target.cb, 3, 1, 0, 0);
    vkCmdEndRenderPass(target.cb);
    finish(target.cb);
    read_image(&target.rt, &readback, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    unsigned wrong = 0, guards = 0, max_error = 0;
    for (size_t i = 0; i < pixel_size; i++) {
        unsigned error = abs((int)expected[i] - (int)readback.map[256+i]);
        wrong += error > 1;
        if (error > max_error) max_error = error;
    }
    for (size_t i = 0; i < 256; i++) guards += readback.map[i] != 0xa5 || readback.map[256+pixel_size+i] != 0xa5;
    printf("astc_probe=%s blocks=512 texels=8192 wrong=%u max_error=%u guard_violations=%u gpu_tested=1 srgb=%d\n", wrong || guards ? "FAIL" : "PASS", wrong, max_error, guards, srgb);
    return wrong || guards ? 1 : 0;
}
