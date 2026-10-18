/* SPDX-License-Identifier: MIT */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#define QUASAR_IMAGE_MEMORY_NO_MAIN
#include "vk-image-memory-probe.c"
#pragma clang diagnostic pop
#include <math.h>
#include <time.h>

static PFN_vkCmdWriteTimestamp stamp;
static PFN_vkCmdResetQueryPool reset_queries;
static PFN_vkGetQueryPoolResults query_results;
static VkQueryPool queries;

static long read_gpu_clock(const char *name)
{
    char path[128];
    snprintf(path, sizeof(path), "/sys/kernel/gpu/%s", name);
    FILE *file = fopen(path, "r");
    long value = -1;
    if (file) { if (fscanf(file, "%ld", &value) != 1) value = -1; fclose(file); }
    return value;
}

static double middle(double *v, unsigned n)
{
    for (unsigned i = 1; i < n; ++i)
        for (unsigned j = i; j && v[j - 1] > v[j]; --j) {
            double t = v[j]; v[j] = v[j - 1]; v[j - 1] = t;
        }
    return v[n / 2];
}

static uint64_t now_ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000ull + t.tv_nsec;
}

static float pattern(int x, int y, unsigned c, int width, int height)
{
    x = x < 0 ? 0 : x >= width ? width - 1 : x;
    y = y < 0 ? 0 : y >= height ? height - 1 : y;
    unsigned k = ((unsigned)x / 17u ^ (unsigned)y / 13u) & 15u;
    return c == 0 ? (float)((k & 3u) + 1u) :
           c == 1 ? (float)(((k >> 2u) & 3u) + 1u) : (float)(((k * 3u) & 7u) + 1u);
}

static unsigned check_pixels(const Buf *rb, unsigned w, unsigned h)
{
    unsigned wrong = 0;
    for (unsigned p = 0; p < 1024; ++p) {
        unsigned x = p < 4 ? (p & 1 ? w - 1 : 0) : p * 193u % w;
        unsigned y = p < 4 ? (p & 2 ? h - 1 : 0) : p * 317u % h;
        for (unsigned c = 0; c < 3; ++c) {
            float expected = 0;
            for (int j = -12; j <= 12; ++j) {
                float row = 0;
                for (int i = -12; i <= 12; ++i)
                    row += pattern((int)x + i, (int)y + j, c, (int)w, (int)h) * (i ? 0.03125f : 0.25f);
                expected += row * (j ? 0.03125f : 0.25f);
            }
            int byte = (int)lroundf(expected * 255.0f / 8.0f);
            int actual = rb->map[256 + ((size_t)y * w + x) * 4 + c];
            if (abs(actual - byte) > 1) {
                if (!wrong) printf("hdr_mismatch x=%u y=%u channel=%u actual=%d expected=%d\n", x, y, c, actual, byte);
                ++wrong;
            }
        }
    }
    return wrong;
}

