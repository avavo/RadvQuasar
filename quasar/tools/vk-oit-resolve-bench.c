/* SPDX-License-Identifier: MIT */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#define QUASAR_IMAGE_MEMORY_NO_MAIN
#include "vk-image-memory-probe.c"
#pragma clang diagnostic pop
#include <math.h>

static PFN_vkCmdWriteTimestamp stamp;
static PFN_vkCmdResetQueryPool reset_queries;
static PFN_vkGetQueryPoolResults query_results;
static VkQueryPool queries;
static bool divergent_lists;

static unsigned active_layers(unsigned p, unsigned layers)
{
    p &= 255;
    return divergent_lists ? (p % 5 ? p % layers + 1 : 0) : layers;
}

static unsigned depth_rank(unsigned p, unsigned k, unsigned layers)
{
    return (k * 7 + (divergent_lists ? p % layers : 0)) % layers;
}

typedef struct { uint32_t next, color, depth, padding; } Node;

static double middle(double *v, unsigned n)
{
    for (unsigned i = 1; i < n; ++i)
        for (unsigned j = i; j && v[j - 1] > v[j]; --j) {
            double t = v[j]; v[j] = v[j - 1]; v[j - 1] = t;
        }
    return v[n / 2];
}

static uint32_t color_for(unsigned p, unsigned k)
{
    return (32 + ((p * 13 + k * 37) & 127)) |
        ((48 + ((p * 3 + k * 19) & 127)) << 8) |
        ((16 + ((p * 7 + k * 11) & 127)) << 16) | (96u << 24);
}

static void expected_pixel(unsigned p, unsigned layers, unsigned sort, uint8_t result[4])
{
    float dst[4] = {0};
    unsigned order[16], active = active_layers(p, layers);
    for (unsigned j = 0; j < active; ++j) order[j] = j;
    if (sort)
        for (unsigned j = 1; j < active; ++j)
            for (unsigned k = j; k && depth_rank(p, order[k], layers) < depth_rank(p, order[k - 1], layers); --k) {
                unsigned t = order[k]; order[k] = order[k - 1]; order[k - 1] = t;
            }
    for (unsigned j = 0; j < active; ++j) {
        unsigned k = order[j];
        uint32_t packed = color_for(p & 255, k);
        float src[4];
        for (unsigned c = 0; c < 4; ++c) src[c] = (float)((packed >> (c * 8)) & 255) / 255;
        float alpha = src[3] + dst[3] * (1 - src[3]);
        for (unsigned c = 0; c < 3; ++c)
            dst[c] = (src[c] * src[3] + dst[c] * dst[3] * (1 - src[3])) / alpha;
        dst[3] = alpha;
    }
    for (unsigned c = 0; c < 4; ++c) result[c] = (uint8_t)lroundf(dst[c] * 255);
}

static unsigned buffer_guards(const Buf *b, size_t bytes)
{
    unsigned wrong = 0;
    for (unsigned i = 0; i < 256; ++i)
        wrong += b->map[i] != 0xa5 || b->map[256 + bytes + i] != 0xa5;
    return wrong;
}

