#define main quasar_scenes_main
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#pragma clang diagnostic ignored "-Wunused-but-set-variable"
#pragma clang diagnostic ignored "-Wunused-function"
#include "vk-scenes.c"
#pragma clang diagnostic pop
#undef main
#include <math.h>

#define BARY_FUNCS(X) X(vkCreateFence) X(vkWaitForFences) X(vkDestroyFence) X(vkDestroyPipeline) \
    X(vkDestroyFramebuffer) X(vkDestroyRenderPass) X(vkDestroyImageView) X(vkDestroyImage) \
    X(vkDestroyBuffer) X(vkUnmapMemory) X(vkFreeMemory) X(vkDestroyDevice)
#define BARY_DECL(n) static PFN_##n n;
BARY_FUNCS(BARY_DECL)

static void submit_bounded(VkCommandBuffer cb)
{
    VKC(vkEndCommandBuffer(cb));
    VkFenceCreateInfo fci = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VkFence fence;
    VKC(vkCreateFence(dev, &fci, NULL, &fence));
    VkSubmitInfo submit = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cb};
    VKC(vkQueueSubmit(queue, 1, &submit, fence));
    VKC(vkWaitForFences(dev, 1, &fence, VK_TRUE, UINT64_C(5000000000)));
    vkDestroyFence(dev, fence, NULL);
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc != 6 || (strcmp(argv[3], "nv") && strcmp(argv[3], "khr")) ||
        (strcmp(argv[4], "compile") && strcmp(argv[4], "gpu"))) return 2;
    const bool nv = !strcmp(argv[3], "nv");
    const bool gpu = !strcmp(argv[4], "gpu");
    spv_dir = argv[2];
    const char *extensions[] = {nv ? VK_NV_FRAGMENT_SHADER_BARYCENTRIC_EXTENSION_NAME : VK_KHR_FRAGMENT_SHADER_BARYCENTRIC_EXTENSION_NAME};
    VkPhysicalDeviceFragmentShaderBarycentricFeaturesKHR barycentric = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADER_BARYCENTRIC_FEATURES_KHR, .fragmentShaderBarycentric = VK_TRUE};
    probe_device_extensions = extensions;
    probe_device_extension_count = 1;
    probe_device_features = &barycentric;
    init_vulkan(argv[1]);
#define BARY_LOAD(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n); if (!n) return 1;
    BARY_FUNCS(BARY_LOAD)
    const uint32_t width = 16, height = 16;
    const size_t bytes = width * height * 4 * sizeof(float);
    VkFormatProperties format;
    vkGetPhysicalDeviceFormatProperties(phys, VK_FORMAT_R32G32B32A32_SFLOAT, &format);
    if (!(format.optimalTilingFeatures & VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT)) return 3;
    Img target = img_new(VK_FORMAT_R32G32B32A32_SFLOAT, width, height, 1, 1, VK_SAMPLE_COUNT_1_BIT,
        U_RT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
    RpDesc description = {.ncolor = 1, .color = {target.fmt}, .color_final = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL};
    VkRenderPass rp = rp_new(&description);
    VkFramebuffer fb = fb_new(rp, 1, &target.view, width, height);
    PipeDesc pd = pipe_defaults(rp, "barycentric-alias.vert", nv ? "barycentric-nv.frag" : "barycentric-khr.frag", 1);
    VkPipeline pipeline = pipe_new(&pd);
    if (!gpu) {
        printf("barycentric_probe=PASS alias=%s pipeline_compiled=1 gpu_submits=0\n", nv ? "NV" : "KHR");
    } else {
        unsigned wrong = 0, guards = 0;
        FILE *output = fopen(argv[5], "wb");
        if (!output) return 1;
        for (int mode = 0; mode < 4; mode++) {
            VkClearValue clear = {.color = {.float32 = {-9,-9,-9,-9}}};
            VkCommandBuffer cb = cb_begin();
            rp_begin(cb, rp, fb, width, height, 1, &clear);
            rect(cb, 0, 0, width, height);
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
            float push_constants[16] = {0};
            memcpy(push_constants, &mode, sizeof(mode));
            push(cb, push_constants);
            vkCmdDraw(cb, 3, 1, 0, 0);
            vkCmdEndRenderPass(cb);
            submit_bounded(cb);
            Buf readback = buf_new(bytes + 512, 0);
            memset(readback.map, 0xa5, bytes + 512);
            cb = cb_begin();
            VkBufferImageCopy region = {.bufferOffset = 256, .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},
                .imageExtent = {width,height,1}};
            vkCmdCopyImageToBuffer(cb, target.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback.buf, 1, &region);
            mem_barrier(cb);
            submit_bounded(cb);
            for (unsigned i = 0; i < 256; i++) guards += readback.map[i] != 0xa5 || readback.map[256 + bytes + i] != 0xa5;
            const float *pixels = (const float *)(readback.map + 256);
            for (unsigned y = 0; y < height; y++) for (unsigned x = 0; x < width; x++) {
                const float l1 = (x + 0.5f) / 32.0f, l2 = (y + 0.5f) / 32.0f;
                const float linear[3] = {1-l1-l2, l1, l2};
                const float sum = linear[0] + linear[1]/2 + linear[2]/4;
                const float smooth[3] = {linear[0]/sum, linear[1]/(2*sum), linear[2]/(4*sum)};
                const float values[3][3] = {{.125f,.25f,.5f},{.875f,.125f,.25f},{.25f,.75f,.125f}};
                float expected[4] = {0,0,0,1};
                for (unsigned c = 0; c < 3; c++) {
                    if (mode == 0) expected[c] = smooth[c];
                    else if (mode == 1) expected[c] = linear[c];
                    else if (mode == 2) expected[c] = smooth[0]*values[0][c] + smooth[1]*values[1][c] + smooth[2]*values[2][c];
                    else expected[c] = values[x % 3][c];
                }
                for (unsigned c = 0; c < 4; c++) {
                    const float actual = pixels[(y * width + x) * 4 + c];
                    if (!isfinite(actual) || fabsf(actual - expected[c]) > 0.00002f) {
                        if (wrong < 4) printf("MISMATCH mode=%d x=%u y=%u channel=%u expected=%.9g actual=%.9g\n", mode,x,y,c,expected[c],actual);
                        wrong++;
                    }
                }
            }
            if (fwrite(pixels, 1, bytes, output) != bytes) return 1;
            vkUnmapMemory(dev, readback.mem);
            vkDestroyBuffer(dev, readback.buf, NULL);
            vkFreeMemory(dev, readback.mem, NULL);
        }
        if (fclose(output)) return 1;
        printf("barycentric_probe=%s alias=%s modes=4 pixels=1024 wrong=%u guard_violations=%u gpu_tested=1 game_tested=0\n",
            wrong || guards ? "FAIL" : "PASS", nv ? "NV" : "KHR", wrong, guards);
        if (wrong || guards) return 1;
    }
    vkDestroyPipeline(dev, pipeline, NULL);
    vkDestroyFramebuffer(dev, fb, NULL);
    vkDestroyRenderPass(dev, rp, NULL);
    vkDestroyImageView(dev, target.view, NULL);
    vkDestroyImage(dev, target.img, NULL);
    vkFreeMemory(dev, target.mem, NULL);
    vkDestroyDevice(dev, NULL);
    return 0;
}
