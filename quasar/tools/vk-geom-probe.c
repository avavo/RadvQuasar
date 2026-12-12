/* 0025: geometry/streamout paths that DXVK D3D10/11 and vkd3d use, beyond vk-dxvk-probe's VS-only
 * transform feedback: GS stream output, multiple streams, DrawAuto, pipeline statistics with GS,
 * primitives generated and tessellation + GS amplification. Each case checks exact values; run it on
 * the stock driver and on the ICD and compare. Reuses the Level 1 helpers like vk-dxvk-probe. */
#define _GNU_SOURCE /* clock_gettime under -std=c11 */
#include <time.h>
#define main quasar_level1_main
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#pragma clang diagnostic ignored "-Wunused-but-set-variable"
#pragma clang diagnostic ignored "-Wunused-function"
#include "vk-scenes.c"
#pragma clang diagnostic pop
#undef main

static PFN_vkCmdBindTransformFeedbackBuffersEXT bind_xfb;
static PFN_vkCmdBeginTransformFeedbackEXT begin_xfb;
static PFN_vkCmdEndTransformFeedbackEXT end_xfb;
static PFN_vkCmdDrawIndirectByteCountEXT draw_byte_count;
static PFN_vkCreateQueryPool create_queries;
static PFN_vkCmdResetQueryPool reset_queries;
static PFN_vkCmdBeginQueryIndexedEXT begin_query;
static PFN_vkCmdEndQueryIndexedEXT end_query;
static PFN_vkGetQueryPoolResults get_queries;
static VkPhysicalDeviceTransformFeedbackFeaturesEXT xfb;
static VkPhysicalDeviceTransformFeedbackPropertiesEXT xfb_props;
static VkPhysicalDevicePrimitivesGeneratedQueryFeaturesEXT pgq;
static bool has_pgq;
static VkRenderPass rp;
static VkFramebuffer fb;
static VkPipelineLayout layout;

enum { G = 256 };

static bool ext_has(const VkExtensionProperties *exts, uint32_t n, const char *name)
{
    for (uint32_t i = 0; i < n; i++)
        if (!strcmp(exts[i].extensionName, name))
            return true;
    return false;
}

static int init_probe(const char *driver)
{
    bool system = !strcmp(driver, "system");
    void *lib = dlopen(system ? "libvulkan.so" : driver, RTLD_NOW | RTLD_LOCAL);
    if (!lib) { printf("FAIL dlopen %s\n", dlerror()); return 1; }
    gipa = (PFN_vkGetInstanceProcAddr)dlsym(lib, system ? "vkGetInstanceProcAddr" : "vk_icdGetInstanceProcAddr");
    if (!gipa) return 1;
    p_vkCreateInstance = (PFN_vkCreateInstance)gipa(NULL, "vkCreateInstance");
    VkApplicationInfo app = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .pApplicationName = "quasar-0025-geom",
                             .apiVersion = VK_API_VERSION_1_1};
    VkInstanceCreateInfo ici = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app};
    VKC(p_vkCreateInstance(&ici, NULL, &inst));
#define ILOAD(n) n = (PFN_##n)gipa(inst, #n); if (!n) { printf("FAIL missing %s\n", #n); return 1; }
    INST_FUNCS(ILOAD)
#undef ILOAD
    PFN_vkGetPhysicalDeviceFeatures2 get_features2 =
        (PFN_vkGetPhysicalDeviceFeatures2)gipa(inst, "vkGetPhysicalDeviceFeatures2");
    PFN_vkGetPhysicalDeviceProperties2 get_props2 =
        (PFN_vkGetPhysicalDeviceProperties2)gipa(inst, "vkGetPhysicalDeviceProperties2");
    PFN_vkEnumerateDeviceExtensionProperties enum_extensions =
        (PFN_vkEnumerateDeviceExtensionProperties)gipa(inst, "vkEnumerateDeviceExtensionProperties");
    uint32_t n = 1;
    VkResult er = vkEnumeratePhysicalDevices(inst, &n, &phys);
    if ((er != VK_SUCCESS && er != VK_INCOMPLETE) || !n) return 1;
    vkGetPhysicalDeviceProperties(phys, &props);
    vkGetPhysicalDeviceMemoryProperties(phys, &memprops);
    static VkExtensionProperties exts[512];
    uint32_t nexts = ARRAY_LEN(exts);
    VKC(enum_extensions(phys, NULL, &nexts, exts));
    if (!ext_has(exts, nexts, "VK_EXT_transform_feedback")) { printf("SKIP VK_EXT_transform_feedback\n"); return 3; }
    has_pgq = ext_has(exts, nexts, "VK_EXT_primitives_generated_query");

    pgq = (VkPhysicalDevicePrimitivesGeneratedQueryFeaturesEXT){
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRIMITIVES_GENERATED_QUERY_FEATURES_EXT};
    xfb = (VkPhysicalDeviceTransformFeedbackFeaturesEXT){
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TRANSFORM_FEEDBACK_FEATURES_EXT, .pNext = has_pgq ? &pgq : NULL};
    VkPhysicalDeviceFeatures2 f = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &xfb};
    get_features2(phys, &f);
    xfb_props = (VkPhysicalDeviceTransformFeedbackPropertiesEXT){
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TRANSFORM_FEEDBACK_PROPERTIES_EXT};
    VkPhysicalDeviceProperties2 p2 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &xfb_props};
    get_props2(phys, &p2);
    has_pgq = has_pgq && pgq.primitivesGeneratedQuery;
    xfb.pNext = has_pgq ? &pgq : NULL;
    printf("CAPS transformFeedback=%u geometryStreams=%u streams=%u buffers=%u queries=%u draw=%u "
           "geometryShader=%u tessellationShader=%u pipelineStatisticsQuery=%u primitivesGeneratedQuery=%u\n",
           xfb.transformFeedback, xfb.geometryStreams, xfb_props.maxTransformFeedbackStreams,
           xfb_props.maxTransformFeedbackBuffers, xfb_props.transformFeedbackQueries, xfb_props.transformFeedbackDraw,
           f.features.geometryShader, f.features.tessellationShader, f.features.pipelineStatisticsQuery, has_pgq);
    if (!xfb.transformFeedback) { printf("SKIP transformFeedback=0\n"); return 3; }

    feats = (VkPhysicalDeviceFeatures){.geometryShader = f.features.geometryShader,
                                       .tessellationShader = f.features.tessellationShader,
                                       .pipelineStatisticsQuery = f.features.pipelineStatisticsQuery, .inheritedQueries = f.features.inheritedQueries};
    pgq.primitivesGeneratedQueryWithRasterizerDiscard = VK_FALSE;
    pgq.primitivesGeneratedQueryWithNonZeroStreams = VK_FALSE;
    VkQueueFamilyProperties qf[16];
    uint32_t nq = ARRAY_LEN(qf);
    vkGetPhysicalDeviceQueueFamilyProperties(phys, &nq, qf);
    qfam = ~0u;
    for (uint32_t i = 0; i < nq; i++)
        if (qf[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) { qfam = i; break; }
    if (qfam == ~0u) return 3;
    float priority = 1;
    VkDeviceQueueCreateInfo qi = {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueFamilyIndex = qfam,
                                  .queueCount = 1, .pQueuePriorities = &priority};
    const char *enabled[2] = {"VK_EXT_transform_feedback", "VK_EXT_primitives_generated_query"};
    VkDeviceCreateInfo di = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .pNext = &xfb, .queueCreateInfoCount = 1,
                             .pQueueCreateInfos = &qi, .enabledExtensionCount = has_pgq ? 2 : 1,
                             .ppEnabledExtensionNames = enabled, .pEnabledFeatures = &feats};
    VKC(vkCreateDevice(phys, &di, NULL, &dev));
#define DLOAD(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n); if (!n) { printf("FAIL missing %s\n", #n); return 1; }
    DEV_FUNCS(DLOAD)
#undef DLOAD
    vkGetDeviceQueue(dev, qfam, 0, &queue);
    VkCommandPoolCreateInfo pool = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .queueFamilyIndex = qfam};
    VKC(vkCreateCommandPool(dev, &pool, NULL, &cpool));
#define EXTRA(v, n) v = (PFN_##n)vkGetDeviceProcAddr(dev, #n)
    EXTRA(bind_xfb, vkCmdBindTransformFeedbackBuffersEXT);
    EXTRA(begin_xfb, vkCmdBeginTransformFeedbackEXT);
    EXTRA(end_xfb, vkCmdEndTransformFeedbackEXT);
    EXTRA(draw_byte_count, vkCmdDrawIndirectByteCountEXT);
    EXTRA(create_queries, vkCreateQueryPool);
    EXTRA(reset_queries, vkCmdResetQueryPool);
    EXTRA(begin_query, vkCmdBeginQueryIndexedEXT);
    EXTRA(end_query, vkCmdEndQueryIndexedEXT);
    EXTRA(get_queries, vkGetQueryPoolResults);
#undef EXTRA
    if (!bind_xfb || !begin_xfb || !end_xfb || !create_queries || !begin_query || !end_query || !get_queries)
        return 1;

    VkSubpassDescription sub = {.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS};
    VkRenderPassCreateInfo rpci = {.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO, .subpassCount = 1,
                                   .pSubpasses = &sub};
    VKC(vkCreateRenderPass(dev, &rpci, NULL, &rp));
    VkFramebufferCreateInfo fbci = {.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO, .renderPass = rp, .width = 1,
                                    .height = 1, .layers = 1};
    VKC(vkCreateFramebuffer(dev, &fbci, NULL, &fb));
    VkPipelineLayoutCreateInfo lci = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    VKC(vkCreatePipelineLayout(dev, &lci, NULL, &layout));
    printf("DEVICE name=%s api=%u.%u.%u\n", props.deviceName, VK_VERSION_MAJOR(props.apiVersion),
           VK_VERSION_MINOR(props.apiVersion), VK_VERSION_PATCH(props.apiVersion));
    return 0;
}

