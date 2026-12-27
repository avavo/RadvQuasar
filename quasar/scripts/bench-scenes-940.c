/* Offscreen Vulkan frame timings. The wall time includes command recording,
 * submission and queue completion. GPU time uses timestamp queries.
 */
#define main quasar_scenes_main
#include "../tools/vk-scenes.c"
#undef main
#include <time.h>

static double clock_ms(clockid_t clock_id)
{
    struct timespec t;
    if (clock_gettime(clock_id, &t)) {
        perror("clock_gettime");
        exit(1);
    }
    return (double)t.tv_sec * 1000.0 + (double)t.tv_nsec / 1000000.0;
}

int main(int argc, char **argv)
{
    if (argc != 5 || (strcmp(argv[3], "draw") && strcmp(argv[3], "stable") && strcmp(argv[3], "fill"))) {
        fprintf(stderr, "usage: bench <icd.so|system> <spv_dir> <draw|stable|fill> <frames>\n");
        return 2;
    }
    int frames = atoi(argv[4]);
    if (frames < 1 || frames > 1000) return 2;
    spv_dir = argv[2];
    init_vulkan(argv[1]);

#define LOAD_BENCH(type, name) \
    type name = (type)vkGetDeviceProcAddr(dev, #name); \
    if (!name) { fprintf(stderr, "Missing %s\n", #name); return 1; }
    LOAD_BENCH(PFN_vkCreateQueryPool, vkCreateQueryPool)
    LOAD_BENCH(PFN_vkCmdResetQueryPool, vkCmdResetQueryPool)
    LOAD_BENCH(PFN_vkCmdWriteTimestamp, vkCmdWriteTimestamp)
    LOAD_BENCH(PFN_vkGetQueryPoolResults, vkGetQueryPoolResults)
    LOAD_BENCH(PFN_vkFreeCommandBuffers, vkFreeCommandBuffers)
    uint32_t family_count = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(phys, &family_count, NULL);
    VkQueueFamilyProperties *families = calloc(family_count, sizeof(*families));
    if (!families) return 1;
    vkGetPhysicalDeviceQueueFamilyProperties(phys, &family_count, families);
    uint32_t bits = families[qfam].timestampValidBits;
    free(families);
    VkQueryPool pool = VK_NULL_HANDLE;
    if (bits && props.limits.timestampPeriod > 0) {
        VkQueryPoolCreateInfo qi = {.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
            .queryType = VK_QUERY_TYPE_TIMESTAMP, .queryCount = 2};
        VKC(vkCreateQueryPool(dev, &qi, NULL, &pool));
    }
    const uint32_t w = 960, h = 540;
    Img color = img_new(VK_FORMAT_R8G8B8A8_UNORM, w, h, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_RT);
    RpDesc desc = {.ncolor = 1, .color = {VK_FORMAT_R8G8B8A8_UNORM}};
    VkRenderPass rp = rp_new(&desc);
    VkFramebuffer fb = fb_new(rp, 1, &color.view, w, h);
    bool draw = strcmp(argv[3], "fill") != 0;
    bool changing = !strcmp(argv[3], "draw");
    PipeDesc pd = pipe_defaults(rp, "fstri.vert", draw ? "pcol.frag" : "src.frag", 1);
    VkPipeline pipeline = pipe_new(&pd);
    VkClearValue clear = {.color = {{0, 0, 0, 1}}};
    printf("BENCH_CONFIG workload=%s width=%u height=%u draws=%u timestampBits=%u timestampPeriod=%g warmup=10\n",
           argv[3], w, h, draw ? 256 : 4, bits, props.limits.timestampPeriod);
    for (int i = -10; i < frames; i++) {
        double wall_start = clock_ms(CLOCK_MONOTONIC);
        double cpu_start = clock_ms(CLOCK_PROCESS_CPUTIME_ID);
        VkCommandBuffer cb = cb_begin();
        if (pool) {
            vkCmdResetQueryPool(cb, pool, 0, 2);
            vkCmdWriteTimestamp(cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, pool, 0);
        }
        rp_begin(cb, rp, fb, w, h, 1, &clear);
        rect(cb, 0, 0, draw ? 32 : w, draw ? 32 : h);
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
        for (unsigned j = 0; j < (draw ? 256u : 4u); j++) {
            if (changing) push_color(cb, (j & 3) * 0.25f, 0.5f, 0.75f, 1.0f, 0.5f);
            else if (!j) push_color(cb, 0.25f, 0.5f, 0.75f, 1.0f, 0.5f);
            vkCmdDraw(cb, 3, 1, 0, 0);
        }
        vkCmdEndRenderPass(cb);
        if (pool) vkCmdWriteTimestamp(cb, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, pool, 1);
        VKC(vkEndCommandBuffer(cb));
        double recorded = clock_ms(CLOCK_MONOTONIC);
        VkSubmitInfo submit = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
            .commandBufferCount = 1, .pCommandBuffers = &cb};
        VKC(vkQueueSubmit(queue, 1, &submit, VK_NULL_HANDLE));
        double submitted = clock_ms(CLOCK_MONOTONIC);
        VKC(vkQueueWaitIdle(queue));
        double waited = clock_ms(CLOCK_MONOTONIC);
        uint64_t ticks[2] = {0};
        if (pool) VKC(vkGetQueryPoolResults(dev, pool, 0, 2, sizeof(ticks), ticks,
                                          sizeof(ticks[0]), VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT));
        vkFreeCommandBuffers(dev, cpool, 1, &cb);
        double cpu = clock_ms(CLOCK_PROCESS_CPUTIME_ID) - cpu_start;
        double wall = clock_ms(CLOCK_MONOTONIC) - wall_start;
        uint64_t delta = ticks[1] - ticks[0];
        if (bits && bits < 64) delta &= (UINT64_C(1) << bits) - 1;
        double gpu = pool ? (double)delta * props.limits.timestampPeriod / 1e6 : -1;
        if (i >= 0) printf("BENCH_FRAME %d wall_ms=%.6f cpu_ms=%.6f gpu_ms=%.6f "
                           "record_ms=%.6f submit_ms=%.6f wait_ms=%.6f\n",
                           i, wall, cpu, gpu, recorded - wall_start,
                           submitted - recorded, waited - submitted);
    }
    return 0;
}
