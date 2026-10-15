/* SPDX-License-Identifier: MIT */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#define QUASAR_IMAGE_MEMORY_NO_MAIN
#include "vk-image-memory-probe.c"
#pragma clang diagnostic pop
#include <time.h>

static PFN_vkCmdWriteTimestamp stamp;
static PFN_vkCmdResetQueryPool reset_queries;
static PFN_vkGetQueryPoolResults query_results;
static VkQueryPool queries;

static uint64_t bench_ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000ull + t.tv_nsec;
}

static double middle(double *values, unsigned count)
{
    for (unsigned i = 1; i < count; ++i)
        for (unsigned j = i; j && values[j - 1] > values[j]; --j) {
            double t = values[j]; values[j] = values[j - 1]; values[j - 1] = t;
        }
    return values[count / 2];
}

static Img bench_image(unsigned width, unsigned height, bool linear)
{
    Img image = {.fmt = VK_FORMAT_R8G8B8A8_UNORM, .w = width, .h = height,
        .d = 1, .mips = 1, .layers = 1, .samples = VK_SAMPLE_COUNT_1_BIT,
        .aspect = VK_IMAGE_ASPECT_COLOR_BIT};
    VkImageCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_2D, .format = image.fmt, .extent = {width, height, 1},
        .mipLevels = 1, .arrayLayers = 1, .samples = image.samples,
        .tiling = linear ? VK_IMAGE_TILING_LINEAR : VK_IMAGE_TILING_OPTIMAL,
        .usage = U_RT, .sharingMode = VK_SHARING_MODE_EXCLUSIVE};
    VKC(vkCreateImage(dev, &ci, NULL, &image.img));
    VkMemoryRequirements req;
    vkGetImageMemoryRequirements(dev, image.img, &req);
    image.mem = mem_alloc(req, 0, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    VKC(vkBindImageMemory(dev, image.img, image.mem, 0));
    VkImageViewCreateInfo vi = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = image.img, .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = image.fmt,
        .subresourceRange = {image.aspect, 0, 1, 0, 1}};
    VKC(vkCreateImageView(dev, &vi, NULL, &image.view));
    image.sview = image.view;
    return image;
}