static VkShaderModule probe_shader(const char *name)
{
    char path[1024];
    if (snprintf(path, sizeof(path), "%s/%s", spv_dir, name) >= (int)sizeof(path)) exit(2);
    FILE *file = fopen(path, "rb");
    if (!file) { printf("FAIL open %s\n", path); exit(2); }
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    rewind(file);
    if (size <= 0 || (size & 3)) exit(2);
    uint32_t *words = malloc((size_t)size);
    if (!words || fread(words, 1, (size_t)size, file) != (size_t)size) exit(2);
    fclose(file);
    VkShaderModuleCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = (size_t)size,
                                   .pCode = words};
    VkShaderModule module;
    VKC(vkCreateShaderModule(dev, &ci, NULL, &module));
    free(words);
    return module;
}

/* Graphics pipeline from up to four stages (VS, TCS, TES, GS in that order, by file suffix). */
static VkPipeline make_pipeline(const char *const *names, unsigned count, VkPrimitiveTopology topology, bool discard,
                                bool vertex_input)
{
    VkPipelineShaderStageCreateInfo stages[4];
    for (unsigned i = 0; i < count; i++) {
        const char *s = names[i];
        VkShaderStageFlagBits stage = strstr(s, ".geom") ? VK_SHADER_STAGE_GEOMETRY_BIT
                                      : strstr(s, ".tesc") ? VK_SHADER_STAGE_TESSELLATION_CONTROL_BIT
                                      : strstr(s, ".tese") ? VK_SHADER_STAGE_TESSELLATION_EVALUATION_BIT
                                                           : VK_SHADER_STAGE_VERTEX_BIT;
        stages[i] = (VkPipelineShaderStageCreateInfo){.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                                                      .stage = stage, .module = probe_shader(s), .pName = "main"};
    }
    VkVertexInputBindingDescription binding = {0, 16, VK_VERTEX_INPUT_RATE_VERTEX};
    VkVertexInputAttributeDescription attribute = {0, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 0};
    VkPipelineVertexInputStateCreateInfo vi = {.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
                                               .vertexBindingDescriptionCount = vertex_input,
                                               .pVertexBindingDescriptions = &binding,
                                               .vertexAttributeDescriptionCount = vertex_input,
                                               .pVertexAttributeDescriptions = &attribute};
    VkPipelineInputAssemblyStateCreateInfo ia = {.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
                                                 .topology = topology};
    VkPipelineTessellationStateCreateInfo ts = {.sType = VK_STRUCTURE_TYPE_PIPELINE_TESSELLATION_STATE_CREATE_INFO,
                                                .patchControlPoints = 3};
    VkViewport viewport = {0, 0, 1, 1, 0, 1};
    VkRect2D scissor = {{0, 0}, {1, 1}};
    VkPipelineViewportStateCreateInfo vp = {.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
                                            .viewportCount = 1, .pViewports = &viewport, .scissorCount = 1,
                                            .pScissors = &scissor};
    VkPipelineRasterizationStateCreateInfo rs = {.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
                                                 .rasterizerDiscardEnable = discard,
                                                 .polygonMode = VK_POLYGON_MODE_FILL, .lineWidth = 1};
    VkPipelineMultisampleStateCreateInfo ms = {.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
                                               .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT};
    bool tess = topology == VK_PRIMITIVE_TOPOLOGY_PATCH_LIST;
    VkGraphicsPipelineCreateInfo pci = {.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
                                        .stageCount = count, .pStages = stages, .pVertexInputState = &vi,
                                        .pInputAssemblyState = &ia, .pTessellationState = tess ? &ts : NULL,
                                        .pViewportState = discard ? NULL : &vp, .pRasterizationState = &rs,
                                        .pMultisampleState = discard ? NULL : &ms, .layout = layout,
                                        .renderPass = rp};
    VkPipeline pipeline;
    VKC(vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &pci, NULL, &pipeline));
    return pipeline;
}

static VkQueryPool make_queries(VkQueryType type, uint32_t count, VkQueryPipelineStatisticFlags stats)
{
    VkQueryPoolCreateInfo qci = {.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO, .queryType = type,
                                 .queryCount = count, .pipelineStatistics = stats};
    VkQueryPool pool;
    VKC(create_queries(dev, &qci, NULL, &pool));
    return pool;
}

static void begin_pass(VkCommandBuffer cb, VkPipeline pipeline)
{
    VkRenderPassBeginInfo ri = {.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO, .renderPass = rp, .framebuffer = fb,
                                .renderArea = {{0, 0}, {1, 1}}};
    vkCmdBeginRenderPass(cb, &ri, VK_SUBPASS_CONTENTS_INLINE);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
}

static void host_barrier(VkCommandBuffer cb)
{
    VkMemoryBarrier mb = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
                          .srcAccessMask = VK_ACCESS_TRANSFORM_FEEDBACK_WRITE_BIT_EXT |
                                           VK_ACCESS_TRANSFORM_FEEDBACK_COUNTER_WRITE_BIT_EXT,
                          .dstAccessMask = VK_ACCESS_HOST_READ_BIT};
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFORM_FEEDBACK_BIT_EXT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &mb, 0,
                         NULL, 0, NULL);
}

