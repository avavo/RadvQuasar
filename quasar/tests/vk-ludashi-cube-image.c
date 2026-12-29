/* SPDX-License-Identifier: MIT */
/* Read back the cube profiles using separately compiled upstream shaders. */
#define main quasar_scenes_main
#include "../tools/vk-scenes.c"
#undef main
#include <math.h>

int main(int argc, char **argv)
{
    if (argc != 4) return 2;
    spv_dir = argv[2]; out_dir = argv[3]; scene_name = "cube";
    init_vulkan(argv[1]);
    const unsigned draws[] = {8, 3, 5}, instances[] = {48, 12, 24};
    const unsigned columns[] = {8, 4, 6}, steps[] = {0, 8, 4};
    const char *tags[] = {"geometry", "shading", "balanced"};
    for (unsigned p = 0; p < 3; p++) {
        Img color = img_new(VK_FORMAT_R8G8B8A8_UNORM, 640, 640, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_RT);
        Img depth = img_new(VK_FORMAT_D16_UNORM, 640, 640, 1, 1, VK_SAMPLE_COUNT_1_BIT,
                            VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT);
        RpDesc desc = {.ncolor = 1, .color = {VK_FORMAT_R8G8B8A8_UNORM}, .depth = VK_FORMAT_D16_UNORM,
                       .depth_final = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
        VkRenderPass rp = rp_new(&desc);
        VkImageView views[] = {color.view, depth.view};
        VkFramebuffer fb = fb_new(rp, 2, views, 640, 640);
        PipeDesc pd = pipe_defaults(rp, "ludashi-cube.vert", "ludashi-cube.frag", 1);
        pd.depth_test = pd.depth_write = true; pd.depth_op = VK_COMPARE_OP_LESS_OR_EQUAL;
        VkPipeline pipe = pipe_new(&pd);
        VkCommandBuffer cb = cb_begin();
        VkClearValue clear[2] = {{.color = {{0.02f, 0.03f, 0.055f, 1}}}, {.depthStencil = {1, 0}}};
        rp_begin(cb, rp, fb, 640, 640, 2, clear); rect(cb, 0, 0, 640, 640);
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe);
        for (unsigned j = 0; j < draws[p]; j++) {
            float a = 0.65f + (float)j * 0.047f;
            float pc[8] = {cosf(a), sinf(a), cosf(a * 0.75f), sinf(a * 0.75f), 0,
                           (float)steps[p], (float)columns[p], (float)instances[p]};
            vkCmdPushConstants(cb, playout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
                               0, sizeof(pc), pc);
            vkCmdDraw(cb, 36, instances[p], 0, 0);
        }
        vkCmdEndRenderPass(cb); cb_submit(cb);
        dump_img(tags[p], &color, VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    }
    return 0;
}
