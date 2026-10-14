/*
 * vk-alu-bench: per-instruction-class ALU throughput/latency on the Xclipse 940, for the same SPIR-V on
 * the Quasar ICD and on the Samsung driver ("system"). Answers "which instruction shapes are expensive
 * on this GPU" so the compiler (ACO) can be steered towards cheap ones with data, not guesses.
 *
 *   vk-alu-bench <icd.so|system> <spv-dir> [reps=7]
 *
 * Each class is a full-screen fragment pass (1024x1024, wave as the driver chooses) running a loop of
 * CHAINS independent accumulators (alu_<class>.frag.spv, built from quasar/tests/graphics/alu/alu.frag).
 * Timestamps bracket each draw. Every class is measured right after an FADD reference draw, so the
 * reported ratio `rel_fadd` survives DVFS changes between classes; `gops` is absolute and is not.
 * One GPU process, finite fence waits, no game. Prints one `alu_bench` line per class.
 */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#define QUASAR_IMAGE_MEMORY_NO_MAIN
#include "vk-image-memory-probe.c"
#pragma clang diagnostic pop

#include <math.h>

typedef struct {
    const char *name;   /* SPIR-V file is alu_<name>.frag.spv */
    unsigned chains;    /* independent accumulators in the shader */
    unsigned iters;     /* loop count pushed to the shader */
} AluClass;

static const AluClass classes[] = {
    {"fadd", 8, 256},  {"fmul", 8, 256},   {"fma", 8, 256},     {"fma_mod", 8, 256},
    {"fmed3", 8, 256}, {"fsel", 8, 128},   {"rcp", 8, 128},     {"rsq", 8, 128},
    {"sqrt", 8, 128},  {"exp2", 8, 128},   {"log2", 8, 128},    {"sin", 8, 64},
    {"fdiv", 8, 64},   {"cvt", 8, 128},    {"dot4", 8, 64},     {"iadd", 8, 256},
    {"imul", 8, 128},  {"i24mul", 8, 128}, {"idiv", 8, 16},     {"ishift", 8, 128},
    {"bfe", 8, 128},   {"i64add", 8, 128}, {"i64mul", 8, 32},   {"f16pk", 8, 256},
    {"fma_lat", 1, 512}, {"rcp_lat", 1, 256},
};

static PFN_vkCmdWriteTimestamp stamp;
static PFN_vkCmdResetQueryPool reset_pool;
static PFN_vkGetQueryPoolResults pool_results;
static VkQueryPool pool;
static double tick_ns;

static double median(double *v, unsigned n)
{
    for (unsigned i = 1; i < n; i++)
        for (unsigned j = i; j > 0 && v[j - 1] > v[j]; j--) {
            double t = v[j]; v[j] = v[j - 1]; v[j - 1] = t;
        }
    return n ? v[n / 2] : 0.0;
}

/* One timed full-screen pass. Returns GPU milliseconds, or a negative value if the pipeline could
 * not be built (feature missing on this driver). */