static Buf xfb_buffer(uint32_t vertices)
{
    Buf b = buf_new(G + vertices * 16 + G, VK_BUFFER_USAGE_TRANSFORM_FEEDBACK_BUFFER_BIT_EXT |
                                               VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
    memset(b.map, 0xa5, (size_t)b.size);
    return b;
}

static unsigned guards(const Buf *b, size_t offset, size_t used)
{
    unsigned wrong = 0;
    for (size_t i = 0; i < b->size; i++)
        if ((i < offset || i >= offset + used) && b->map[i] != 0xa5)
            wrong++;
    return wrong;
}

/* Compares `count` captured vec4s with (first + i*step + base_x, y, z, w) and prints the first few. */
static unsigned check_vertices(const char *tag, const Buf *b, uint32_t count, const float want0[4], float step)
{
    unsigned wrong = 0;
    for (uint32_t i = 0; i < count; i++) {
        float got[4];
        memcpy(got, b->map + G + 16 * i, 16);
        const float want[4] = {want0[0] + step * (float)i, want0[1], want0[2], want0[3]};
        for (unsigned j = 0; j < 4; j++)
            if (got[j] != want[j]) wrong++;
        if (getenv("QUASAR_GEOM_HEX")) {
            uint32_t raw[4];
            memcpy(raw, got, 16);
            printf("%s vertex=%u raw=%08x,%08x,%08x,%08x\n", tag, i, raw[0], raw[1], raw[2], raw[3]);
        } else if (i < 4 || got[0] != want[0])
            printf("%s vertex=%u values=%.9g,%.9g,%.9g,%.9g expected_x=%.9g\n", tag, i, got[0], got[1], got[2],
                   got[3], want[0]);
    }
    return wrong + guards(b, G, count * 16);
}

static int gs_xfb_test(void)
{
    if (!feats.geometryShader) { printf("SKIP geometryShader=0\n"); return 3; }
    const char *names[] = {"idx.vert.spv", "gs_xfb.geom.spv"};
    VkPipeline pipeline = make_pipeline(names, 2, VK_PRIMITIVE_TOPOLOGY_POINT_LIST, true, false);
    /* QUASAR_GEOM_SLACK=n binds n more vertices than needed: an implementation that writes past the
     * 16 captured vertices then shows up as guard violations instead of being clipped. */
    const uint32_t slack = getenv("QUASAR_GEOM_SLACK") ? (uint32_t)atoi(getenv("QUASAR_GEOM_SLACK")) : 0;
    Buf out = xfb_buffer(16 + slack), counter = buf_new(64, VK_BUFFER_USAGE_TRANSFORM_FEEDBACK_COUNTER_BUFFER_BIT_EXT);
    VkQueryPool queries = make_queries(VK_QUERY_TYPE_TRANSFORM_FEEDBACK_STREAM_EXT, 1, 0);
    VkCommandBuffer cb = cb_begin();
    reset_queries(cb, queries, 0, 1);
    begin_pass(cb, pipeline);
    VkDeviceSize offset = G, size = (16 + slack) * 16, zero = 0;
    bind_xfb(cb, 0, 1, &out.buf, &offset, &size);
    begin_query(cb, queries, 0, 0, 0);
    begin_xfb(cb, 0, 0, NULL, NULL);
    vkCmdDraw(cb, 8, 1, 0, 0);
    end_xfb(cb, 0, 1, &counter.buf, &zero);
    end_query(cb, queries, 0, 0);
    vkCmdEndRenderPass(cb);
    host_barrier(cb);
    cb_submit(cb);
    uint64_t q[2] = {0, 0};
    VkResult qs = get_queries(dev, queries, 0, 1, sizeof(q), q, sizeof(q), VK_QUERY_RESULT_64_BIT);
    const float want0[4] = {0.25f, 0.5f, 0.75f, 1};
    unsigned wrong = check_vertices("GS_XFB", &out, 16, want0, 1);
    for (uint32_t i = 16; i < 16 + slack; i++) {
        float got[4];
        memcpy(got, out.map + G + 16 * i, 16);
        if (out.map[G + 16 * i] != 0xa5)
            printf("GS_XFB extra vertex=%u values=%.9g,%.9g,%.9g,%.9g\n", i, got[0], got[1], got[2], got[3]);
    }
    uint32_t bytes;
    memcpy(&bytes, counter.map, 4);
    if (bytes != 256 || qs != VK_SUCCESS || q[0] != 16 || q[1] != 16) wrong++;
    printf("RESULT gs_xfb wrong=%u bytes=%u query=%llu/%llu status=%d expected=256,16/16\n", wrong, bytes,
           (unsigned long long)q[0], (unsigned long long)q[1], qs);
    return wrong ? 1 : 0;
}

static int gs_streams_test(void)
{
    if (!feats.geometryShader || !xfb.geometryStreams || xfb_props.maxTransformFeedbackStreams < 2 ||
        xfb_props.maxTransformFeedbackBuffers < 2) {
        printf("SKIP geometryStreams=%u streams=%u\n", xfb.geometryStreams, xfb_props.maxTransformFeedbackStreams);
        return 3;
    }
    const char *names[] = {"idx.vert.spv", "gs_streams.geom.spv"};
    VkPipeline pipeline = make_pipeline(names, 2, VK_PRIMITIVE_TOPOLOGY_POINT_LIST, true, false);
    Buf out0 = xfb_buffer(8), out1 = xfb_buffer(16);
    VkQueryPool queries = make_queries(VK_QUERY_TYPE_TRANSFORM_FEEDBACK_STREAM_EXT, 2, 0);
    VkCommandBuffer cb = cb_begin();
    reset_queries(cb, queries, 0, 2);
    begin_pass(cb, pipeline);
    VkBuffer bufs[2] = {out0.buf, out1.buf};
    VkDeviceSize offsets[2] = {G, G}, sizes[2] = {8 * 16, 16 * 16};
    bind_xfb(cb, 0, 2, bufs, offsets, sizes);
    begin_query(cb, queries, 0, 0, 0);
    begin_query(cb, queries, 1, 0, 1);
    begin_xfb(cb, 0, 0, NULL, NULL);
    vkCmdDraw(cb, 8, 1, 0, 0);
    end_xfb(cb, 0, 0, NULL, NULL);
    end_query(cb, queries, 1, 1);
    end_query(cb, queries, 0, 0);
    vkCmdEndRenderPass(cb);
    host_barrier(cb);
    cb_submit(cb);
    uint64_t q[4] = {0};
    VkResult qs = get_queries(dev, queries, 0, 2, sizeof(q), q, 16, VK_QUERY_RESULT_64_BIT);
    const float w0[4] = {0.25f, 0.5f, 0.75f, 1}, w1[4] = {0.5f, 1.5f, 2.5f, 3.5f};
    unsigned wrong = check_vertices("STREAM0", &out0, 8, w0, 1) + check_vertices("STREAM1", &out1, 16, w1, 1);
    if (qs != VK_SUCCESS || q[0] != 8 || q[1] != 8 || q[2] != 16 || q[3] != 16) wrong++;
    printf("RESULT gs_streams wrong=%u query0=%llu/%llu query1=%llu/%llu status=%d expected=8/8,16/16\n", wrong,
           (unsigned long long)q[0], (unsigned long long)q[1], (unsigned long long)q[2], (unsigned long long)q[3], qs);
    return wrong ? 1 : 0;
}

static int draw_auto_test(void)
{
    if (!draw_byte_count || !xfb_props.transformFeedbackDraw) {
        printf("SKIP transformFeedbackDraw=%u\n", xfb_props.transformFeedbackDraw);
        return 3;
    }
    const char *first[] = {"xfb.vert.spv"}, *second[] = {"drawauto.vert.spv"};
    VkPipeline p1 = make_pipeline(first, 1, VK_PRIMITIVE_TOPOLOGY_POINT_LIST, true, false);
    VkPipeline p2 = make_pipeline(second, 1, VK_PRIMITIVE_TOPOLOGY_POINT_LIST, true, true);
    /* The first capture starts at offset 0 so DrawAuto's vertices line up with the vertex buffer. */
    Buf a = buf_new(8 * 16, VK_BUFFER_USAGE_TRANSFORM_FEEDBACK_BUFFER_BIT_EXT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
    Buf b = xfb_buffer(8), counter = buf_new(64, VK_BUFFER_USAGE_TRANSFORM_FEEDBACK_COUNTER_BUFFER_BIT_EXT);
    VkCommandBuffer cb = cb_begin();
    begin_pass(cb, p1);
    VkDeviceSize zero = 0, size_a = 8 * 16, offset_b = G, size_b = 8 * 16;
    bind_xfb(cb, 0, 1, &a.buf, &zero, &size_a);
    begin_xfb(cb, 0, 0, NULL, NULL);
    vkCmdDraw(cb, 8, 1, 0, 0);
    end_xfb(cb, 0, 1, &counter.buf, &zero);
    vkCmdEndRenderPass(cb);
    VkMemoryBarrier mb = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
                          .srcAccessMask = VK_ACCESS_TRANSFORM_FEEDBACK_WRITE_BIT_EXT |
                                           VK_ACCESS_TRANSFORM_FEEDBACK_COUNTER_WRITE_BIT_EXT,
                          .dstAccessMask = VK_ACCESS_TRANSFORM_FEEDBACK_COUNTER_READ_BIT_EXT |
                                           VK_ACCESS_INDIRECT_COMMAND_READ_BIT |
                                           VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT};
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFORM_FEEDBACK_BIT_EXT,
                         VK_PIPELINE_STAGE_DRAW_INDIRECT_BIT | VK_PIPELINE_STAGE_VERTEX_INPUT_BIT, 0, 1, &mb, 0, NULL,
                         0, NULL);
    begin_pass(cb, p2);
    vkCmdBindVertexBuffers(cb, 0, 1, &a.buf, &zero);
    bind_xfb(cb, 0, 1, &b.buf, &offset_b, &size_b);
    begin_xfb(cb, 0, 0, NULL, NULL);
    draw_byte_count(cb, 1, 0, counter.buf, 0, 0, 16);
    end_xfb(cb, 0, 0, NULL, NULL);
    vkCmdEndRenderPass(cb);
    host_barrier(cb);
    cb_submit(cb);
    uint32_t bytes;
    memcpy(&bytes, counter.map, 4);
    const float want0[4] = {100.25f, 100.5f, 100.75f, 101};
    unsigned wrong = check_vertices("DRAWAUTO", &b, 8, want0, 1);
    if (bytes != 128) wrong++;
    printf("RESULT draw_auto wrong=%u first_pass_bytes=%u expected=128\n", wrong, bytes);
    return wrong ? 1 : 0;
}

static int pipestats_test(void)
{
    if (!feats.pipelineStatisticsQuery || !feats.geometryShader) {
        printf("SKIP pipelineStatisticsQuery=%u geometryShader=%u\n", feats.pipelineStatisticsQuery,
               feats.geometryShader);
        return 3;
    }
    const VkQueryPipelineStatisticFlags stats =
        VK_QUERY_PIPELINE_STATISTIC_INPUT_ASSEMBLY_VERTICES_BIT | VK_QUERY_PIPELINE_STATISTIC_INPUT_ASSEMBLY_PRIMITIVES_BIT |
        VK_QUERY_PIPELINE_STATISTIC_VERTEX_SHADER_INVOCATIONS_BIT |
        VK_QUERY_PIPELINE_STATISTIC_GEOMETRY_SHADER_INVOCATIONS_BIT |
        VK_QUERY_PIPELINE_STATISTIC_GEOMETRY_SHADER_PRIMITIVES_BIT;
    const char *gs[] = {"idx.vert.spv", "gs_xfb.geom.spv"}, *vs[] = {"idx.vert.spv"};
    VkPipeline with_gs = make_pipeline(gs, 2, VK_PRIMITIVE_TOPOLOGY_POINT_LIST, true, false);
    VkPipeline vs_only = make_pipeline(vs, 1, VK_PRIMITIVE_TOPOLOGY_POINT_LIST, true, false);
    VkQueryPool queries = make_queries(VK_QUERY_TYPE_PIPELINE_STATISTICS, 2, stats);
    VkCommandBuffer cb = cb_begin();
    reset_queries(cb, queries, 0, 2);
    begin_pass(cb, with_gs);
    begin_query(cb, queries, 0, 0, 0);
    vkCmdDraw(cb, 8, 1, 0, 0);
    end_query(cb, queries, 0, 0);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, vs_only);
    begin_query(cb, queries, 1, 0, 0);
    vkCmdDraw(cb, 8, 1, 0, 0);
    end_query(cb, queries, 1, 0);
    vkCmdEndRenderPass(cb);
    cb_submit(cb);
    uint64_t r[10] = {0};
    VkResult qs = get_queries(dev, queries, 0, 2, sizeof(r), r, 5 * 8, VK_QUERY_RESULT_64_BIT);
    const uint64_t want[10] = {8, 8, 8, 8, 16, 8, 8, 8, 0, 0};
    unsigned wrong = qs != VK_SUCCESS;
    for (unsigned i = 0; i < 10; i++)
        if (r[i] != want[i]) wrong++;
    printf("RESULT pipestats wrong=%u gs=ia_verts:%llu,ia_prims:%llu,vs:%llu,gs_inv:%llu,gs_prims:%llu "
           "vs_only=%llu,%llu,%llu,%llu,%llu status=%d expected=8,8,8,8,16 8,8,8,0,0\n",
           wrong, (unsigned long long)r[0], (unsigned long long)r[1], (unsigned long long)r[2],
           (unsigned long long)r[3], (unsigned long long)r[4], (unsigned long long)r[5], (unsigned long long)r[6],
           (unsigned long long)r[7], (unsigned long long)r[8], (unsigned long long)r[9], qs);
    return wrong ? 1 : 0;
}