static int run_case(unsigned width, unsigned height, unsigned layers, unsigned sort)
{
    size_t pixels = (size_t)width * height, node_bytes = pixels * layers * sizeof(Node);
    Img heads = img_new(VK_FORMAT_R32_UINT, width, height, 1, 1, VK_SAMPLE_COUNT_1_BIT,
        VK_IMAGE_USAGE_STORAGE_BIT | U_XFER | VK_IMAGE_USAGE_SAMPLED_BIT);
    Img target = img_new(VK_FORMAT_R8G8B8A8_UNORM, width, height, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_RT);
    Buf nodes = buf_new(node_bytes + 512, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    Buf counter = buf_new(516, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    Buf constants = buf_new(144, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
    Buf upload = buf_new(pixels * 4, 0);
    Buf output = buf_new(pixels * 4 + 512, 0);
    Buf heads_read = buf_new(pixels * 4 + 512, 0);
    memset(nodes.map, 0xa5, nodes.size);
    for (unsigned p = 0; p < pixels; ++p) {
        unsigned active = active_layers(p, layers);
        ((uint32_t *)upload.map)[p] = active ? p * layers : UINT32_MAX;
        for (unsigned k = 0; k < layers; ++k) {
            float depth = (float)(depth_rank(p, k, layers) + 1) / (layers + 1);
            Node n = {k + 1 >= active ? UINT32_MAX : p * layers + k + 1,
                color_for(p & 255, k), 0, 0x5a5a5a5a};
            memcpy(&n.depth, &depth, 4);
            memcpy(nodes.map + 256 + ((size_t)p * layers + k) * sizeof(n), &n, sizeof(n));
        }
    }
    uint32_t params[4] = {0, sort, (uint32_t)(pixels * layers), 16};
    memcpy(constants.map + 128, params, sizeof(params));
    VkDescriptorSet set;
    VkDescriptorSetAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = dpool, .descriptorSetCount = 1, .pSetLayouts = &dsl};
    VKC(vkAllocateDescriptorSets(dev, &ai, &set));
    VkDescriptorBufferInfo bi[3] = {{constants.buf, 0, 144}, {nodes.buf, 256, node_bytes}, {counter.buf, 256, 4}};
    VkDescriptorImageInfo ii = {.imageView = heads.view, .imageLayout = VK_IMAGE_LAYOUT_GENERAL};
    VkWriteDescriptorSet writes[4];
    unsigned bindings[4] = {0, 2, 3, 4};
    for (unsigned i = 0; i < 4; ++i)
        writes[i] = (VkWriteDescriptorSet){.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstSet = set, .dstBinding = bindings[i], .descriptorCount = 1,
            .descriptorType = i == 0 ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER :
                i == 1 ? VK_DESCRIPTOR_TYPE_STORAGE_IMAGE : VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
            .pImageInfo = i == 1 ? &ii : NULL, .pBufferInfo = i == 1 ? NULL : &bi[i == 0 ? 0 : i - 1]};
    vkUpdateDescriptorSets(dev, 4, writes, 0, NULL);
    RpDesc rd = {.ncolor = 1, .color = {target.fmt}};
    VkRenderPass rp = rp_new(&rd);
    VkFramebuffer fb = fb_new(rp, 1, &target.view, width, height);
    PipeDesc pd = pipe_defaults(rp, "oit-combine.vert", "oit-combine.frag", 1);
    VkPipeline pipe = pipe_new(&pd);
    uint8_t expected[256][4];
    for (unsigned p = 0; p < 256; ++p) expected_pixel(p, layers, sort, expected[p]);
    unsigned wrong = 0, guards = 0, head_wrong = 0, counter_wrong = 0;
    double times[7];
    for (unsigned rep = 0; rep < 8; ++rep) {
        memset(counter.map, 0xa5, counter.size);
        VkCommandBuffer cb = cb_begin();
        reset_queries(cb, queries, 0, 2);
        VkMemoryBarrier host = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
            .srcAccessMask = VK_ACCESS_HOST_WRITE_BIT,
            .dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT | VK_ACCESS_SHADER_READ_BIT |
                VK_ACCESS_SHADER_WRITE_BIT | VK_ACCESS_UNIFORM_READ_BIT};
        vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_HOST_BIT,
            VK_PIPELINE_STAGE_TRANSFER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
            0, 1, &host, 0, NULL, 0, NULL);
        barrier(cb, &heads, rep ? VK_IMAGE_LAYOUT_GENERAL : VK_IMAGE_LAYOUT_UNDEFINED,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        VkBufferImageCopy copy = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
            .imageExtent = {width, height, 1}};
        vkCmdCopyBufferToImage(cb, upload.buf, heads.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
        barrier(cb, &heads, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL);
        stamp(cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, queries, 0);
        VkClearValue clear = {.color = {{0, 0, 0, 0}}};
        rp_begin(cb, rp, fb, width, height, 1, &clear);
        rect(cb, 0, 0, width, height);
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe);
        vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, playout, 0, 1, &set, 0, NULL);
        vkCmdDraw(cb, 3, 1, 0, 0);
        vkCmdEndRenderPass(cb);
        stamp(cb, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, queries, 1);
        host.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
        host.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
        vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_HOST_BIT,
            0, 1, &host, 0, NULL, 0, NULL);
        finish(cb);
        uint64_t ts[2];
        VKC(query_results(dev, queries, 0, 2, sizeof(ts), ts, sizeof(uint64_t),
            VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT));
        double ms = (ts[1] - ts[0]) * props.limits.timestampPeriod / 1e6;
        if (rep) times[rep - 1] = ms;
        read_image(&target, &output, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        read_image(&heads, &heads_read, VK_IMAGE_LAYOUT_GENERAL);
        for (unsigned p = 0; p < pixels; ++p) {
            uint32_t h;
            memcpy(&h, heads_read.map + 256 + p * 4, 4);
            head_wrong += h != UINT32_MAX;
            for (unsigned c = 0; c < 4; ++c)
                wrong += abs((int)output.map[256 + p * 4 + c] - expected[p & 255][c]) > 1;
        }
        counter_wrong += *(uint32_t *)(counter.map + 256) != 0;
        guards += buffer_guards(&nodes, node_bytes) + buffer_guards(&counter, 4) +
            buffer_guards(&output, pixels * 4) + buffer_guards(&heads_read, pixels * 4);
        printf("oit_sample width=%u height=%u layers=%u sort=%u rep=%u gpu_ms=%.6f wrong=%u guards=%u heads=%u counter=%u\n",
            width, height, layers, sort, rep, ms, wrong, guards, head_wrong, counter_wrong);
        if (wrong || guards || head_wrong || counter_wrong) return 1;
    }
    printf("oit_bench=PASS width=%u height=%u layers=%u sort=%u divergent=%u gpu_median_ms=%.6f samples=7 wrong=%u guards=%u heads=%u counter=%u\n",
        width, height, layers, sort, divergent_lists, middle(times, 7), wrong, guards, head_wrong, counter_wrong);
    vkDestroyPipeline(dev, pipe, NULL);
    vkDestroyFramebuffer(dev, fb, NULL);
    vkDestroyRenderPass(dev, rp, NULL);
    drop_image(&heads); drop_image(&target);
    drop_buffer(&nodes); drop_buffer(&counter); drop_buffer(&constants);
    drop_buffer(&upload); drop_buffer(&output); drop_buffer(&heads_read);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc != 3) return 2;
    setvbuf(stdout, NULL, _IONBF, 0);
    spv_dir = argv[2];
    divergent_lists = getenv("QUASAR_OIT_DIVERGENT") != NULL;
    probe_fragment_stores = true;
    init_vulkan(argv[1]);
    if (!feats.fragmentStoresAndAtomics) return 3;
