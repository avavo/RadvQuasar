/* SPDX-License-Identifier: MIT */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#define QUASAR_IMAGE_MEMORY_NO_MAIN
#include "vk-image-memory-probe.c"
#pragma clang diagnostic pop

static PFN_vkCreateComputePipelines create_compute;
static PFN_vkCmdDispatch dispatch;

static void expected(uint32_t result[4], unsigned lane, unsigned group, unsigned size,
                     unsigned mode, unsigned salt)
{
    uint32_t self = (lane * 17 + group * 131) ^ salt;
    for (unsigned c = 0; c < 4; ++c) result[c] = self;
    int active = mode == 0 || (mode == 1 ? (lane & 1) == 0 : (lane & 3) != 1);
    if (active) {
        unsigned index = mode == 0 ? (lane + salt) % size : lane ^ (size / 2);
        result[0] = (index * 17 + group * 131) ^ salt;
        result[1] = ((lane ^ (size / 2)) * 17 + group * 131) ^ salt;
        result[3] = (((lane + size / 2) % size) * 17 + group * 131) ^ salt;
    }
}

static int run_case(unsigned size, unsigned mode)
{
    unsigned count = size * 8;
    size_t bytes = count * 16;
    Buf output = buf_new(bytes + 512, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    Buf params = buf_new(16, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
    VkDescriptorSet set;
    VkDescriptorSetAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = dpool, .descriptorSetCount = 1, .pSetLayouts = &dsl};
    VKC(vkAllocateDescriptorSets(dev, &ai, &set));
    VkDescriptorBufferInfo bi[2] = {{output.buf, 256, bytes}, {params.buf, 0, 16}};
    VkWriteDescriptorSet writes[2];
    for (unsigned i = 0; i < 2; ++i)
        writes[i] = (VkWriteDescriptorSet){.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstSet = set, .dstBinding = i, .descriptorCount = 1,
            .descriptorType = i ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER : VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
            .pBufferInfo = &bi[i]};
    vkUpdateDescriptorSets(dev, 2, writes, 0, NULL);
    uint32_t values[2] = {size, mode};
    VkSpecializationMapEntry entries[2] = {{0, 0, 4}, {1, 4, 4}};
    VkSpecializationInfo spec = {2, entries, sizeof(values), values};
    VkComputePipelineCreateInfo pi = {.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = shader("perf-wave-permute.comp"),
            .pName = "main", .pSpecializationInfo = &spec}, .layout = playout};
    VkPipelineShaderStageRequiredSubgroupSizeCreateInfo required = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_REQUIRED_SUBGROUP_SIZE_CREATE_INFO,
        .requiredSubgroupSize = size};
    pi.stage.pNext = &required;
    VkPipeline pipeline;
    VKC(create_compute(dev, VK_NULL_HANDLE, 1, &pi, NULL, &pipeline));
    unsigned wrong = 0, guards = 0;
    for (unsigned rep = 0; rep < 3; ++rep) {
        unsigned salt = 777 + rep * 37;
        memcpy(params.map, &salt, 4);
        memset(output.map, 0xa5, output.size);
        VkCommandBuffer cb = cb_begin();
        VkMemoryBarrier host = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
            .srcAccessMask = VK_ACCESS_HOST_WRITE_BIT,
            .dstAccessMask = VK_ACCESS_UNIFORM_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT};
        vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_HOST_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
            0, 1, &host, 0, NULL, 0, NULL);
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
        vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, playout, 0, 1, &set, 0, NULL);
        dispatch(cb, 8, 1, 1);
        host.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
        host.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
        vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_HOST_BIT,
            0, 1, &host, 0, NULL, 0, NULL);
        finish(cb);
        for (unsigned i = 0; i < count; ++i) {
            uint32_t reference[4], actual[4];
            expected(reference, i % size, i / size, size, mode, salt);
            memcpy(actual, output.map + 256 + i * 16, sizeof(actual));
            for (unsigned c = 0; c < 4; ++c) {
                if (actual[c] != reference[c] && !wrong)
                    printf("wave_permute_mismatch mode=%u size=%u rep=%u index=%u channel=%u actual=%08x expected=%08x\n",
                        mode, size, rep, i, c, actual[c], reference[c]);
                wrong += actual[c] != reference[c];
            }
        }
        for (unsigned i = 0; i < 256; ++i)
            guards += output.map[i] != 0xa5 || output.map[256 + bytes + i] != 0xa5;
        if (wrong || guards) break;
    }
    printf("wave_permute_case=%s mode=%u group=%u groups=8 repetitions=3 values_checked=%u wrong=%u guards=%u\n",
        wrong || guards ? "FAIL" : "PASS", mode, size, count * 3 * 4, wrong, guards);
    vkDestroyPipeline(dev, pipeline, NULL);
    drop_buffer(&output); drop_buffer(&params);
    VKC(vkResetDescriptorPool(dev, dpool, 0));
    return wrong || guards;
}

int main(int argc, char **argv)
{
    if (argc != 3) return 2;
    setvbuf(stdout, NULL, _IONBF, 0);
    VkPhysicalDeviceVulkan13Features control = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
        .subgroupSizeControl = VK_TRUE, .computeFullSubgroups = VK_TRUE};
    probe_device_features = &control;
    probe_api_version = VK_API_VERSION_1_3;
    spv_dir = argv[2]; init_vulkan(argv[1]);
#define LOAD(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n); if (!n) return 1;
    EXTRA_FUNCS(LOAD)
    create_compute = (PFN_vkCreateComputePipelines)vkGetDeviceProcAddr(dev, "vkCreateComputePipelines");
    dispatch = (PFN_vkCmdDispatch)vkGetDeviceProcAddr(dev, "vkCmdDispatch");
    if (!create_compute || !dispatch) return 1;
    VkDescriptorSetLayoutBinding bindings[2] = {
        {0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL}};
    VkDescriptorSetLayoutCreateInfo di = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 2, .pBindings = bindings};
    VKC(vkCreateDescriptorSetLayout(dev, &di, NULL, &dsl));
    VkPipelineLayoutCreateInfo li = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1, .pSetLayouts = &dsl};
    VKC(vkCreatePipelineLayout(dev, &li, NULL, &playout));
    VkDescriptorPoolSize sizes[2] = {{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1}, {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1}};
    VkDescriptorPoolCreateInfo dp = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets = 1, .poolSizeCount = 2, .pPoolSizes = sizes};
    VKC(vkCreateDescriptorPool(dev, &dp, NULL, &dpool));
    int failed = 0;
    for (unsigned mode = 0; mode < 3 && !failed; ++mode)
        for (unsigned size = 32; size <= 64 && !failed; size *= 2)
            failed = run_case(size, mode);
    vkDestroyDevice(dev, NULL);
    printf("wave_permute_probe=%s cases=6 game_tested=0\n", failed ? "FAIL" : "PASS");
    return failed;
}