static int inherited_query_test(void)
{
    if (!feats.inheritedQueries || !feats.pipelineStatisticsQuery || !feats.geometryShader) {
        printf("SKIP inherited queries or geometry shader unavailable\n"); return 3;
    }
    VkQueryPipelineStatisticFlags stats = VK_QUERY_PIPELINE_STATISTIC_GEOMETRY_SHADER_PRIMITIVES_BIT;
    const char *gs[] = {"idx.vert.spv", "gs_xfb.geom.spv"};
    VkPipeline pipeline = make_pipeline(gs, 2, VK_PRIMITIVE_TOPOLOGY_POINT_LIST, true, false);
    VkQueryPool queries = make_queries(VK_QUERY_TYPE_PIPELINE_STATISTICS, 1, stats);
    VkCommandBufferAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = cpool, .level = VK_COMMAND_BUFFER_LEVEL_SECONDARY, .commandBufferCount = 1};
    VkCommandBuffer secondary;
    VKC(vkAllocateCommandBuffers(dev, &ai, &secondary));
    VkCommandBufferInheritanceInfo inheritance = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_INHERITANCE_INFO,
        .renderPass = rp, .framebuffer = fb, .pipelineStatistics = stats};
    VkCommandBufferBeginInfo bi = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_RENDER_PASS_CONTINUE_BIT, .pInheritanceInfo = &inheritance};
    VKC(vkBeginCommandBuffer(secondary, &bi));
    vkCmdBindPipeline(secondary, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    vkCmdDraw(secondary, 8, 1, 0, 0);
    VKC(vkEndCommandBuffer(secondary));
    PFN_vkCmdExecuteCommands execute = (PFN_vkCmdExecuteCommands)vkGetDeviceProcAddr(dev, "vkCmdExecuteCommands");
    if (!execute) return 1;
    VkCommandBuffer cb = cb_begin();
    reset_queries(cb, queries, 0, 1);
    VkRenderPassBeginInfo ri = {.sType=VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
        .renderPass=rp,.framebuffer=fb,.renderArea={{0,0},{1,1}}};
    vkCmdBeginRenderPass(cb, &ri, VK_SUBPASS_CONTENTS_SECONDARY_COMMAND_BUFFERS);
    begin_query(cb, queries, 0, 0, 0);
    execute(cb, 1, &secondary);
    end_query(cb, queries, 0, 0);
    vkCmdEndRenderPass(cb);
    cb_submit(cb);
    uint64_t result = 0;
    VkResult status = get_queries(dev, queries, 0, 1, sizeof(result), &result, 8, VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT);
    unsigned wrong = status != VK_SUCCESS || result != 16;
    printf("inherited_query=%s result=%llu expected=16 status=%d\n", wrong?"FAIL":"PASS", (unsigned long long)result, status);
    return wrong ? 1 : 0;
}

static int primgen_test(void)
{
    if (!has_pgq) { printf("SKIP VK_EXT_primitives_generated_query\n"); return 3; }
    const char *vs[] = {"idx.vert.spv"};
    VkPipeline pipeline = make_pipeline(vs, 1, VK_PRIMITIVE_TOPOLOGY_POINT_LIST, false, false);
    VkQueryPool queries = make_queries(VK_QUERY_TYPE_PRIMITIVES_GENERATED_EXT, 1, 0);
    VkCommandBuffer cb = cb_begin();
    reset_queries(cb, queries, 0, 1);
    begin_pass(cb, pipeline);
    begin_query(cb, queries, 0, 0, 0);
    vkCmdDraw(cb, 8, 1, 0, 0);
    end_query(cb, queries, 0, 0);
    vkCmdEndRenderPass(cb);
    cb_submit(cb);
    uint64_t r = 0;
    VkResult qs = get_queries(dev, queries, 0, 1, sizeof(r), &r, 8, VK_QUERY_RESULT_64_BIT);
    unsigned wrong = qs != VK_SUCCESS || r != 8;
    printf("RESULT primgen wrong=%u generated=%llu status=%d expected=8\n", wrong, (unsigned long long)r, qs);
    return wrong ? 1 : 0;
}

static int compare_floats(const void *a, const void *b)
{
    const float x = *(const float *)a, y = *(const float *)b;
    return x < y ? -1 : x > y;
}

/* Two patches of three control points through a tessellation pipeline with streamout. `sorted`
 * compares the captured x values as a set: the order of point-mode corners is implementation
 * defined. */
static int tess_case(const char *tag, const char *const *names, unsigned count, uint32_t vertices, bool sorted)
{
    if (!feats.tessellationShader || (count == 4 && !feats.geometryShader)) {
        printf("SKIP geometryShader=%u tessellationShader=%u\n", feats.geometryShader, feats.tessellationShader);
        return 3;
    }
    VkPipeline pipeline = make_pipeline(names, count, VK_PRIMITIVE_TOPOLOGY_PATCH_LIST, true, false);
    Buf out = xfb_buffer(vertices), counter = buf_new(64, VK_BUFFER_USAGE_TRANSFORM_FEEDBACK_COUNTER_BUFFER_BIT_EXT);
    VkCommandBuffer cb = cb_begin();
    begin_pass(cb, pipeline);
    VkDeviceSize offset = G, size = vertices * 16, zero = 0;
    bind_xfb(cb, 0, 1, &out.buf, &offset, &size);
    begin_xfb(cb, 0, 0, NULL, NULL);
    vkCmdDraw(cb, 6, 1, 0, 0);
    end_xfb(cb, 0, 1, &counter.buf, &zero);
    vkCmdEndRenderPass(cb);
    host_barrier(cb);
    cb_submit(cb);
    uint32_t bytes;
    memcpy(&bytes, counter.map, 4);
    if (sorted) {
        float xs[64];
        for (uint32_t i = 0; i < vertices; i++)
            memcpy(&xs[i], out.map + G + 16 * i, 4);
        qsort(xs, vertices, sizeof(float), compare_floats);
        for (uint32_t i = 0; i < vertices; i++)
            memcpy(out.map + G + 16 * i, &xs[i], 4);
    }
    const float want0[4] = {0.25f, 0.5f, 0.75f, 1};
    unsigned wrong = check_vertices(tag, &out, vertices, want0, 1);
    if (bytes != vertices * 16) wrong++;
    printf("RESULT %s wrong=%u bytes=%u expected=%u\n", tag, wrong, bytes, vertices * 16);
    return wrong ? 1 : 0;
}

static int tess_gs_amp_test(void)
{
    const char *names[] = {"idx.vert.spv", "amp.tesc.spv", "amp.tese.spv", "amp.geom.spv"};
    return tess_case("tess_gs_amp", names, 4, 16, false);
}

static int tess_xfb_test(void)
{
    const char *names[] = {"idx.vert.spv", "amp.tesc.spv", "tess_xfb.tese.spv"};
    return tess_case("tess_xfb", names, 3, 6, true);
}

static int tess_gs_small_test(void)
{
    const char *names[] = {"idx.vert.spv", "amp.tesc.spv", "amp.tese.spv", "small.geom.spv"};
    return tess_case("tess_gs_small", names, 4, 2, false);
}

/* Renders `draws` vertices through the given stages (last one is the fragment shader) into a
 * 32x32 RGBA8 target cleared to zero and reads it back. */
enum { RW = 32 };
static Buf render_case(const char *const *names, unsigned count, VkPrimitiveTopology topology, uint32_t draws)
{
    Img rt = img_new(VK_FORMAT_R8G8B8A8_UNORM, RW, RW, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_RT);
    RpDesc desc = {.ncolor = 1, .color = {VK_FORMAT_R8G8B8A8_UNORM}};
    VkRenderPass color_rp = rp_new(&desc);
    VkFramebuffer color_fb = fb_new(color_rp, 1, &rt.view, RW, RW);
    VkPipelineShaderStageCreateInfo stages[5];
    for (unsigned i = 0; i < count; i++) {
        const char *n = names[i];
        VkShaderStageFlagBits stage = strstr(n, ".geom") ? VK_SHADER_STAGE_GEOMETRY_BIT
                                      : strstr(n, ".tesc") ? VK_SHADER_STAGE_TESSELLATION_CONTROL_BIT
                                      : strstr(n, ".tese") ? VK_SHADER_STAGE_TESSELLATION_EVALUATION_BIT
                                      : strstr(n, ".frag") ? VK_SHADER_STAGE_FRAGMENT_BIT
                                                           : VK_SHADER_STAGE_VERTEX_BIT;
        stages[i] = (VkPipelineShaderStageCreateInfo){.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                                                      .stage = stage, .module = probe_shader(n), .pName = "main"};
    }
    VkPipelineVertexInputStateCreateInfo vi = {.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo ia = {.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
                                                 .topology = topology};
    VkPipelineTessellationStateCreateInfo ts = {.sType = VK_STRUCTURE_TYPE_PIPELINE_TESSELLATION_STATE_CREATE_INFO,
                                                .patchControlPoints = 3};
    VkViewport viewport = {0, 0, RW, RW, 0, 1};
    VkRect2D scissor = {{0, 0}, {RW, RW}};
    VkPipelineViewportStateCreateInfo vp = {.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
                                            .viewportCount = 1, .pViewports = &viewport, .scissorCount = 1,
                                            .pScissors = &scissor};
    VkPipelineRasterizationStateCreateInfo rs = {.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
                                                 .polygonMode = VK_POLYGON_MODE_FILL, .cullMode = VK_CULL_MODE_NONE,
                                                 .lineWidth = 1};
    VkPipelineMultisampleStateCreateInfo ms = {.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
                                               .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT};
    VkPipelineColorBlendAttachmentState blend = {.colorWriteMask = 0xf};
    VkPipelineColorBlendStateCreateInfo cbs = {.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
                                               .attachmentCount = 1, .pAttachments = &blend};
    VkGraphicsPipelineCreateInfo pci = {.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, .stageCount = count,
                                        .pStages = stages, .pVertexInputState = &vi, .pInputAssemblyState = &ia,
                                        .pTessellationState = topology == VK_PRIMITIVE_TOPOLOGY_PATCH_LIST ? &ts : NULL,
                                        .pViewportState = &vp, .pRasterizationState = &rs, .pMultisampleState = &ms,
                                        .pColorBlendState = &cbs, .layout = layout, .renderPass = color_rp};
    VkPipeline pipeline;
    VKC(vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &pci, NULL, &pipeline));
    Buf readback = buf_new(RW * RW * 4, 0);
    VkClearValue clear = {.color = {{0.0f, 0.0f, 0.0f, 0.0f}}};
    VkCommandBuffer cb = cb_begin();
    rp_begin(cb, color_rp, color_fb, RW, RW, 1, &clear);
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    vkCmdDraw(cb, draws, 1, 0, 0);
    vkCmdEndRenderPass(cb);
    VkBufferImageCopy region = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {RW, RW, 1}};
    vkCmdCopyImageToBuffer(cb, rt.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback.buf, 1, &region);
    mem_barrier(cb);
    cb_submit(cb);
    return readback;
}

static uint32_t fnv1a(const uint8_t *p, size_t n)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < n; i++)
        hash = (hash ^ p[i]) * 16777619u;
    return hash;
}

/* GS rendering without streamout: 13 quads in a 4x4 grid of 8x8-pixel cells on a 32x32 target.
 * Phantom primitives from stale GS output slots would show up in the three empty cells. */
