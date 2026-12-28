/* SPDX-License-Identifier: MIT */
#define main quasar_scenes_main
#include "../tools/vk-scenes.c"
#undef main
int main(int argc, char **argv) {
    if (argc != 4) return 2;
    spv_dir = argv[2]; out_dir = argv[3]; scene_name = "inline";
    init_vulkan(argv[1]);
    for (unsigned variant = 0; variant < 2; variant++) {
        Target t = target_begin(VK_FORMAT_R8G8B8A8_UNORM, 64, 64);
        PipeDesc d = pipe_defaults(t.rp, "inline-fragment-state.vert", "inline-fragment-state.frag", 1);
        vkCmdBindPipeline(t.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&d));
        float pc[16] = {-0.5f, 0, 0, 0, 0.25f, 0.5f, 0.75f, 1.0f};
        push(t.cb, pc); vkCmdDraw(t.cb, 3, 1, 0, 0);
        pc[0] = 0.5f;
        push(t.cb, pc); vkCmdDraw(t.cb, 3, 1, 0, 0);
        if (variant) {
            pc[4] = 0.75f; pc[5] = 0.25f; pc[6] = 0.5f;
            push(t.cb, pc); vkCmdDraw(t.cb, 3, 1, 0, 0);
        }
        target_end(&t, variant ? "changed" : "stable");
    }
    return 0;
}
