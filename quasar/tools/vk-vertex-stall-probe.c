#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#define QUASAR_IMAGE_MEMORY_NO_MAIN
#include "vk-image-memory-probe.c"
#pragma clang diagnostic pop

static void vertex_case(bool dynamic, bool library, bool unaligned, unsigned draws)
{
    unsigned stride = unaligned ? 36 : 32, offset = unaligned ? 4 : 0;
    const float positions[3][4] = {{-1, -1, 0, 1}, {3, -1, 0, 1}, {-1, 3, 0, 1}};
    const float color[4] = {0.25, 0.5, 0.75, 1};
    Buf vertices = buf_new(256 + stride * 3, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
    memset(vertices.map, 0x5a, (size_t)vertices.size);
    for (unsigned i = 0; i < 3; i++) {
        memcpy(vertices.map + 256 + i * stride + offset, positions[i], sizeof(positions[i]));
        memcpy(vertices.map + 256 + i * stride + offset + 16, color, sizeof(color));
    }
    const unsigned w = 128, h = 128;
    Target target = target_begin(VK_FORMAT_R8G8B8A8_UNORM, w, h);
    PipeDesc pd = pipe_defaults(target.rp, "vcol.vert", "vf.frag", 1);
    pd.vertex_dynamic = dynamic;
    pd.vertex_library = library;
    if (!dynamic) {
        pd.nbind = 1;
        pd.bind[0] = (VkVertexInputBindingDescription){0, stride, VK_VERTEX_INPUT_RATE_VERTEX};
        pd.nattr = 2;
        pd.attr[0] = (VkVertexInputAttributeDescription){0, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offset};
        pd.attr[1] = (VkVertexInputAttributeDescription){1, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offset + 16};
    }
    VkPipeline pipeline = pipe_new(&pd);
    vkCmdBindPipeline(target.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    if (dynamic) {
        PFN_vkCmdSetVertexInputEXT set_input = (PFN_vkCmdSetVertexInputEXT)vkGetDeviceProcAddr(dev, "vkCmdSetVertexInputEXT");
        if (!set_input) exit(1);
        VkVertexInputBindingDescription2EXT binding = {.sType = VK_STRUCTURE_TYPE_VERTEX_INPUT_BINDING_DESCRIPTION_2_EXT,
            .binding = 0, .stride = stride, .inputRate = VK_VERTEX_INPUT_RATE_VERTEX, .divisor = 1};
        VkVertexInputAttributeDescription2EXT attributes[2] = {
            {.sType = VK_STRUCTURE_TYPE_VERTEX_INPUT_ATTRIBUTE_DESCRIPTION_2_EXT,
             .location = 0, .binding = 0, .format = VK_FORMAT_R32G32B32A32_SFLOAT, .offset = offset},
            {.sType = VK_STRUCTURE_TYPE_VERTEX_INPUT_ATTRIBUTE_DESCRIPTION_2_EXT,
             .location = 1, .binding = 0, .format = VK_FORMAT_R32G32B32A32_SFLOAT, .offset = offset + 16}};
        set_input(target.cb, 1, &binding, 2, attributes);
    }
    bind_vb(target.cb, 0, &vertices, 256);
    for (unsigned draw = 0; draw < draws; draw++) vkCmdDraw(target.cb, 3, 1, 0, 0);
    vkCmdEndRenderPass(target.cb);
    finish(target.cb);
    Buf readback = buf_new(w * h * 4 + 512, 0);
    read_image(&target.rt, &readback, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    unsigned wrong = 0, guards = 0;
    uint32_t first = 0;
    for (unsigned p = 0; p < w * h; p++) {
        uint32_t actual;
        memcpy(&actual, readback.map + 256 + p * 4, 4);
        if (actual != 0xffbf8040u) { if (!wrong) first = actual; wrong++; }
    }
    for (unsigned i = 0; i < 256; i++) guards += readback.map[i] != 0xa5 || readback.map[256 + w * h * 4 + i] != 0xa5;
    printf("vertex_stall=%s dynamic=%u library=%u unaligned=%u draws=%u wrong=%u guard_violations=%u first=0x%08x gpu_tested=1 game_tested=0\n",
           wrong || guards ? "FAIL" : "PASS", dynamic, library, unaligned, draws, wrong, guards, first);
    total_wrong += wrong;
    total_guards += guards;
    vkDestroyPipeline(dev, pipeline, NULL);
    vkDestroyFramebuffer(dev, target.fb, NULL);
    vkDestroyRenderPass(dev, target.rp, NULL);
    drop_image(&target.rt);
    drop_buffer(&readback);
    drop_buffer(&vertices);
}

int main(int argc, char **argv)
{
    if (argc != 5 || (strcmp(argv[3], "static") && strcmp(argv[3], "dynamic") && strcmp(argv[3], "library")) ||
        (strcmp(argv[4], "aligned") && strcmp(argv[4], "unaligned"))) return 2;
    bool dynamic = !strcmp(argv[3], "dynamic"), library = !strcmp(argv[3], "library");
    bool unaligned = !strcmp(argv[4], "unaligned");
    VkPhysicalDeviceVertexInputDynamicStateFeaturesEXT feature = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VERTEX_INPUT_DYNAMIC_STATE_FEATURES_EXT, .vertexInputDynamicState = VK_TRUE};
    const char *extension = VK_EXT_VERTEX_INPUT_DYNAMIC_STATE_EXTENSION_NAME;
    if (dynamic) {
        probe_device_extensions = &extension;
        probe_device_extension_count = 1;
        probe_device_features = &feature;
    }
    VkPhysicalDeviceGraphicsPipelineLibraryFeaturesEXT library_feature = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_GRAPHICS_PIPELINE_LIBRARY_FEATURES_EXT,
        .graphicsPipelineLibrary = VK_TRUE};
    const char *library_extensions[] = {VK_KHR_PIPELINE_LIBRARY_EXTENSION_NAME,
        VK_EXT_GRAPHICS_PIPELINE_LIBRARY_EXTENSION_NAME};
    if (library) {
        probe_device_extensions = library_extensions;
        probe_device_extension_count = ARRAY_LEN(library_extensions);
        probe_device_features = &library_feature;
    }
    setvbuf(stdout, NULL, _IONBF, 0);
    spv_dir = argv[2];
    init_vulkan(argv[1]);
#define VTX_LOAD(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n); if (!n) return 1;
    EXTRA_FUNCS(VTX_LOAD)
    vertex_case(dynamic, library, unaligned, 1);
    if (!total_wrong && !total_guards) vertex_case(dynamic, library, unaligned, 512);
    vkDestroyDevice(dev, NULL);
    return total_wrong || total_guards ? 1 : 0;
}
