/* SPDX-License-Identifier: MIT */
/* Offscreen Vulkan frame timings. The wall time includes command recording,
 * submission and queue completion. GPU time uses timestamp queries.
 */
#define main quasar_scenes_main
#include "../tools/vk-scenes.c"
static void inline_push_color(VkCommandBuffer cb, float x, float a, float b, float c, float z) {
    (void)a; (void)b; (void)c; (void)z;
    float pc[16] = {x - 0.375f, 0, 0, 0, 0.25f, 0.5f, 0.75f, 1.0f};
    push(cb, pc);
}
#undef main
#include <time.h>
#include <unistd.h>

enum { MAX_FLIGHT = 4 };

typedef struct BenchSlot {
    Img color;
    VkFramebuffer fb;
    VkCommandBuffer cb;
    VkFence fence;
    bool submitted;
    int frame_index;
} BenchSlot;

typedef struct BenchResult {
    double wall_ms, cpu_ms, record_ms, record_cpu_ms, submit_ms, wait_ms;
    double record_thread_cpu_ms;
} BenchResult;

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
    if (argc < 5 || argc > 8 || (strcmp(argv[3], "draw") && strcmp(argv[3], "stable") && strcmp(argv[3], "fill") &&
                                 strcmp(argv[3], "viewport") && strcmp(argv[3], "viewport-change"))) {
        fprintf(stderr, "usage: bench <icd.so|system> <spv_dir> <draw|stable|fill|viewport|viewport-change> <frames> [frames_in_flight 1-4] [profile_hold_ms] [quiet 0|1]\n");
        return 2;
    }
    int frames = atoi(argv[4]);
    int frames_in_flight = argc >= 6 ? atoi(argv[5]) : 1;
    int profile_hold_ms = argc >= 7 ? atoi(argv[6]) : 0;
    bool quiet = argc >= 8 ? atoi(argv[7]) != 0 : false;
    if (frames < 1 || frames > 100000 || frames_in_flight < 1 || frames_in_flight > MAX_FLIGHT ||
        profile_hold_ms < 0 || profile_hold_ms > 60000) return 2;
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
    LOAD_BENCH(PFN_vkCreateFence, vkCreateFence)
    LOAD_BENCH(PFN_vkDestroyFence, vkDestroyFence)
    LOAD_BENCH(PFN_vkWaitForFences, vkWaitForFences)
    LOAD_BENCH(PFN_vkResetFences, vkResetFences)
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
            .queryType = VK_QUERY_TYPE_TIMESTAMP, .queryCount = 2 * (uint32_t)frames_in_flight};
        VKC(vkCreateQueryPool(dev, &qi, NULL, &pool));
    }
    const uint32_t w = 960, h = 540;
    RpDesc desc = {.ncolor = 1, .color = {VK_FORMAT_R8G8B8A8_UNORM}};
    VkRenderPass rp = rp_new(&desc);
    BenchSlot slots[MAX_FLIGHT] = {0};
    VkFenceCreateInfo fi = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    for (int slot = 0; slot < frames_in_flight; slot++) {
        slots[slot].color = img_new(VK_FORMAT_R8G8B8A8_UNORM, w, h, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_RT);
        slots[slot].fb = fb_new(rp, 1, &slots[slot].color.view, w, h);
        if (frames_in_flight > 1)
            VKC(vkCreateFence(dev, &fi, NULL, &slots[slot].fence));
    }
    bool draw = strcmp(argv[3], "fill") != 0;
    bool changing = !strcmp(argv[3], "draw");
    bool viewport = !strncmp(argv[3], "viewport", 8);
    bool viewport_change = !strcmp(argv[3], "viewport-change");
    PipeDesc pd = pipe_defaults(rp, draw ? "inline-fragment-state.vert" : "fstri.vert", draw ? "inline-fragment-state.frag" : "src.frag", 1);
    VkPipeline pipeline = pipe_new(&pd);
    VkClearValue clear = {.color = {{0, 0, 0, 1}}};
    printf("BENCH_CONFIG workload=%s width=%u height=%u draws=%u timestampBits=%u timestampPeriod=%g warmup=10 frames_in_flight=%d\n",
           argv[3], w, h, draw ? 256 : 4, bits, props.limits.timestampPeriod, frames_in_flight);
    printf("BENCH_READY workload=%s frames=%d frames_in_flight=%d\n", argv[3], frames, frames_in_flight);
    fflush(stdout);
    if (profile_hold_ms) usleep((useconds_t)profile_hold_ms * 1000);
    BenchResult *results = calloc((size_t)frames + 10, sizeof(*results));
    uint64_t *timestamps = pool ? calloc(2 * ((size_t)frames + 10), sizeof(*timestamps)) : NULL;
    bool *timestamp_valid = pool ? calloc((size_t)frames + 10, sizeof(*timestamp_valid)) : NULL;
    if (!results || (pool && (!timestamps || !timestamp_valid))) return 1;
    for (int i = -10; i < frames; i++) {
        double wall_start = clock_ms(CLOCK_MONOTONIC);
        double wait_start = wall_start;
        int si = (i + 10) % frames_in_flight;
        BenchSlot *slot = &slots[si];
        if (slot->submitted) {
            VKC(vkWaitForFences(dev, 1, &slot->fence, VK_TRUE, UINT64_MAX));
            VKC(vkResetFences(dev, 1, &slot->fence));
            if (pool && slot->frame_index >= 0) {
                uint64_t pair[2] = {0};
                VKC(vkGetQueryPoolResults(dev, pool, 2 * si, 2, sizeof(pair), pair,
                                          sizeof(pair[0]), VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT));
                timestamps[2 * (slot->frame_index + 10)] = pair[0];
                timestamps[2 * (slot->frame_index + 10) + 1] = pair[1];
                timestamp_valid[slot->frame_index + 10] = true;
            }
            vkFreeCommandBuffers(dev, cpool, 1, &slot->cb);
            slot->submitted = false;
        }
        double record_start = clock_ms(CLOCK_MONOTONIC);
        double record_cpu_start = clock_ms(CLOCK_PROCESS_CPUTIME_ID);
        double record_thread_start = clock_ms(CLOCK_THREAD_CPUTIME_ID);
        double cpu_start = clock_ms(CLOCK_PROCESS_CPUTIME_ID);
        VkCommandBuffer cb = cb_begin();
        slot->cb = cb;
        uint32_t query = 2 * (uint32_t)si;
        if (pool) {
            vkCmdResetQueryPool(cb, pool, query, 2);
            vkCmdWriteTimestamp(cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, pool, query);
        }
        rp_begin(cb, rp, slot->fb, w, h, 1, &clear);
        rect(cb, 0, 0, draw ? 32 : w, draw ? 32 : h);
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
        for (unsigned j = 0; j < (draw ? 256u : 4u); j++) {
            if (viewport) {
                VkViewport vp = {0, 0, viewport_change && (j & 1) ? 31.0f : 32.0f, 32, 0, 1};
                vkCmdSetViewport(cb, 0, 1, &vp);
            }
            if (changing) inline_push_color(cb, (j & 3) * 0.25f, 0.5f, 0.75f, 1.0f, 0.5f);
            else if (!j) inline_push_color(cb, 0.25f, 0.5f, 0.75f, 1.0f, 0.5f);
            vkCmdDraw(cb, 3, 1, 0, 0);
        }
        vkCmdEndRenderPass(cb);
        if (pool) vkCmdWriteTimestamp(cb, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, pool, query + 1);
        VKC(vkEndCommandBuffer(cb));
        double record_thread_cpu = clock_ms(CLOCK_THREAD_CPUTIME_ID) - record_thread_start;
        double record_cpu = clock_ms(CLOCK_PROCESS_CPUTIME_ID) - record_cpu_start;
        double recorded = clock_ms(CLOCK_MONOTONIC);
        VkSubmitInfo submit = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
            .commandBufferCount = 1, .pCommandBuffers = &cb};
        VKC(vkQueueSubmit(queue, 1, &submit, frames_in_flight == 1 ? VK_NULL_HANDLE : slot->fence));
        double submitted = clock_ms(CLOCK_MONOTONIC);
        if (frames_in_flight == 1) {
            VKC(vkQueueWaitIdle(queue));
            slot->submitted = false;
        } else {
            slot->submitted = true;
        }
        double waited = clock_ms(CLOCK_MONOTONIC);
        if (pool && frames_in_flight == 1) {
            uint64_t pair[2] = {0};
            VKC(vkGetQueryPoolResults(dev, pool, query, 2, sizeof(pair), pair,
                                      sizeof(pair[0]), VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT));
            timestamps[2 * (i + 10)] = pair[0];
            timestamps[2 * (i + 10) + 1] = pair[1];
            timestamp_valid[i + 10] = true;
        }
        if (frames_in_flight == 1)
            vkFreeCommandBuffers(dev, cpool, 1, &cb);
        double cpu = clock_ms(CLOCK_PROCESS_CPUTIME_ID) - cpu_start;
        double wall = clock_ms(CLOCK_MONOTONIC) - wall_start;
        BenchResult *result = &results[i + 10];
        result->wall_ms = wall;
        result->cpu_ms = cpu;
        result->record_ms = recorded - record_start;
        result->record_cpu_ms = record_cpu;
        result->record_thread_cpu_ms = record_thread_cpu;
        result->submit_ms = submitted - recorded;
        result->wait_ms = waited - wait_start - result->record_ms - result->submit_ms;
        slot->frame_index = i;
    }
    for (int slot = 0; slot < frames_in_flight; slot++) {
        if (slots[slot].submitted) {
            VKC(vkWaitForFences(dev, 1, &slots[slot].fence, VK_TRUE, UINT64_MAX));
            if (pool && slots[slot].frame_index >= 0) {
                uint64_t pair[2] = {0};
                VKC(vkGetQueryPoolResults(dev, pool, 2 * slot, 2, sizeof(pair), pair,
                                          sizeof(pair[0]), VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT));
                timestamps[2 * (slots[slot].frame_index + 10)] = pair[0];
                timestamps[2 * (slots[slot].frame_index + 10) + 1] = pair[1];
                timestamp_valid[slots[slot].frame_index + 10] = true;
            }
        }
        if (slots[slot].cb)
            vkFreeCommandBuffers(dev, cpool, 1, &slots[slot].cb);
        if (slots[slot].fence)
            vkDestroyFence(dev, slots[slot].fence, NULL);
    }
    for (int i = 0; !quiet && i < frames; i++) {
        double gpu = -1;
        if (pool && timestamp_valid[i + 10]) {
            uint64_t delta = timestamps[2 * (i + 10) + 1] - timestamps[2 * (i + 10)];
            if (bits && bits < 64) delta &= (UINT64_C(1) << bits) - 1;
            gpu = (double)delta * props.limits.timestampPeriod / 1e6;
        }
        BenchResult *r = &results[i + 10];
        printf("BENCH_FRAME %d wall_ms=%.6f cpu_ms=%.6f gpu_ms=%.6f "
               "record_ms=%.6f record_cpu_ms=%.6f submit_ms=%.6f wait_ms=%.6f record_thread_cpu_ms=%.6f\n",
               i, r->wall_ms, r->cpu_ms, gpu, r->record_ms, r->record_cpu_ms, r->submit_ms, r->wait_ms,
               r->record_thread_cpu_ms);
    }
    free(timestamps);
    free(timestamp_valid);
    free(results);
    return 0;
}
