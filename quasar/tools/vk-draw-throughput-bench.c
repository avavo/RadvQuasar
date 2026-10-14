/* Copyright 2026 Quasar. SPDX-License-Identifier: MIT
 * GPU timestamps and readback for repeated overwrite/alpha-blended draws.
 * This measures a synthetic workload, not game FPS. Finite fence waits are
 * provided by the existing image probe. No clocks or system policies change.
 */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#define QUASAR_IMAGE_MEMORY_NO_MAIN
#include "vk-image-memory-probe.c"
#pragma clang diagnostic pop
#include <math.h>
#include <time.h>

static PFN_vkCmdWriteTimestamp stamp;
static PFN_vkCmdResetQueryPool reset_queries;
static PFN_vkGetQueryPoolResults results;
static VkQueryPool queries;

static double median(double *v, unsigned count)
{
    for (unsigned i = 1; i < count; i++)
        for (unsigned j = i; j && v[j - 1] > v[j]; j--) {
            double t = v[j]; v[j] = v[j - 1]; v[j - 1] = t;
        }
    return v[count / 2];
}

static int bench_case(unsigned size, unsigned draws, bool blend)
{
    double times[7];
    unsigned wrong_total = 0, guards_total = 0;
    for (unsigned rep = 0; rep < 8; rep++) {
        VkCommandBuffer reset = cb_begin();
        reset_queries(reset, queries, 0, 2);
        finish(reset);
        Target target = target_begin(VK_FORMAT_R8G8B8A8_UNORM, size, size);
        PipeDesc pd = pipe_defaults(target.rp, "fstri.vert", "perf-solid.frag", 1);
        if (blend)
            blend_set(&pd.blend[0], VK_BLEND_FACTOR_SRC_ALPHA, VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
                      VK_BLEND_OP_ADD, VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_ZERO, VK_BLEND_OP_ADD);
        VkPipeline pipe = pipe_new(&pd);
        vkCmdBindPipeline(target.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe);
        stamp(target.cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, queries, 0);
        unsigned expected[4] = {0, 0, 0, 0};
        for (unsigned i = 0; i < draws; i++) {
            float pc[16] = {0};
            for (unsigned c = 0; c < 3; c++) {
                unsigned src = (i >> c) & 1u ? 255 : 0;
                pc[c] = (float)src / 255.0f;
                expected[c] = blend ? (src + expected[c] + 1) / 2 : src;
            }
            pc[3] = blend ? 0.5f : 1.0f;
            expected[3] = blend ? 128 : 255;
            push(target.cb, pc);
            vkCmdDraw(target.cb, 3, 1, 0, 0);
        }
        stamp(target.cb, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, queries, 1);
        vkCmdEndRenderPass(target.cb);
        finish(target.cb);
        uint64_t ts[2] = {0};
        VKC(results(dev, queries, 0, 2, sizeof(ts), ts, sizeof(uint64_t),
                    VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT));
        double ms = (double)(ts[1] - ts[0]) * props.limits.timestampPeriod / 1e6;
        if (rep) times[rep - 1] = ms;
        Buf rb = buf_new((VkDeviceSize)size * size * 4 + 512, 0);
        read_image(&target.rt, &rb, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        unsigned wrong = 0, guards = 0;
        for (unsigned p = 0; p < size * size; p++)
            for (unsigned c = 0; c < 4; c++)
                wrong += abs((int)rb.map[256 + p * 4 + c] - (int)expected[c]) > (blend ? 2 : 0);
        for (unsigned i = 0; i < 256; i++)
            guards += rb.map[i] != 0xa5 || rb.map[256 + size * size * 4 + i] != 0xa5;
        printf("draw_sample size=%u draws=%u blend=%u rep=%u gpu_ms=%.6f wrong=%u guards=%u first=%u,%u,%u,%u expected=%u,%u,%u,%u\n",
               size, draws, blend, rep, ms, wrong, guards,
               rb.map[256], rb.map[257], rb.map[258], rb.map[259],
               expected[0], expected[1], expected[2], expected[3]);
        wrong_total += wrong; guards_total += guards;
        vkDestroyPipeline(dev, pipe, NULL);
        vkDestroyFramebuffer(dev, target.fb, NULL);
        vkDestroyRenderPass(dev, target.rp, NULL);
        drop_image(&target.rt); drop_buffer(&rb);
        if (wrong || guards) return 1;
    }
    printf("draw_bench=%s size=%u draws=%u blend=%u gpu_median_ms=%.6f wrong=%u guards=%u samples=7\n",
           wrong_total || guards_total ? "FAIL" : "PASS", size, draws, blend,
           median(times, 7), wrong_total, guards_total);
    return wrong_total || guards_total;
}

int main(int argc, char **argv)
{
    if (argc != 3) return 2;
    setvbuf(stdout, NULL, _IONBF, 0);
    spv_dir = argv[2];
    init_vulkan(argv[1]);
#define EXTRA_LOAD(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n); if (!n) return 1;
    EXTRA_FUNCS(EXTRA_LOAD)
    stamp = (PFN_vkCmdWriteTimestamp)vkGetDeviceProcAddr(dev, "vkCmdWriteTimestamp");
    reset_queries = (PFN_vkCmdResetQueryPool)vkGetDeviceProcAddr(dev, "vkCmdResetQueryPool");
    results = (PFN_vkGetQueryPoolResults)vkGetDeviceProcAddr(dev, "vkGetQueryPoolResults");
    PFN_vkCreateQueryPool create_queries = (PFN_vkCreateQueryPool)vkGetDeviceProcAddr(dev, "vkCreateQueryPool");
    PFN_vkDestroyQueryPool destroy_queries = (PFN_vkDestroyQueryPool)vkGetDeviceProcAddr(dev, "vkDestroyQueryPool");
    if (!stamp || !reset_queries || !results || !create_queries || !destroy_queries) return 1;
    VkQueryPoolCreateInfo qi = {.sType=VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
        .queryType=VK_QUERY_TYPE_TIMESTAMP, .queryCount=2};
    VKC(create_queries(dev, &qi, NULL, &queries));
    int failed = bench_case(128, 512, false);
    if (!failed) failed = bench_case(128, 512, true);
    if (!failed) failed = bench_case(512, 64, false);
    if (!failed) failed = bench_case(512, 64, true);
    destroy_queries(dev, queries, NULL);
    vkDestroyDevice(dev, NULL);
    printf("draw_throughput_probe=%s game_tested=0\n", failed ? "FAIL" : "PASS");
    return failed;
}
