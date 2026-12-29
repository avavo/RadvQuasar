/* SPDX-License-Identifier: MIT */
#define main quasar_scenes_main
#include "../tools/vk-scenes.c"
#undef main

int main(int argc, char **argv)
{
    if (argc != 4) return 2;
    spv_dir = argv[2]; out_dir = argv[3]; scene_name = "fma";
    init_vulkan(argv[1]);
    const char *fragments[] = {"fma-precise.frag", "fma-relaxed.frag"};
    for (unsigned i = 0; i < 2; i++) {
        Target t = target_begin(VK_FORMAT_R8G8B8A8_UNORM, 16, 16);
        PipeDesc d = pipe_defaults(t.rp, "fma-probe.vert", fragments[i], 1);
        vkCmdBindPipeline(t.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&d));
        /* Separate multiply and add produce 0x33800000. A fused operation
         * produces 0x337ffffc. NoContraction must preserve the former.
         */
        float pc[16] = {0x1.000002p0f, 0x1.fffffcp-1f, -0x1.fffffep-1f};
        push(t.cb, pc); vkCmdDraw(t.cb, 3, 1, 0, 0);
        target_end(&t, i ? "relaxed" : "precise");
    }
    return 0;
}
