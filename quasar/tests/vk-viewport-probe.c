/* SPDX-License-Identifier: MIT */
#define main quasar_scenes_main
#include "../tools/vk-scenes.c"
#undef main

int main(int argc, char **argv)
{
    if (argc != 4) return 2;
    spv_dir = argv[2]; out_dir = argv[3]; scene_name = "viewport";
    init_vulkan(argv[1]);
    for (unsigned repeat = 0; repeat < 2; repeat++) {
        Target t = target_begin(VK_FORMAT_R8G8B8A8_UNORM, 64, 64);
        PipeDesc d = pipe_defaults(t.rp, "inline-fragment-state.vert", "inline-fragment-state.frag", 1);
        vkCmdBindPipeline(t.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&d));
        VkViewport vp = {0, 0, 32, 64, 0, 1};
        float pc[16] = {0, 0, 0, 0, 0.25f, 0.5f, 0.75f, 1.0f};
        vkCmdSetViewport(t.cb, 0, 1, &vp);
        if (repeat) vkCmdSetViewport(t.cb, 0, 1, &vp);
        push(t.cb, pc); vkCmdDraw(t.cb, 3, 1, 0, 0);
        vp.x = 32;
        vkCmdSetViewport(t.cb, 0, 1, &vp);
        if (repeat) vkCmdSetViewport(t.cb, 0, 1, &vp);
        pc[4] = 0.75f; pc[5] = 0.25f; pc[6] = 0.5f;
        push(t.cb, pc); vkCmdDraw(t.cb, 3, 1, 0, 0);
        target_end(&t, repeat ? "repeated" : "single");
    }
    return 0;
}