static int gs_render_test(void)
{
    if (!feats.geometryShader) { printf("SKIP geometryShader=0\n"); return 3; }
    enum { CELLS = 13 };
    const char *names[] = {"idx.vert.spv", "gs_render.geom.spv", "gs_render.frag.spv"};
    Buf readback = render_case(names, 3, VK_PRIMITIVE_TOPOLOGY_POINT_LIST, CELLS);
    unsigned wrong = 0;
    for (unsigned y = 0; y < RW; y++)
        for (unsigned x = 0; x < RW; x++) {
            const unsigned cell = (y / 8) * 4 + x / 8;
            uint8_t want[4] = {0, 0, 0, 0};
            if (cell < CELLS) {
                want[0] = (uint8_t)((float)(cell + 1) / 16.0f * 255.0f + 0.5f);
                want[1] = (uint8_t)((1.0f - (float)cell / 16.0f) * 255.0f + 0.5f);
                want[2] = 128;
                want[3] = 255;
            }
            const uint8_t *got = readback.map + 4 * (y * RW + x);
            bool bad = false;
            for (unsigned c = 0; c < 4; c++)
                if (abs((int)got[c] - (int)want[c]) > 1) bad = true;
            if (bad && wrong++ < 8)
                printf("GS_RENDER pixel=%u,%u cell=%u got=%u,%u,%u,%u expected=%u,%u,%u,%u\n", x, y, cell, got[0],
                       got[1], got[2], got[3], want[0], want[1], want[2], want[3]);
        }
    printf("RESULT gs_render wrong_pixels=%u fnv1a=%08x cells=%u\n", wrong, fnv1a(readback.map, RW * RW * 4), CELLS);
    return wrong ? 1 : 0;
}

/* Rendered tessellation, no GS: four patches, one triangle each in its own 16x16 quarter. The
 * diagonal edge depends on the rasterization rule, so the image is judged by its hash against the
 * stock driver and by a coverage range here. */
static int tess_render_test(void)
{
    if (!feats.tessellationShader) { printf("SKIP tessellationShader=0\n"); return 3; }
    const char *names[] = {"idx.vert.spv", "amp.tesc.spv", "tess_render.tese.spv", "gs_render.frag.spv"};
    Buf readback = render_case(names, 4, VK_PRIMITIVE_TOPOLOGY_PATCH_LIST, 12);
    unsigned covered[4] = {0}, stray = 0;
    for (unsigned y = 0; y < RW; y++)
        for (unsigned x = 0; x < RW; x++) {
            const uint8_t *got = readback.map + 4 * (y * RW + x);
            if (!got[3])
                continue;
            const unsigned quarter = (y / 16) * 2 + x / 16;
            const uint8_t want_r = (uint8_t)((float)(quarter + 1) / 4.0f * 255.0f + 0.5f);
            if (abs((int)got[0] - (int)want_r) <= 1 && got[2] >= 127 && got[2] <= 129)
                covered[quarter]++;
            else
                stray++;
        }
    unsigned wrong = stray;
    for (unsigned q = 0; q < 4; q++)
        if (covered[q] < 120 || covered[q] > 136) wrong++;
    printf("RESULT tess_render wrong=%u covered=%u,%u,%u,%u stray=%u fnv1a=%08x\n", wrong, covered[0], covered[1],
           covered[2], covered[3], stray, fnv1a(readback.map, RW * RW * 4));
    return wrong ? 1 : 0;
}

static int fs_scratch_test(void)
{
    if (!feats.geometryShader) return 3;
    const char *names[] = {"idx.vert.spv", "gs_render.geom.spv", "fs_scratch.frag.spv"};
    Buf readback = render_case(names, 3, VK_PRIMITIVE_TOPOLOGY_POINT_LIST, 13);
    unsigned wrong = 0;
    for (unsigned y = 0; y < RW; y++)
        for (unsigned x = 0; x < RW; x++) {
            uint8_t want[4] = {0};
            if ((y / 8) * 4 + x / 8 < 13) {
                uint32_t index = (x * 13u + y * 7u) & 511u;
                uint32_t a = index * 1664525u + 1013904223u + y;
                uint32_t b = ((index + 257u) & 511u) * 1664525u + 1013904223u + y;
                uint32_t value = a ^ (b * 2654435761u);
                want[0] = value;
                want[1] = value >> 8;
                want[2] = 128;
                want[3] = 255;
            }
            const uint8_t *got = readback.map + 4 * (y * RW + x);
            bool bad = false;
            for (unsigned c = 0; c < 4; c++)
                bad |= abs((int)got[c] - (int)want[c]) > 1;
            if (bad && wrong++ < 8)
                printf("FS_SCRATCH pixel=%u,%u got=%u,%u,%u,%u expected=%u,%u,%u,%u\n", x, y,
                       got[0], got[1], got[2], got[3], want[0], want[1], want[2], want[3]);
        }
    printf("RESULT fs_scratch wrong_pixels=%u fnv1a=%08x pixels=%u\n", wrong,
           fnv1a(readback.map, RW * RW * 4), RW * RW);
    return wrong ? 1 : 0;
}

/* Scratch under concurrency: `groups` workgroups of 64 threads, each thread keeping a 1 KiB array
 * in scratch while it re-reads it. One workgroup cannot show a wrong per-wave scratch stride
 * (SPI/COMPUTE_TMPRING_SIZE WAVESIZE units); concurrent waves then overwrite each other.
 * QUASAR_SCRATCH_GROUPS overrides the default 1024 groups. */
static int scratch_waves_test(void)
{
    const char *e = getenv("QUASAR_SCRATCH_GROUPS");
    const uint32_t groups = e && e[0] ? (uint32_t)strtoul(e, NULL, 0) : 1024;
    const uint32_t threads = groups * 64;
    PFN_vkCreateComputePipelines create_compute =
        (PFN_vkCreateComputePipelines)vkGetDeviceProcAddr(dev, "vkCreateComputePipelines");
    PFN_vkCmdDispatch dispatch = (PFN_vkCmdDispatch)vkGetDeviceProcAddr(dev, "vkCmdDispatch");
    if (!create_compute || !dispatch) return 1;
    Buf out = buf_new((VkDeviceSize)threads * 4, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    memset(out.map, 0xa5, (size_t)out.size);
    VkDescriptorSetLayoutBinding binding = {0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL};
    VkDescriptorSetLayoutCreateInfo dlci = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
                                            .bindingCount = 1, .pBindings = &binding};
    VkDescriptorSetLayout set_layout;
    VKC(vkCreateDescriptorSetLayout(dev, &dlci, NULL, &set_layout));
    VkDescriptorPoolSize size = {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1};
    VkDescriptorPoolCreateInfo dpi = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 1,
                                      .poolSizeCount = 1, .pPoolSizes = &size};
    VkDescriptorPool pool;
    VKC(vkCreateDescriptorPool(dev, &dpi, NULL, &pool));
    VkDescriptorSetAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
                                      .descriptorPool = pool, .descriptorSetCount = 1, .pSetLayouts = &set_layout};
    VkDescriptorSet set;
    VKC(vkAllocateDescriptorSets(dev, &ai, &set));
    VkDescriptorBufferInfo bi = {out.buf, 0, VK_WHOLE_SIZE};
    VkWriteDescriptorSet write = {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = set, .dstBinding = 0,
                                  .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                                  .pBufferInfo = &bi};
    vkUpdateDescriptorSets(dev, 1, &write, 0, NULL);
    VkPipelineLayoutCreateInfo plci = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
                                       .setLayoutCount = 1, .pSetLayouts = &set_layout};
    VkPipelineLayout pl;
    VKC(vkCreatePipelineLayout(dev, &plci, NULL, &pl));
    VkComputePipelineCreateInfo ci = {
        .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT,
                  .module = probe_shader("scratch_waves.comp.spv"), .pName = "main"},
        .layout = pl};
    VkPipeline pipeline;
    VKC(create_compute(dev, VK_NULL_HANDLE, 1, &ci, NULL, &pipeline));
    VkCommandBuffer cb = cb_begin();
    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
    vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pl, 0, 1, &set, 0, NULL);
    dispatch(cb, groups, 1, 1);
    VkMemoryBarrier mb = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT,
                          .dstAccessMask = VK_ACCESS_HOST_READ_BIT};
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &mb, 0, NULL, 0,
                         NULL);
    cb_submit(cb);
    unsigned wrong = 0;
    const uint32_t *got = (const uint32_t *)out.map;
    for (uint32_t index = 0; index < threads; index++) {
        uint32_t acc = 0;
        for (uint32_t r = 0; r < 64; r++)
            for (uint32_t i = 0; i < 256; i += 17)
                acc += (((i + r * 31u + index) & 255u) * 1664525u + 1013904223u + index) ^ r;
        if (got[index] != acc && wrong++ < 8)
            printf("SCRATCH_WAVES thread=%u got=%08x expected=%08x\n", index, got[index], acc);
    }
    printf("RESULT scratch_waves wrong=%u threads=%u groups=%u\n", wrong, threads, groups);
    return wrong ? 1 : 0;
}

/* 0027: the pattern of the RDR2 hang (diag3 capture, CS 12707): small vkCmdCopyBuffer (CP DMA), each
 * followed by a global MEMORY_WRITE barrier (CB/DB timestamp flush + L2 writeback/invalidate + fence
 * wait), then a color+depth draw that reads the copied vertices. Runs for QUASAR_BARRIER_SECONDS
 * (default 30). Each submit waits on a fence with a 6 s timeout, so a hang shows up as TIMEOUT or
 * DEVICE_LOST. The red channel is the depth of the last copied triangle, so stale data fails too. */
