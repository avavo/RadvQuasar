/* Quasar: VK_NV_shader_subgroup_partitioned in fragment shaders. vkd3d-proton maps D3D12
 * WaveMatch / WaveMultiPrefix* to it when the driver reports the PARTITIONED subgroup bit.
 *
 *   vk-partition-probe <icd.so|system> <spv_dir>
 *
 * Draws partition-check.frag full screen: each pixel checks the partition, partitioned reduce,
 * scans and max against references built from plain ballots, and writes green (match) or red. */
#define main quasar_scenes_main
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#pragma clang diagnostic ignored "-Wunused-but-set-variable"
#pragma clang diagnostic ignored "-Wunused-function"
#include "vk-scenes.c"
#pragma clang diagnostic pop
#undef main

int main(int argc, char **argv)
{
    if (argc < 3) return 2;
    setvbuf(stdout, NULL, _IONBF, 0);
    spv_dir = argv[2];
    probe_api_version = VK_API_VERSION_1_3;
    static const char *const exts[] = {"VK_NV_shader_subgroup_partitioned"};
    probe_device_extensions = exts;
    probe_device_extension_count = 1;
    init_vulkan(argv[1]);

    const uint32_t w = 128, h = 128;
    unsigned total_bad = 0;
    for (unsigned seed = 0; seed < 4; seed++) {
        Target t = target_begin(VK_FORMAT_R8G8B8A8_UNORM, w, h);
        PipeDesc pd = pipe_defaults(t.rp, "fstri.vert", "partition-check.frag", 1);
        vkCmdBindPipeline(t.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pd));
        float pc[16] = {0};
        pc[4] = (float)seed;
        push(t.cb, pc);
        vkCmdDraw(t.cb, 3, 1, 0, 0);
        vkCmdEndRenderPass(t.cb);
        Buf rb = buf_new((VkDeviceSize)w * h * 4, 0);
        VkBufferImageCopy copy = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {w, h, 1}};
        vkCmdCopyImageToBuffer(t.cb, t.rt.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rb.buf, 1, &copy);
        mem_barrier(t.cb);
        cb_submit(t.cb);
        unsigned red = 0, green = 0, other = 0;
        for (uint32_t i = 0; i < w * h; i++) {
            const uint8_t *p = (const uint8_t *)rb.map + i * 4;
            if (p[0] > 200 && p[1] < 50) red++;
            else if (p[1] > 200 && p[0] < 50) green++;
            else other++;
        }
        printf("PARTITIONCASE seed=%u result=%s green=%u red=%u other=%u\n", seed, red || other ? "FAIL" : "PASS",
               green, red, other);
        total_bad += red + other;
    }
    printf("partition_probe=%s\n", total_bad ? "FAIL" : "PASS");
    return total_bad ? 1 : 0;
}