static double timed_pass(VkPipeline pipeline, unsigned iters)
{
    const uint32_t w = 1024, h = 1024;
    VkCommandBuffer rcb = cb_begin();
    reset_pool(rcb, pool, 0, 2);
    finish(rcb);

    Target t = target_begin(VK_FORMAT_R8G8B8A8_UNORM, w, h);
    vkCmdBindPipeline(t.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    float pc[16] = {0, 0, 0, 0,  0, 0, 0, 0,  (float)iters, 1.0001f, 0.25f, 1e-30f,  0.5f, 0, 0, 0};
    push(t.cb, pc);
    stamp(t.cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, pool, 0);
    vkCmdDraw(t.cb, 3, 1, 0, 0);
    stamp(t.cb, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, pool, 1);
    vkCmdEndRenderPass(t.cb);
    finish(t.cb);

    uint64_t ts[2] = {0, 0};
    VKC(pool_results(dev, pool, 0, 2, sizeof(ts), ts, sizeof(uint64_t),
                     VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT));
    drop_image(&t.rt);
    vkDestroyFramebuffer(dev, t.fb, NULL);
    vkDestroyRenderPass(dev, t.rp, NULL);
    return (double)(ts[1] - ts[0]) * tick_ns / 1e6;
}

static VkPipeline class_pipeline(const char *name, VkRenderPass rp)
{
    char fs[64];
    snprintf(fs, sizeof(fs), "alu_%s.frag", name);
    char path[512];
    snprintf(path, sizeof(path), "%s/%s.spv", spv_dir, fs);
    FILE *f = fopen(path, "rb");
    if (!f)
        return VK_NULL_HANDLE;
    fclose(f);
    PipeDesc pd = pipe_defaults(rp, "fstri.vert", fs, 1);
    return pipe_new(&pd);
}

#ifndef QUASAR_ALU_NO_MAIN
int main(int argc, char **argv)
{
    if (argc < 3 || argc > 4) {
        fprintf(stderr, "usage: %s <icd.so|system> <spv-dir> [reps]\n", argv[0]);
        return 2;
    }
    const unsigned reps = argc == 4 ? (unsigned)atoi(argv[3]) : 7;
    if (reps < 1 || reps > 31) return 2;
    spv_dir = argv[2];
    init_vulkan(argv[1]);
#define LOAD_EXTRA(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n); if (!n) return 2;
    EXTRA_FUNCS(LOAD_EXTRA)
#undef LOAD_EXTRA

    PFN_vkCreateQueryPool create_pool = (PFN_vkCreateQueryPool)vkGetDeviceProcAddr(dev, "vkCreateQueryPool");
    stamp = (PFN_vkCmdWriteTimestamp)vkGetDeviceProcAddr(dev, "vkCmdWriteTimestamp");
    reset_pool = (PFN_vkCmdResetQueryPool)vkGetDeviceProcAddr(dev, "vkCmdResetQueryPool");
    pool_results = (PFN_vkGetQueryPoolResults)vkGetDeviceProcAddr(dev, "vkGetQueryPoolResults");
    if (!create_pool || !stamp || !reset_pool || !pool_results) return 2;
    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties(phys, &props);
    tick_ns = props.limits.timestampPeriod;
    VkQueryPoolCreateInfo qi = {.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
                                .queryType = VK_QUERY_TYPE_TIMESTAMP, .queryCount = 2};
    VKC(create_pool(dev, &qi, NULL, &pool));

    printf("alu_bench device=\"%s\" driver=0x%x timestamp_ns=%.3f reps=%u\n", props.deviceName,
           props.driverVersion, tick_ns, reps);

    /* The render pass only fixes the attachment format; pipelines are compatible with every
     * target_begin() pass of the same format. */
    Target proto = target_begin(VK_FORMAT_R8G8B8A8_UNORM, 64, 64);
    vkCmdEndRenderPass(proto.cb);
    finish(proto.cb);
    VkRenderPass rp = proto.rp;

    VkPipeline ref = class_pipeline("fadd", rp);
    if (!ref) { printf("alu_bench=FAIL missing alu_fadd.frag.spv\n"); return 1; }
    for (unsigned w = 0; w < 3; w++)
        timed_pass(ref, 256); /* warm-up: clocks up, caches filled */

    for (unsigned c = 0; c < ARRAY_LEN(classes); c++) {
        const AluClass *k = &classes[c];
        VkPipeline p = class_pipeline(k->name, rp);
        if (!p) {
            printf("alu_bench class=%s status=SKIP reason=no_spirv\n", k->name);
            continue;
        }
        double t_ref[31], t_cls[31], ratio[31];
        for (unsigned r = 0; r < reps; r++) {
            t_ref[r] = timed_pass(ref, 256);
            t_cls[r] = timed_pass(p, k->iters);
            /* Per-op cost relative to FADD (8 chains x 256 iterations), measured back to back. */
            double ops_cls = (double)k->chains * k->iters, ops_ref = 8.0 * 256.0;
            ratio[r] = (t_cls[r] / ops_cls) / (t_ref[r] / ops_ref);
        }
        double ms = median(t_cls, reps), rel = median(ratio, reps), ref_ms = median(t_ref, reps);
        double ops = 1024.0 * 1024.0 * k->chains * k->iters;
        printf("alu_bench class=%s chains=%u iters=%u ms=%.3f gops=%.2f rel_fadd=%.2f ref_ms=%.3f status=PASS\n",
               k->name, k->chains, k->iters, ms, ops / (ms * 1e6), rel, ref_ms);
        fflush(stdout);
        vkDestroyPipeline(dev, p, NULL);
    }
    printf("alu_bench=DONE gpu_tested=1 game_tested=0\n");
    return 0;
}
#endif