static int run_case(unsigned w, unsigned h, VkFormat format)
{
    Img images[4];
    for (unsigned i = 0; i < 4; ++i)
        images[i] = img_new(i == 3 ? VK_FORMAT_R8G8B8A8_UNORM : format,
                           w, h, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_RT | VK_IMAGE_USAGE_SAMPLED_BIT);
    RpDesc scene = {.ncolor = 2, .color = {format, format}, .color_final = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    RpDesc blur = {.ncolor = 1, .color = {format}, .color_final = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    RpDesc final = {.ncolor = 1, .color = {VK_FORMAT_R8G8B8A8_UNORM}, .color_final = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL};
    VkRenderPass rp[3] = {rp_new(&scene), rp_new(&blur), rp_new(&final)};
    VkImageView views[2] = {images[0].view, images[1].view};
    VkFramebuffer fb[3] = {fb_new(rp[0], 2, views, w, h), fb_new(rp[1], 1, &images[2].view, w, h),
                            fb_new(rp[2], 1, &images[3].view, w, h)};
    VkPipeline pipes[3];
    for (unsigned i = 0; i < 3; ++i) {
        PipeDesc pd = pipe_defaults(rp[i], "fstri.vert", i ? "perf-hdr-blur.frag" : "perf-hdr-pattern.frag", i ? 1 : 2);
        pipes[i] = pipe_new(&pd);
    }
    VkSampler sampler = smp_simple(VK_FILTER_NEAREST);
    VkDescriptorSet sets[2] = {ds_new(images[0].view, sampler, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL),
                                ds_new(images[2].view, sampler, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL)};
    size_t bytes = (size_t)w * h * 4;
    Buf rb = buf_new(bytes + 512, 0);
    double timing[4][7], cpu[7];
    uint32_t expected_hash = 0;
    unsigned wrong = 0, guards = 0, unstable = 0;
    for (unsigned rep = 0; rep < 8; ++rep) {
        VkCommandBuffer reset = cb_begin();
        reset_queries(reset, queries, 0, 4);
        finish(reset);
        uint64_t begin = now_ns();
        VkCommandBuffer cb = cb_begin();
        stamp(cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, queries, 0);
        VkViewport vp = {0, 0, (float)w, (float)h, 0, 1};
        VkRect2D scissor = {{0, 0}, {w, h}};
        vkCmdSetViewport(cb, 0, 1, &vp);
        vkCmdSetScissor(cb, 0, 1, &scissor);
        for (unsigned pass = 0; pass < 3; ++pass) {
            VkClearValue clear[2] = {{{{0, 0, 0, 1}}}, {{{0, 0, 0, 1}}}};
            rp_begin(cb, rp[pass], fb[pass], w, h, pass ? 1 : 2, clear);
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipes[pass]);
            float pc[16] = {1.0f / w, 1.0f / h, pass == 1 ? 1.0f / w : 0, pass == 2 ? 1.0f / h : 0,
                            pass == 2 ? 0.125f : 1.0f};
            push(cb, pc);
            if (pass) ds_bind(cb, sets[pass - 1]);
            vkCmdDraw(cb, 3, 1, 0, 0);
            vkCmdEndRenderPass(cb);
            stamp(cb, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, queries, pass + 1);
        }
        uint64_t end = now_ns();
        finish(cb);
        uint64_t ts[4];
        VKC(query_results(dev, queries, 0, 4, sizeof(ts), ts, sizeof(uint64_t), VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT));
        double scale = props.limits.timestampPeriod / 1e6;
        printf("hdr_sample width=%u height=%u format=%u rep=%u gpu_ms=%.6f gpu_clock_raw=%ld gpu_max_clock_raw=%ld\n",
               w, h, format, rep, (double)(ts[3] - ts[0]) * scale,
               read_gpu_clock("gpu_clock"), read_gpu_clock("gpu_max_clock"));
        if (rep) {
            timing[0][rep - 1] = (double)(ts[3] - ts[0]) * scale;
            for (unsigned i = 1; i < 4; ++i) timing[i][rep - 1] = (double)(ts[i] - ts[i - 1]) * scale;
            cpu[rep - 1] = (end - begin) / 1e6;
        }
        read_image(&images[3], &rb, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        uint32_t hash = 2166136261u;
        for (size_t b = 0; b < bytes; ++b) hash = (hash ^ rb.map[256 + b]) * 16777619u;
        if (!rep) expected_hash = hash;
        else unstable += hash != expected_hash;
        wrong += check_pixels(&rb, w, h);
        for (unsigned i = 0; i < 256; ++i) guards += rb.map[i] != 0xa5 || rb.map[256 + bytes + i] != 0xa5;
        if (wrong || guards || unstable) break;
    }
    if (!(wrong || guards || unstable))
        printf("hdr_bench=PASS width=%u height=%u format=%u gpu_ms=%.6f mrt_ms=%.6f blur_x_ms=%.6f blur_y_ms=%.6f record_ms=%.6f hash=%08x samples=7 cpu_reference_pixels=1024 tolerance=1 wrong=0 guards=0 unstable=0\n",
               w, h, format, middle(timing[0], 7), middle(timing[1], 7), middle(timing[2], 7), middle(timing[3], 7), middle(cpu, 7), expected_hash);
    else printf("hdr_bench=FAIL width=%u height=%u format=%u wrong=%u guards=%u unstable=%u\n", w, h, format, wrong, guards, unstable);
    drop_buffer(&rb);
    for (unsigned i = 0; i < 4; ++i) drop_image(&images[i]);
    for (unsigned i = 0; i < 3; ++i) {
        vkDestroyPipeline(dev, pipes[i], NULL);
        vkDestroyFramebuffer(dev, fb[i], NULL);
        vkDestroyRenderPass(dev, rp[i], NULL);
    }
    vkDestroySampler(dev, sampler, NULL);
    VKC(vkResetDescriptorPool(dev, dpool, 0));
    return wrong || guards || unstable;
}

int main(int argc, char **argv)
{
    if (argc != 3) return 2;
    setvbuf(stdout, NULL, _IONBF, 0);
    spv_dir = argv[2];
    init_vulkan(argv[1]);
#define LOAD(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n); if (!n) return 1;
    EXTRA_FUNCS(LOAD)
    stamp = (PFN_vkCmdWriteTimestamp)vkGetDeviceProcAddr(dev, "vkCmdWriteTimestamp");
    reset_queries = (PFN_vkCmdResetQueryPool)vkGetDeviceProcAddr(dev, "vkCmdResetQueryPool");
    query_results = (PFN_vkGetQueryPoolResults)vkGetDeviceProcAddr(dev, "vkGetQueryPoolResults");
    PFN_vkCreateQueryPool create = (PFN_vkCreateQueryPool)vkGetDeviceProcAddr(dev, "vkCreateQueryPool");
    PFN_vkDestroyQueryPool destroy = (PFN_vkDestroyQueryPool)vkGetDeviceProcAddr(dev, "vkDestroyQueryPool");
    if (!stamp || !reset_queries || !query_results || !create || !destroy) return 1;
    VkQueryPoolCreateInfo qi = {.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO, .queryType = VK_QUERY_TYPE_TIMESTAMP, .queryCount = 4};
    VKC(create(dev, &qi, NULL, &queries));
    int failed = run_case(512, 512, VK_FORMAT_R16G16B16A16_SFLOAT);
    if (!failed) failed = run_case(1920, 1080, VK_FORMAT_R32G32B32A32_SFLOAT);
    if (!failed) failed = run_case(3840, 2160, VK_FORMAT_R32G32B32A32_SFLOAT);
    destroy(dev, queries, NULL);
    vkDestroyDevice(dev, NULL);
    printf("hdr_throughput_probe=%s game_tested=0\n", failed ? "FAIL" : "PASS");
    return failed;
}