static int copy_barrier_test(void)
{
    const char *e = getenv("QUASAR_BARRIER_SECONDS");
    const double seconds = e && e[0] ? strtod(e, NULL) : 30.0;
    enum { ITER = 64, VARIANTS = 16, SMALL = 160 };
    PFN_vkResetCommandPool reset_pool = (PFN_vkResetCommandPool)vkGetDeviceProcAddr(dev, "vkResetCommandPool");
    PFN_vkCreateFence create_fence = (PFN_vkCreateFence)vkGetDeviceProcAddr(dev, "vkCreateFence");
    PFN_vkWaitForFences wait_fences = (PFN_vkWaitForFences)vkGetDeviceProcAddr(dev, "vkWaitForFences");
    PFN_vkResetFences reset_fences = (PFN_vkResetFences)vkGetDeviceProcAddr(dev, "vkResetFences");
    if (!reset_pool || !create_fence || !wait_fences || !reset_fences) return 1;

    Buf src = buf_new(VARIANTS * 48, 0), vtx = buf_new(48, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
    Buf small = buf_new(VARIANTS * SMALL, 0), sink = buf_new(ITER * SMALL, 0);
    for (unsigned v = 0; v < VARIANTS; v++) {
        const float z = (float)(v + 1) / (VARIANTS + 1);
        const float tri[3][4] = {{-1, -1, z, 1}, {3, -1, z, 1}, {-1, 3, z, 1}};
        memcpy(src.map + v * 48, tri, sizeof(tri));
    }
    for (unsigned i = 0; i < VARIANTS * SMALL; i++)
        small.map[i] = (uint8_t)(i * 7 + 3);

    Img rt = img_new(VK_FORMAT_R8G8B8A8_UNORM, RW, RW, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_RT);
    Img ds = img_new(VK_FORMAT_D32_SFLOAT, RW, RW, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_DS);
    RpDesc desc = {.ncolor = 1, .color = {VK_FORMAT_R8G8B8A8_UNORM}, .depth = VK_FORMAT_D32_SFLOAT};
    VkRenderPass pass = rp_new(&desc);
    VkImageView views[2] = {rt.view, ds.view};
    VkFramebuffer frame = fb_new(pass, 2, views, RW, RW);

    VkPipelineShaderStageCreateInfo stages[2] = {
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT,
         .module = probe_shader("barrier.vert.spv"), .pName = "main"},
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT,
         .module = probe_shader("barrier.frag.spv"), .pName = "main"}};
    VkVertexInputBindingDescription binding = {0, 16, VK_VERTEX_INPUT_RATE_VERTEX};
    VkVertexInputAttributeDescription attribute = {0, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 0};
    VkPipelineVertexInputStateCreateInfo vi = {.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
                                               .vertexBindingDescriptionCount = 1, .pVertexBindingDescriptions = &binding,
                                               .vertexAttributeDescriptionCount = 1,
                                               .pVertexAttributeDescriptions = &attribute};
    VkPipelineInputAssemblyStateCreateInfo ia = {.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
                                                 .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
    VkViewport viewport = {0, 0, RW, RW, 0, 1};
    VkRect2D scissor = {{0, 0}, {RW, RW}};
    VkPipelineViewportStateCreateInfo vp = {.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
                                            .viewportCount = 1, .pViewports = &viewport, .scissorCount = 1,
                                            .pScissors = &scissor};
    VkPipelineRasterizationStateCreateInfo rs = {.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
                                                 .polygonMode = VK_POLYGON_MODE_FILL, .cullMode = VK_CULL_MODE_NONE,
                                                 .lineWidth = 1};
    VkPipelineMultisampleStateCreateInfo ms = {.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
                                               .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT};
    VkPipelineDepthStencilStateCreateInfo dss = {.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
                                                 .depthTestEnable = VK_TRUE, .depthWriteEnable = VK_TRUE,
                                                 .depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL};
    VkPipelineColorBlendAttachmentState blend = {.colorWriteMask = 0xf};
    VkPipelineColorBlendStateCreateInfo cbs = {.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
                                               .attachmentCount = 1, .pAttachments = &blend};
    VkGraphicsPipelineCreateInfo pci = {.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, .stageCount = 2,
                                        .pStages = stages, .pVertexInputState = &vi, .pInputAssemblyState = &ia,
                                        .pViewportState = &vp, .pRasterizationState = &rs, .pMultisampleState = &ms,
                                        .pDepthStencilState = &dss, .pColorBlendState = &cbs, .layout = layout,
                                        .renderPass = pass};
    VkPipeline pipeline;
    VKC(vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &pci, NULL, &pipeline));

    Buf readback = buf_new(RW * RW * 4, 0);
    VkFenceCreateInfo fci = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VkFence fence;
    VKC(create_fence(dev, &fci, NULL, &fence));
    VkClearValue clears[2] = {{.color = {{0, 0, 0, 0}}}, {.depthStencil = {1.0f, 0}}};
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    unsigned submits = 0, wrong = 0;
    double elapsed = 0;
    do {
        VKC(reset_pool(dev, cpool, 0));
        VkCommandBuffer cb = cb_begin();
        unsigned last = 0;
        for (unsigned i = 0; i < ITER; i++) {
            last = (submits * 7 + i) % VARIANTS;
            VkBufferCopy tri = {last * 48, 0, 48}, bytes = {(i % VARIANTS) * SMALL, i * SMALL, SMALL};
            vkCmdCopyBuffer(cb, src.buf, vtx.buf, 1, &tri);
            vkCmdCopyBuffer(cb, small.buf, sink.buf, 1, &bytes);
            mem_barrier(cb);
            rp_begin(cb, pass, frame, RW, RW, 2, clears);
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
            VkDeviceSize offset = 0;
            vkCmdBindVertexBuffers(cb, 0, 1, &vtx.buf, &offset);
            vkCmdDraw(cb, 3, 1, 0, 0);
            vkCmdEndRenderPass(cb);
            mem_barrier(cb);
        }
        VkBufferImageCopy region = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                                    .imageExtent = {RW, RW, 1}};
        vkCmdCopyImageToBuffer(cb, rt.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback.buf, 1, &region);
        mem_barrier(cb);
        VKC(vkEndCommandBuffer(cb));
        VkSubmitInfo si = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cb};
        VKC(reset_fences(dev, 1, &fence));
        VkResult r = vkQueueSubmit(queue, 1, &si, fence);
        if (r == VK_SUCCESS)
            r = wait_fences(dev, 1, &fence, VK_TRUE, 6000000000ull);
        clock_gettime(CLOCK_MONOTONIC, &t1);
        elapsed = (double)(t1.tv_sec - t0.tv_sec) + (double)(t1.tv_nsec - t0.tv_nsec) / 1e9;
        if (r != VK_SUCCESS) {
            printf("COPY_BARRIER %s submit=%u at %.1f s (result %d)\n", r == VK_TIMEOUT ? "TIMEOUT" : "ERROR", submits,
                   elapsed, (int)r);
            printf("RESULT copy_barrier hang=1 submits=%u iterations=%u seconds=%.1f\n", submits, submits * ITER,
                   elapsed);
            return 1;
        }
        const uint8_t want_r = (uint8_t)((float)(last + 1) / (VARIANTS + 1) * 255.0f + 0.5f);
        unsigned bad = 0;
        for (unsigned p = 0; p < RW * RW; p++) {
            const uint8_t *px = readback.map + 4 * p;
            if (abs((int)px[0] - want_r) > 1 || abs((int)px[1] - 128) > 1 || abs((int)px[2] - 191) > 1 || px[3] != 255)
                bad++;
        }
        for (unsigned i = 0; i < ITER * SMALL; i++)
            if (sink.map[i] != (uint8_t)(((i / SMALL) % VARIANTS * SMALL + i % SMALL) * 7 + 3))
                bad++;
        if (bad && wrong++ < 8) {
            const uint8_t *px = readback.map;
            printf("COPY_BARRIER submit=%u wrong=%u pixel0=%u,%u,%u,%u expected_r=%u\n", submits, bad, px[0], px[1],
                   px[2], px[3], want_r);
        }
        submits++;
    } while (elapsed < seconds);
    printf("RESULT copy_barrier hang=0 wrong_submits=%u submits=%u iterations=%u seconds=%.1f\n", wrong, submits,
           submits * ITER, elapsed);
    return wrong ? 1 : 0;
}

/* 0029: the command-buffer shape of the RDR2 hang (rdr2-lt1, CS 13443): many small command buffers in
 * one submit, each a global barrier + compute pipeline switch + 40x23 dispatch. RADV follows each
 * such dispatch with a CP DMA prefetch of the shader into L2. Runs for QUASAR_BARRIER_SECONDS
 * (default 30), 6 s fence timeout per submit, checks every element. */
