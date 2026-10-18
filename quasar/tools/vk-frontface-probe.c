/* Quasar: gl_FrontFacing on two-sided (cull NONE) draws. The Xclipse 940 port sets
 * SPI_PS_IN_CONTROL... FRONT_FACE_ALL_BITS=1 like the Samsung driver, while ACO reads the face VGPR
 * as a float +-1.0 (fsign optimisation). Hair/beard cards are double-sided.
 *   vk-frontface-probe <icd.so|system> <spv_dir>
 * Cell 0 is back-facing after the Vulkan Y flip, expected (0,255,255).
 * Cell 1 is front-facing, expected (255,255,255). */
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
    init_vulkan(argv[1]);
    const uint32_t c = 32, w = 2 * c, h = c;
    Target t = target_begin(VK_FORMAT_R8G8B8A8_UNORM, w, h);
    for (uint32_t i = 0; i < 2; i++) {
        PipeDesc pd = pipe_defaults(t.rp, "fstri.vert", "frontface.frag", 1);
        pd.cull = VK_CULL_MODE_NONE;
        pd.front = i ? VK_FRONT_FACE_CLOCKWISE : VK_FRONT_FACE_COUNTER_CLOCKWISE;
        rect(t.cb, (int32_t)(i * c), 0, c, c);
        vkCmdBindPipeline(t.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pd));
        float pc[16] = {0};
        push(t.cb, pc);
        vkCmdDraw(t.cb, 3, 1, 0, 0);
    }
    vkCmdEndRenderPass(t.cb);
    Buf rb = buf_new((VkDeviceSize)w * h * 4, 0);
    VkBufferImageCopy copy = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {w, h, 1}};
    vkCmdCopyImageToBuffer(t.cb, t.rt.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rb.buf, 1, &copy);
    mem_barrier(t.cb);
    cb_submit(t.cb);
    unsigned bad = 0;
    for (uint32_t i = 0; i < 2; i++) {
        const uint8_t *p = (const uint8_t *)rb.map + ((size_t)(c / 2) * w + i * c + c / 2) * 4;
        const bool ok = p[0] == (i ? 255 : 0) && p[1] == 255 && p[2] == 255;
        bad += !ok;
        printf("FRONTFACECASE face=%s result=%s rgba=(%u,%u,%u,%u)\n", i ? "front" : "back", ok ? "PASS" : "FAIL",
               p[0], p[1], p[2], p[3]);
    }
    printf("frontface_probe=%s\n", bad ? "FAIL" : "PASS");
    return bad ? 1 : 0;
}