#define LOAD_EXTRA(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n); if (!n) return 1;
    EXTRA_FUNCS(LOAD_EXTRA)
    stamp = (PFN_vkCmdWriteTimestamp)vkGetDeviceProcAddr(dev, "vkCmdWriteTimestamp");
    reset_queries = (PFN_vkCmdResetQueryPool)vkGetDeviceProcAddr(dev, "vkCmdResetQueryPool");
    query_results = (PFN_vkGetQueryPoolResults)vkGetDeviceProcAddr(dev, "vkGetQueryPoolResults");
    PFN_vkCreateQueryPool create_queries = (PFN_vkCreateQueryPool)vkGetDeviceProcAddr(dev, "vkCreateQueryPool");
    PFN_vkDestroyQueryPool destroy_queries = (PFN_vkDestroyQueryPool)vkGetDeviceProcAddr(dev, "vkDestroyQueryPool");
    if (!stamp || !reset_queries || !query_results || !create_queries || !destroy_queries) return 1;
    VkDescriptorSetLayoutBinding bindings[4] = {
        {0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL},
        {2, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL},
        {3, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL},
        {4, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL}};
    VkDescriptorSetLayoutCreateInfo di = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 4, .pBindings = bindings};
    VKC(vkCreateDescriptorSetLayout(dev, &di, NULL, &dsl));
    VkPipelineLayoutCreateInfo li = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1, .pSetLayouts = &dsl};
    VKC(vkCreatePipelineLayout(dev, &li, NULL, &playout));
    VkDescriptorPoolSize sizes[3] = {{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 8},
        {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 8}, {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 16}};
    VkDescriptorPoolCreateInfo pi = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets = 8, .poolSizeCount = 3, .pPoolSizes = sizes};
    VKC(vkCreateDescriptorPool(dev, &pi, NULL, &dpool));
    VkQueryPoolCreateInfo qi = {.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
        .queryType = VK_QUERY_TYPE_TIMESTAMP, .queryCount = 2};
    VKC(create_queries(dev, &qi, NULL, &queries));
    int failed = run_case(256, 256, 4, 0);
    if (!failed) failed = run_case(256, 256, 4, 1);
    if (!failed) failed = run_case(256, 256, 16, 1);
    if (!failed) failed = run_case(512, 512, 16, 1);
    destroy_queries(dev, queries, NULL);
    vkDestroyDevice(dev, NULL);
    printf("oit_resolve_probe=%s game_tested=0\n", failed ? "FAIL" : "PASS");
    return failed;
}