static int render_case(unsigned width, unsigned height, unsigned passes, unsigned draws, bool linear)
{
    if (getenv("QUASAR_RENDER_CLEAR_ONLY")) draws = 0;
    bool inset = getenv("QUASAR_RENDER_INSET_DRAW") != NULL;
    Img image = bench_image(width, height, linear);
    RpDesc rd = {.ncolor = 1, .color = {image.fmt},
        .color_final = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkRenderPass rp = rp_new(&rd);
    VkFramebuffer fb = fb_new(rp, 1, &image.view, width, height);
    PipeDesc pd = pipe_defaults(rp, "fstri.vert", "perf-solid.frag", 1);
    VkPipeline pipe = pipe_new(&pd);
    double gpu[7], cpu[7];
    unsigned wrong = 0, guards = 0;
    for (unsigned rep = 0; rep < 8; ++rep) {
        VkCommandBuffer reset = cb_begin();
        reset_queries(reset, queries, 0, 2);
        finish(reset);
        uint64_t begin = bench_ns();
        VkCommandBuffer cb = cb_begin();
        stamp(cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, queries, 0);
        VkViewport vp = {0, 0, (float)width, (float)height, 0, 1};
        VkRect2D scissor = {{0, 0}, {width, height}};
        if (inset) scissor = (VkRect2D){{17, 23}, {width - 39, height - 51}};
        vkCmdSetViewport(cb, 0, 1, &vp);
        vkCmdSetScissor(cb, 0, 1, &scissor);
        for (unsigned pass = 0; pass < passes; ++pass) {
            VkClearValue clear = {.color = {{0, 0, 0, 1}}};
            rp_begin(cb, rp, fb, width, height, 1, &clear);
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe);
            for (unsigned draw = 0; draw < draws; ++draw) {
                float pc[16] = {1, 0, 1, 1};
                push(cb, pc);
                vkCmdDraw(cb, 3, 1, 0, 0);
            }
            vkCmdEndRenderPass(cb);
        }
        stamp(cb, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, queries, 1);
        uint64_t recorded = bench_ns();
        finish(cb);
        uint64_t ts[2];
        VKC(query_results(dev, queries, 0, 2, sizeof(ts), ts, sizeof(uint64_t),
                         VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT));
        double ms = (double)(ts[1] - ts[0]) * props.limits.timestampPeriod / 1e6;
        if (rep) { gpu[rep - 1] = ms; cpu[rep - 1] = (recorded - begin) / 1e6; }
        Buf rb = buf_new((VkDeviceSize)width * height * 4 + 512, 0);
        read_image(&image, &rb, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        for (unsigned p = 0; p < width * height; ++p)
            for (unsigned c = 0; c < 4; ++c) {
                bool colored = draws && (!inset ||
                    (p % width >= 17 && p % width < width - 22 && p / width >= 23 && p / width < height - 28));
                wrong += rb.map[256 + p * 4 + c] != (c == 3 || (colored && c != 1) ? 255 : 0);
            }
        for (unsigned i = 0; i < 256; ++i)
            guards += rb.map[i] != 0xa5 || rb.map[256 + width * height * 4 + i] != 0xa5;
        printf("render_sample width=%u height=%u passes=%u draws=%u linear=%u rep=%u gpu_ms=%.6f wrong=%u guards=%u\n",
               width, height, passes, draws, linear, rep, ms, wrong, guards);
        drop_buffer(&rb);
        if (wrong || guards) return 1;
    }
    printf("render_bench=PASS width=%u height=%u passes=%u draws=%u linear=%u gpu_median_ms=%.6f record_median_ms=%.6f samples=7 wrong=%u guards=%u\n",
           width, height, passes, draws, linear, middle(gpu, 7), middle(cpu, 7), wrong, guards);
    vkDestroyPipeline(dev, pipe, NULL);
    vkDestroyFramebuffer(dev, fb, NULL);
    vkDestroyRenderPass(dev, rp, NULL);
    drop_image(&image);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc != 3) return 2;
    setvbuf(stdout, NULL, _IONBF, 0);
    spv_dir = argv[2];
    init_vulkan(argv[1]);
#define LOAD_EXTRA(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n); if (!n) return 1;
    EXTRA_FUNCS(LOAD_EXTRA)
    stamp = (PFN_vkCmdWriteTimestamp)vkGetDeviceProcAddr(dev, "vkCmdWriteTimestamp");
    reset_queries = (PFN_vkCmdResetQueryPool)vkGetDeviceProcAddr(dev, "vkCmdResetQueryPool");
    query_results = (PFN_vkGetQueryPoolResults)vkGetDeviceProcAddr(dev, "vkGetQueryPoolResults");
    PFN_vkCreateQueryPool create_queries = (PFN_vkCreateQueryPool)vkGetDeviceProcAddr(dev, "vkCreateQueryPool");
    PFN_vkDestroyQueryPool destroy_queries = (PFN_vkDestroyQueryPool)vkGetDeviceProcAddr(dev, "vkDestroyQueryPool");
    if (!stamp || !reset_queries || !query_results || !create_queries || !destroy_queries) return 1;
    VkQueryPoolCreateInfo qi = {.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
        .queryType = VK_QUERY_TYPE_TIMESTAMP, .queryCount = 2};
    VKC(create_queries(dev, &qi, NULL, &queries));
    int failed = 0;
    for (unsigned linear = 0; linear < 2 && !failed; ++linear) {
        failed = render_case(128, 128, 256, 1, linear);
        if (!failed) failed = render_case(512, 512, 32, 8, linear);
        if (!failed) failed = render_case(1920, 1080, 4, 4, linear);
        if (!failed) failed = render_case(3840, 2160, 2, 2, linear);
    }
    destroy_queries(dev, queries, NULL);
    vkDestroyDevice(dev, NULL);
    printf("renderpass_throughput_probe=%s game_tested=0\n", failed ? "FAIL" : "PASS");
    return failed;
}