static int dispatch_chain_test(void)
{
    const char *e = getenv("QUASAR_BARRIER_SECONDS");
    const double seconds = e && e[0] ? strtod(e, NULL) : 30.0;
    enum { CBS = 128, GX = 40, GY = 23, N = GX * 64 * GY };
    PFN_vkCreateComputePipelines create_compute =
        (PFN_vkCreateComputePipelines)vkGetDeviceProcAddr(dev, "vkCreateComputePipelines");
    PFN_vkCmdDispatch dispatch = (PFN_vkCmdDispatch)vkGetDeviceProcAddr(dev, "vkCmdDispatch");
    PFN_vkResetCommandPool reset_pool = (PFN_vkResetCommandPool)vkGetDeviceProcAddr(dev, "vkResetCommandPool");
    PFN_vkCreateFence create_fence = (PFN_vkCreateFence)vkGetDeviceProcAddr(dev, "vkCreateFence");
    PFN_vkWaitForFences wait_fences = (PFN_vkWaitForFences)vkGetDeviceProcAddr(dev, "vkWaitForFences");
    PFN_vkResetFences reset_fences = (PFN_vkResetFences)vkGetDeviceProcAddr(dev, "vkResetFences");
    if (!create_compute || !dispatch || !reset_pool || !create_fence || !wait_fences || !reset_fences) return 1;

    Buf data = buf_new((VkDeviceSize)N * 4, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    VkDescriptorSetLayoutBinding binding = {0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL};
    VkDescriptorSetLayoutCreateInfo dlci = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
                                            .bindingCount = 1, .pBindings = &binding};
    VkDescriptorSetLayout set_layout;
    VKC(vkCreateDescriptorSetLayout(dev, &dlci, NULL, &set_layout));
    VkDescriptorPoolSize size = {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1};
    VkDescriptorPoolCreateInfo dpi = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 1,
                                      .poolSizeCount = 1, .pPoolSizes = &size};
    VkDescriptorPool pool;
    VKC(vkCreateDescriptorPool(dev, &dpi, NULL, &pool));
    VkDescriptorSetAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
                                      .descriptorPool = pool, .descriptorSetCount = 1, .pSetLayouts = &set_layout};
    VkDescriptorSet set;
    VKC(vkAllocateDescriptorSets(dev, &ai, &set));
    VkDescriptorBufferInfo bi = {data.buf, 0, VK_WHOLE_SIZE};
    VkWriteDescriptorSet write = {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = set, .dstBinding = 0,
                                  .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                                  .pBufferInfo = &bi};
    vkUpdateDescriptorSets(dev, 1, &write, 0, NULL);
    VkPipelineLayoutCreateInfo plci = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
                                       .setLayoutCount = 1, .pSetLayouts = &set_layout};
    VkPipelineLayout pl;
    VKC(vkCreatePipelineLayout(dev, &plci, NULL, &pl));
    VkPipeline pipelines[2];
    const char *names[2] = {"chain_a.comp.spv", "chain_b.comp.spv"};
    for (unsigned i = 0; i < 2; i++) {
        VkComputePipelineCreateInfo ci = {
            .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
            .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                      .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = probe_shader(names[i]), .pName = "main"},
            .layout = pl};
        VKC(create_compute(dev, VK_NULL_HANDLE, 1, &ci, NULL, &pipelines[i]));
    }

    VkCommandBuffer cbs[CBS];
    VkCommandBufferAllocateInfo cai = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = cpool,
                                       .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = CBS};
    VKC(vkAllocateCommandBuffers(dev, &cai, cbs));
    VkFenceCreateInfo fci = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VkFence fence;
    VKC(create_fence(dev, &fci, NULL, &fence));
    VkCommandBufferBeginInfo begin = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
                                      .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    unsigned submits = 0, wrong = 0;
    double elapsed = 0;
    do {
        VKC(reset_pool(dev, cpool, 0));
        for (unsigned c = 0; c < CBS; c++) {
            VkCommandBuffer cb = cbs[c];
            VKC(vkBeginCommandBuffer(cb, &begin));
            if (c == 0) {
                vkCmdFillBuffer(cb, data.buf, 0, VK_WHOLE_SIZE, 0);
            }
            mem_barrier(cb);
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pipelines[c & 1]);
            vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pl, 0, 1, &set, 0, NULL);
            dispatch(cb, GX, GY, 1);
            if (c == CBS - 1) {
                VkMemoryBarrier mb = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
                                      .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT,
                                      .dstAccessMask = VK_ACCESS_HOST_READ_BIT};
                vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &mb,
                                     0, NULL, 0, NULL);
            }
            VKC(vkEndCommandBuffer(cb));
        }
        VkSubmitInfo si = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = CBS, .pCommandBuffers = cbs};
        VKC(reset_fences(dev, 1, &fence));
        VkResult r = vkQueueSubmit(queue, 1, &si, fence);
        if (r == VK_SUCCESS)
            r = wait_fences(dev, 1, &fence, VK_TRUE, 6000000000ull);
        clock_gettime(CLOCK_MONOTONIC, &t1);
        elapsed = (double)(t1.tv_sec - t0.tv_sec) + (double)(t1.tv_nsec - t0.tv_nsec) / 1e9;
        if (r != VK_SUCCESS) {
            printf("DISPATCH_CHAIN %s submit=%u at %.1f s (result %d)\n", r == VK_TIMEOUT ? "TIMEOUT" : "ERROR",
                   submits, elapsed, (int)r);
            printf("RESULT dispatch_chain hang=1 submits=%u dispatches=%u seconds=%.1f\n", submits, submits * CBS,
                   elapsed);
            return 1;
        }
        const uint32_t *got = (const uint32_t *)data.map;
        unsigned bad = 0;
        for (unsigned i = 0; i < N; i++)
            if (got[i] != CBS / 2 * 3u)
                bad++;
        if (bad && wrong++ < 8)
            printf("DISPATCH_CHAIN submit=%u wrong=%u first=%u expected=%u\n", submits, bad, got[0], CBS / 2 * 3u);
        submits++;
    } while (elapsed < seconds);
    printf("RESULT dispatch_chain hang=0 wrong_submits=%u submits=%u dispatches=%u seconds=%.1f\n", wrong, submits,
           submits * CBS, elapsed);
    return wrong ? 1 : 0;
}

/* RDR2 visual corruption (rdr2-lt2: pause menu items, foliage and shadows change between frames):
 * per-frame data streamed by the CPU into persistently mapped HOST_COHERENT memory, three frames in
 * flight. Each frame the CPU rewrites the slot of the frame that just finished: 256 small quads (vertex
 * buffer, z = frame value) and a uniform (green = frame value), then draws them and copies the image
 * to a per-slot readback. When a frame's fence signals, every pixel must show that frame's values;
 * stale GPU reads of CPU writes show up as wrong pixels. QUASAR_BARRIER_SECONDS (default 30). */
