/* Copyright 2026 Quasar. SPDX-License-Identifier: MIT
 * Shader timing with guarded readback fingerprints. Compare candidate output
 * against a baseline; DONE alone is not a correctness PASS. FP32/i32 only.
 */
#define QUASAR_ALU_NO_MAIN
#include "vk-alu-bench.c"

static uint32_t fnv1a(const uint8_t *data, size_t size)
{
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < size; ++i) h = (h ^ data[i]) * 16777619u;
    return h;
}

static const char *dump_path;

static double checked_pass(VkPipeline pipeline, unsigned iters, uint32_t *hash, unsigned *guards)
{
    const unsigned w = 512, h = 512;
    VkCommandBuffer reset = cb_begin();
    reset_pool(reset, pool, 0, 2);
    finish(reset);
    Target t = target_begin(VK_FORMAT_R8G8B8A8_UNORM, w, h);
    vkCmdBindPipeline(t.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    float pc[16] = {0, 0, 0, 0, 0, 0, 0, 0, (float)iters, 1.0001f, 0.25f, 0.173f, 0.5f, 0, 0, 0};
    push(t.cb, pc);
    stamp(t.cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, pool, 0);
    vkCmdDraw(t.cb, 3, 1, 0, 0);
    stamp(t.cb, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, pool, 1);
    vkCmdEndRenderPass(t.cb);
    finish(t.cb);
    uint64_t timestamps[2] = {0};
    VKC(pool_results(dev, pool, 0, 2, sizeof(timestamps), timestamps, sizeof(uint64_t),
        VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT));
    Buf rb = buf_new((VkDeviceSize)w * h * 4 + 512, 0);
    read_image(&t.rt, &rb, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    *hash = fnv1a(rb.map + 256, w * h * 4);
    if (dump_path) {
        FILE *f = fopen(dump_path, "wb");
        if (!f || fwrite(rb.map + 256, 1, w * h * 4, f) != w * h * 4) exit(1);
        fclose(f);
    }
    *guards = 0;
    for (unsigned i = 0; i < 256; ++i)
        *guards += rb.map[i] != 0xa5 || rb.map[256 + w * h * 4 + i] != 0xa5;
    vkDestroyFramebuffer(dev, t.fb, NULL);
    vkDestroyRenderPass(dev, t.rp, NULL);
    drop_image(&t.rt);
    drop_buffer(&rb);
    return (double)(timestamps[1] - timestamps[0]) * tick_ns / 1e6;
}

int main(int argc, char **argv)
{
    if (argc != 4) return 2;
    setvbuf(stdout, NULL, _IONBF, 0);
    spv_dir = argv[2];
    init_vulkan(argv[1]);
#define LOAD_EXTRA(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n); if (!n) return 2;
    EXTRA_FUNCS(LOAD_EXTRA)
#undef LOAD_EXTRA
    PFN_vkCreateQueryPool create_pool = (PFN_vkCreateQueryPool)vkGetDeviceProcAddr(dev, "vkCreateQueryPool");
    PFN_vkDestroyQueryPool destroy_pool = (PFN_vkDestroyQueryPool)vkGetDeviceProcAddr(dev, "vkDestroyQueryPool");
    stamp = (PFN_vkCmdWriteTimestamp)vkGetDeviceProcAddr(dev, "vkCmdWriteTimestamp");
    reset_pool = (PFN_vkCmdResetQueryPool)vkGetDeviceProcAddr(dev, "vkCmdResetQueryPool");
    pool_results = (PFN_vkGetQueryPoolResults)vkGetDeviceProcAddr(dev, "vkGetQueryPoolResults");
    if (!create_pool || !destroy_pool || !stamp || !reset_pool || !pool_results) return 2;
    tick_ns = props.limits.timestampPeriod;
    VkQueryPoolCreateInfo qi = {.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
        .queryType = VK_QUERY_TYPE_TIMESTAMP, .queryCount = 2};
    VKC(create_pool(dev, &qi, NULL, &pool));
    Target proto = target_begin(VK_FORMAT_R8G8B8A8_UNORM, 64, 64);
    vkCmdEndRenderPass(proto.cb);
    finish(proto.cb);
    VkPipeline reference = class_pipeline("fadd", proto.rp);
    if (!reference) return 1;
    unsigned guards, unstable = 0;
    uint32_t hash;
    for (unsigned i = 0; i < 3; ++i) checked_pass(reference, 256, &hash, &guards);
    for (unsigned c = 0; c < ARRAY_LEN(classes); ++c) {
        const AluClass *k = &classes[c];
        /* The generic helper does not enable shaderInt64/Float16; skip those. */
        if (!strncmp(k->name, "i64", 3) || !strcmp(k->name, "f16pk") ||
            !strcmp(k->name, "exp2") || !strcmp(k->name, "dot4")) continue;
        VkPipeline pipeline = class_pipeline(k->name, proto.rp);
        if (!pipeline) return 1;
        double times[5], references[5], ratios[5];
        uint32_t expected_hash = 0;
        for (unsigned r = 0; r < 6; ++r) {
            uint32_t reference_hash;
            unsigned reference_guards;
            double ref = checked_pass(reference, 256, &reference_hash, &reference_guards);
            char output_file[1024];
            snprintf(output_file, sizeof(output_file), "%s/%s.rgba", argv[3], k->name);
            dump_path = r == 5 ? output_file : NULL;
            double ms = checked_pass(pipeline, k->iters, &hash, &guards);
            dump_path = NULL;
            if (guards || reference_guards) return 1;
            if (!r) expected_hash = hash;
            else {
                times[r - 1] = ms; references[r - 1] = ref;
                ratios[r - 1] = ms / ref;
                unstable += hash != expected_hash;
            }
        }
        printf("shader_bench class=%s gpu_median_ms=%.6f ref_ms=%.6f relative=%.4f fnv1a=%08x guards=0 samples=5\n",
            k->name, median(times, 5), median(references, 5), median(ratios, 5), expected_hash);
        vkDestroyPipeline(dev, pipeline, NULL);
    }
    vkDestroyPipeline(dev, reference, NULL);
    vkDestroyFramebuffer(dev, proto.fb, NULL);
    vkDestroyRenderPass(dev, proto.rp, NULL);
    drop_image(&proto.rt);
    destroy_pool(dev, pool, NULL);
    vkDestroyDevice(dev, NULL);
    printf("shader_throughput_probe=%s unstable=%u guards=0 compare_to_baseline=required game_tested=0\n",
        unstable ? "FAIL" : "DONE", unstable);
    return unstable ? 1 : 0;
}