static int host_stream_test(void)
{
    const char *e = getenv("QUASAR_BARRIER_SECONDS");
    const double seconds = e && e[0] ? strtod(e, NULL) : 30.0;
    enum { FRAMES = 3, QUADS = 256, GRID = 16, SLOT_VB = QUADS * 6 * 16, UBO_STRIDE = 256 };
    PFN_vkCreateFence create_fence = (PFN_vkCreateFence)vkGetDeviceProcAddr(dev, "vkCreateFence");
    PFN_vkWaitForFences wait_fences = (PFN_vkWaitForFences)vkGetDeviceProcAddr(dev, "vkWaitForFences");
    PFN_vkResetFences reset_fences = (PFN_vkResetFences)vkGetDeviceProcAddr(dev, "vkResetFences");
    if (!create_fence || !wait_fences || !reset_fences) return 1;

    Buf vb = buf_new(FRAMES * SLOT_VB, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
    Buf ubo = buf_new(FRAMES * UBO_STRIDE, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
    /* QUASAR_STREAM_TYPE=<index>: put the streamed vertex/uniform data in that memory type instead
     * (non-coherent types get vkFlushMappedMemoryRanges after each write, like a game would). */
    for (uint32_t i = 0; i < memprops.memoryTypeCount; i++)
        printf("MEMTYPE %u heap=%u flags=0x%x\n", i, memprops.memoryTypes[i].heapIndex,
               memprops.memoryTypes[i].propertyFlags);
    const char *te = getenv("QUASAR_STREAM_TYPE");
    bool flush = false;
    if (te && te[0]) {
        const uint32_t type = (uint32_t)strtoul(te, NULL, 0);
        if (type >= memprops.memoryTypeCount ||
            !(memprops.memoryTypes[type].propertyFlags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT)) {
            printf("SKIP memory type %u not host visible\n", type);
            return 3;
        }
        flush = !(memprops.memoryTypes[type].propertyFlags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        Buf *targets[2] = {&vb, &ubo};
        for (unsigned t = 0; t < 2; t++) {
            Buf *b = targets[t];
            VkMemoryRequirements req;
            vkGetBufferMemoryRequirements(dev, b->buf, &req);
            if (!(req.memoryTypeBits & (1u << type))) { printf("SKIP type %u not allowed\n", type); return 3; }
            VkBufferCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = b->size,
                                     .usage = (t ? VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT : VK_BUFFER_USAGE_VERTEX_BUFFER_BIT) |
                                              VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT};
            VKC(vkCreateBuffer(dev, &ci, NULL, &b->buf));
            vkGetBufferMemoryRequirements(dev, b->buf, &req);
            VkMemoryAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = req.size,
                                       .memoryTypeIndex = type};
            VKC(vkAllocateMemory(dev, &ai, NULL, &b->mem));
            VKC(vkBindBufferMemory(dev, b->buf, b->mem, 0));
            VKC(vkMapMemory(dev, b->mem, 0, VK_WHOLE_SIZE, 0, (void **)&b->map));
        }
        printf("STREAM memory type %u flags=0x%x flush=%d\n", type, memprops.memoryTypes[type].propertyFlags, flush);
    }
    PFN_vkFlushMappedMemoryRanges flush_ranges =
        (PFN_vkFlushMappedMemoryRanges)vkGetDeviceProcAddr(dev, "vkFlushMappedMemoryRanges");
    Buf readback = buf_new(FRAMES * RW * RW * 4, 0);

    VkDescriptorSetLayoutBinding binding = {0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL};
    VkDescriptorSetLayoutCreateInfo dlci = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
                                            .bindingCount = 1, .pBindings = &binding};
    VkDescriptorSetLayout set_layout;
    VKC(vkCreateDescriptorSetLayout(dev, &dlci, NULL, &set_layout));
    VkDescriptorPoolSize psize = {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, FRAMES};
    VkDescriptorPoolCreateInfo dpi = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = FRAMES,
                                      .poolSizeCount = 1, .pPoolSizes = &psize};
    VkDescriptorPool dpool;
    VKC(vkCreateDescriptorPool(dev, &dpi, NULL, &dpool));
    VkDescriptorSet sets[FRAMES];
    for (unsigned f = 0; f < FRAMES; f++) {
        VkDescriptorSetAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
                                          .descriptorPool = dpool, .descriptorSetCount = 1, .pSetLayouts = &set_layout};
        VKC(vkAllocateDescriptorSets(dev, &ai, &sets[f]));
        VkDescriptorBufferInfo bi = {ubo.buf, f * UBO_STRIDE, 16};
        VkWriteDescriptorSet write = {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = sets[f],
                                      .dstBinding = 0, .descriptorCount = 1,
                                      .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .pBufferInfo = &bi};
        vkUpdateDescriptorSets(dev, 1, &write, 0, NULL);
    }
    VkPipelineLayoutCreateInfo plci = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
                                       .setLayoutCount = 1, .pSetLayouts = &set_layout};
    VkPipelineLayout pl;
    VKC(vkCreatePipelineLayout(dev, &plci, NULL, &pl));

    Img rt = img_new(VK_FORMAT_R8G8B8A8_UNORM, RW, RW, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_RT);
    RpDesc desc = {.ncolor = 1, .color = {VK_FORMAT_R8G8B8A8_UNORM}};
    VkRenderPass pass = rp_new(&desc);
    VkFramebuffer frame = fb_new(pass, 1, &rt.view, RW, RW);
    VkPipelineShaderStageCreateInfo stages[2] = {
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT,
         .module = probe_shader("stream.vert.spv"), .pName = "main"},
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT,
         .module = probe_shader("stream.frag.spv"), .pName = "main"}};
    VkVertexInputBindingDescription vbind = {0, 16, VK_VERTEX_INPUT_RATE_VERTEX};
    VkVertexInputAttributeDescription vattr = {0, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 0};
    VkPipelineVertexInputStateCreateInfo vi = {.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
                                               .vertexBindingDescriptionCount = 1, .pVertexBindingDescriptions = &vbind,
                                               .vertexAttributeDescriptionCount = 1,
                                               .pVertexAttributeDescriptions = &vattr};
    VkPipelineInputAssemblyStateCreateInfo ia = {.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
                                                 .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
    VkViewport viewport = {0, 0, RW, RW, 0, 1};
    VkRect2D scissor = {{0, 0}, {RW, RW}};
    VkPipelineViewportStateCreateInfo vp = {.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
                                            .viewportCount = 1, .pViewports = &viewport, .scissorCount = 1,
                                            .pScissors = &scissor};
    VkPipelineRasterizationStateCreateInfo rs = {.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
                                                 .polygonMode = VK_POLYGON_MODE_FILL, .cullMode = VK_CULL_MODE_NONE,
                                                 .lineWidth = 1};
    VkPipelineMultisampleStateCreateInfo ms = {.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
                                               .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT};
    VkPipelineColorBlendAttachmentState blend = {.colorWriteMask = 0xf};
    VkPipelineColorBlendStateCreateInfo cbs = {.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
                                               .attachmentCount = 1, .pAttachments = &blend};
    VkGraphicsPipelineCreateInfo pci = {.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, .stageCount = 2,
                                        .pStages = stages, .pVertexInputState = &vi, .pInputAssemblyState = &ia,
                                        .pViewportState = &vp, .pRasterizationState = &rs, .pMultisampleState = &ms,
                                        .pColorBlendState = &cbs, .layout = pl, .renderPass = pass};
    VkPipeline pipeline;
    VKC(vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &pci, NULL, &pipeline));

    VkCommandBuffer cbs_[FRAMES];
    VkCommandBufferAllocateInfo cai = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = cpool,
                                       .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = FRAMES};
    VKC(vkAllocateCommandBuffers(dev, &cai, cbs_));
    VkFence fences[FRAMES];
    VkFenceCreateInfo fci = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, .flags = VK_FENCE_CREATE_SIGNALED_BIT};
    for (unsigned f = 0; f < FRAMES; f++)
        VKC(create_fence(dev, &fci, NULL, &fences[f]));
    /* The command buffers never change: slot f always draws slot f's vertices and copies to slot f. */
    VkClearValue clear = {.color = {{0, 0, 0, 0}}};
    for (unsigned f = 0; f < FRAMES; f++) {
        VkCommandBufferBeginInfo begin = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        VKC(vkBeginCommandBuffer(cbs_[f], &begin));
        rp_begin(cbs_[f], pass, frame, RW, RW, 1, &clear);
        vkCmdBindPipeline(cbs_[f], VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
        vkCmdBindDescriptorSets(cbs_[f], VK_PIPELINE_BIND_POINT_GRAPHICS, pl, 0, 1, &sets[f], 0, NULL);
        VkDeviceSize off = (VkDeviceSize)f * SLOT_VB;
        vkCmdBindVertexBuffers(cbs_[f], 0, 1, &vb.buf, &off);
        vkCmdDraw(cbs_[f], QUADS * 6, 1, 0, 0);
        vkCmdEndRenderPass(cbs_[f]);
        VkBufferImageCopy region = {.bufferOffset = (VkDeviceSize)f * RW * RW * 4,
                                    .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                                    .imageExtent = {RW, RW, 1}};
        vkCmdCopyImageToBuffer(cbs_[f], rt.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback.buf, 1, &region);
        VkMemoryBarrier mb = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
                              .dstAccessMask = VK_ACCESS_HOST_READ_BIT};
        vkCmdPipelineBarrier(cbs_[f], VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &mb, 0, NULL,
                             0, NULL);
        VKC(vkEndCommandBuffer(cbs_[f]));
    }

    unsigned pending_value[FRAMES] = {0};
    bool pending[FRAMES] = {false};
    unsigned frames = 0, wrong_frames = 0, wrong_pixels = 0;
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    double elapsed = 0;
    for (;;) {
        const unsigned f = frames % FRAMES;
        VkResult r = wait_fences(dev, 1, &fences[f], VK_TRUE, 6000000000ull);
        clock_gettime(CLOCK_MONOTONIC, &t1);
        elapsed = (double)(t1.tv_sec - t0.tv_sec) + (double)(t1.tv_nsec - t0.tv_nsec) / 1e9;
        if (r != VK_SUCCESS) {
            printf("HOST_STREAM %s frame=%u (result %d)\n", r == VK_TIMEOUT ? "TIMEOUT" : "ERROR", frames, (int)r);
            printf("RESULT host_stream hang=1 frames=%u seconds=%.1f\n", frames, elapsed);
            return 1;
        }
        if (pending[f]) {
            /* Values 1..250 so they survive UNORM rounding: red from z, green from the uniform. */
            const unsigned v = pending_value[f];
            const uint8_t *px = readback.map + (size_t)f * RW * RW * 4;
            unsigned bad = 0;
            for (unsigned p = 0; p < RW * RW; p++)
                if (abs((int)px[4 * p] - (int)v) > 1 || abs((int)px[4 * p + 1] - (int)v) > 1 || px[4 * p + 3] != 255)
                    bad++;
            if (bad) {
                wrong_pixels += bad;
                if (wrong_frames++ < 8)
                    printf("HOST_STREAM frame=%u slot=%u wrong=%u expected=%u got=%u,%u,%u,%u\n", frames - FRAMES, f, bad,
                           v, px[0], px[1], px[2], px[3]);
            }
            pending[f] = false;
        }
        if (elapsed >= seconds)
            break;
        /* CPU writes this frame's data into slot f while the other two frames may still run. */
        const unsigned v = 1 + frames % 250;
        const float z = (float)v / 255.0f;
        float *q = (float *)(vb.map + (size_t)f * SLOT_VB);
        for (unsigned i = 0; i < QUADS; i++) {
            const float x0 = -1 + 2.0f * (float)(i % GRID) / GRID, y0 = -1 + 2.0f * (float)(i / GRID) / GRID;
            const float x1 = x0 + 2.0f / GRID, y1 = y0 + 2.0f / GRID;
            const float verts[6][4] = {{x0, y0, z, 1}, {x1, y0, z, 1}, {x0, y1, z, 1},
                                       {x1, y0, z, 1}, {x1, y1, z, 1}, {x0, y1, z, 1}};
            memcpy(q + i * 24, verts, sizeof(verts));
        }
        float *u = (float *)(ubo.map + (size_t)f * UBO_STRIDE);
        u[0] = (float)v / 255.0f;
        if (flush) {
            VkMappedMemoryRange ranges[2] = {
                {.sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE, .memory = vb.mem, .size = VK_WHOLE_SIZE},
                {.sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE, .memory = ubo.mem, .size = VK_WHOLE_SIZE}};
            VKC(flush_ranges(dev, 2, ranges));
        }
        pending_value[f] = v;
        pending[f] = true;
        VKC(reset_fences(dev, 1, &fences[f]));
        VkSubmitInfo si = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cbs_[f]};
        VKC(vkQueueSubmit(queue, 1, &si, fences[f]));
        frames++;
    }
    printf("RESULT host_stream hang=0 wrong_frames=%u wrong_pixels=%u frames=%u seconds=%.1f\n", wrong_frames,
           wrong_pixels, frames, elapsed);
    return wrong_frames ? 1 : 0;
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc != 4) {
        printf("usage: vk-geom-probe <icd.so|system> <spv_dir> <gs_xfb|gs_streams|draw_auto|pipestats|primgen|tess_gs_amp|gs_render|tess_xfb|tess_gs_small|tess_render|fs_scratch|scratch_waves>\n");
        return 2;
    }
    spv_dir = argv[2];
    int init = init_probe(argv[1]);
    if (init) return init;
    const char *c = argv[3];
    int result = !strcmp(c, "gs_xfb")        ? gs_xfb_test()
                 : !strcmp(c, "gs_streams")  ? gs_streams_test()
                 : !strcmp(c, "draw_auto")   ? draw_auto_test()
                 : !strcmp(c, "inherited_query") ? inherited_query_test()
                 : !strcmp(c, "pipestats")   ? pipestats_test()
                 : !strcmp(c, "primgen")     ? primgen_test()
                 : !strcmp(c, "tess_gs_amp") ? tess_gs_amp_test()
                 : !strcmp(c, "gs_render")   ? gs_render_test()
                 : !strcmp(c, "tess_xfb")    ? tess_xfb_test()
                 : !strcmp(c, "tess_gs_small") ? tess_gs_small_test()
                 : !strcmp(c, "tess_render") ? tess_render_test()
                 : !strcmp(c, "fs_scratch")  ? fs_scratch_test()
                 : !strcmp(c, "scratch_waves") ? scratch_waves_test()
                 : !strcmp(c, "copy_barrier") ? copy_barrier_test()
                 : !strcmp(c, "dispatch_chain") ? dispatch_chain_test()
                 : !strcmp(c, "host_stream") ? host_stream_test()
                                             : 2;
    printf("geom_probe case=%s status=%s\n", c, result == 0 ? "PASS" : result == 3 ? "SKIP" : "FAIL");
    return result;
}
