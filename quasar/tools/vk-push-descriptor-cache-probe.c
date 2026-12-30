/* SPDX-License-Identifier: MIT */
/* Check that repeated and partial push descriptors preserve earlier dispatches. */
#define main quasar_scenes_main
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#include "vk-scenes.c"
#pragma clang diagnostic pop
#undef main
#include <time.h>

int main(int argc, char **argv)
{
    if (argc != 3) return 2;
    setvbuf(stdout, NULL, _IONBF, 0);
    spv_dir = argv[2];
    static const char *extensions[] = {VK_KHR_PUSH_DESCRIPTOR_EXTENSION_NAME};
    probe_device_extensions = extensions;
    probe_device_extension_count = ARRAY_LEN(extensions);
    init_vulkan(argv[1]);

#define LOAD(n) PFN_##n n = (PFN_##n)vkGetDeviceProcAddr(dev, #n); if (!n) return 1
    LOAD(vkCmdPushDescriptorSetKHR);
    LOAD(vkCmdPushDescriptorSetWithTemplateKHR);
    LOAD(vkCreateDescriptorUpdateTemplate);
    LOAD(vkCreateComputePipelines);
    LOAD(vkCmdDispatch);
    LOAD(vkResetCommandPool);
#undef LOAD
    VkDescriptorSetLayoutBinding bindings[3] = {
        {0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
        {2, VK_DESCRIPTOR_TYPE_SAMPLER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
    };
    VkDescriptorSetLayoutCreateInfo dli = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT_KHR,
        .bindingCount = 3, .pBindings = bindings};
    VkDescriptorSetLayout layout;
    VKC(vkCreateDescriptorSetLayout(dev, &dli, NULL, &layout));
    VkPushConstantRange range = {VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(uint32_t)};
    VkPipelineLayoutCreateInfo pli = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1, .pSetLayouts = &layout, .pushConstantRangeCount = 1, .pPushConstantRanges = &range};
    VkPipelineLayout pipeline_layout;
    VKC(vkCreatePipelineLayout(dev, &pli, NULL, &pipeline_layout));
    VkComputePipelineCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                  .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = shader("push-descriptor-cache.comp"), .pName = "main"},
        .layout = pipeline_layout};
    VkPipeline pipeline;
    VKC(vkCreateComputePipelines(dev, VK_NULL_HANDLE, 1, &ci, NULL, &pipeline));

    VkDescriptorUpdateTemplateEntry entries[2] = {
        {.dstBinding = 0, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
         .offset = 0, .stride = sizeof(VkDescriptorBufferInfo)},
        {.dstBinding = 1, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
         .offset = sizeof(VkDescriptorBufferInfo), .stride = sizeof(VkDescriptorBufferInfo)},
    };
    VkDescriptorUpdateTemplateCreateInfo ti = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_UPDATE_TEMPLATE_CREATE_INFO,
        .descriptorUpdateEntryCount = 2, .pDescriptorUpdateEntries = entries,
        .templateType = VK_DESCRIPTOR_UPDATE_TEMPLATE_TYPE_PUSH_DESCRIPTORS_KHR,
        .pipelineBindPoint = VK_PIPELINE_BIND_POINT_COMPUTE, .pipelineLayout = pipeline_layout, .set = 0};
    VkDescriptorUpdateTemplate templ;
    VKC(vkCreateDescriptorUpdateTemplate(dev, &ti, NULL, &templ));

    uint32_t values[2] = {0x12345678u, 0x76543210u};
    Buf src[2] = {buf_data(VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, &values[0], 4),
                  buf_data(VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, &values[1], 4)};
    Buf dst[2] = {buf_new(8 * 4, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT),
                  buf_new(8 * 4, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)};
    VkDescriptorBufferInfo info[2] = {{src[0].buf, 0, 4}, {dst[0].buf, 0, 8 * 4}};
    VkWriteDescriptorSet writes[2] = {
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstBinding = 0, .descriptorCount = 1,
         .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &info[0]},
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstBinding = 1, .descriptorCount = 1,
         .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &info[1]},
    };
    VkSamplerCreateInfo sci = {.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .magFilter = VK_FILTER_NEAREST, .minFilter = VK_FILTER_NEAREST,
        .mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST,
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE};
    VkSampler sampler;
    VKC(vkCreateSampler(dev, &sci, NULL, &sampler));
    VkDescriptorImageInfo sampler_info = {.sampler = sampler};
    VkWriteDescriptorSet sampler_write = {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .dstBinding = 2, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER,
        .pImageInfo = &sampler_info};
    unsigned errors = 0;
    VkCommandBuffer cb = cb_begin();
    for (unsigned round = 0; round < 2; ++round) {
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
        info[0].buffer = src[0].buf; info[1].buffer = dst[0].buf;
        for (uint32_t i = 0; i < 8; ++i) {
            if (i == 2 || i == 6) info[0].buffer = src[1].buf;
            if (i == 4) info[0].buffer = src[0].buf;
            if (i == 3 || i == 7) info[1].buffer = dst[1].buf;
            if (i == 5) info[1].buffer = dst[0].buf;
            if (i == 3)
                vkCmdPushDescriptorSetKHR(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline_layout, 0, 1, &sampler_write);
            if (i == 1)
                vkCmdPushDescriptorSetKHR(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline_layout, 0, 2, writes);
            else if (i == 0 || i == 4 || i == 7)
                vkCmdPushDescriptorSetWithTemplateKHR(cb, templ, pipeline_layout, 0, info);
            else if (i == 2 || i == 6)
                vkCmdPushDescriptorSetKHR(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline_layout, 0, 1, &writes[0]);
            else
                vkCmdPushDescriptorSetKHR(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline_layout, 0, 1, &writes[1]);
            if (i == 1)
                vkCmdPushDescriptorSetKHR(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline_layout, 0, 2, writes);
            vkCmdPushConstants(cb, pipeline_layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, 4, &i);
            vkCmdDispatch(cb, 1, 1, 1);
        }
        VkMemoryBarrier host = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
            .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT, .dstAccessMask = VK_ACCESS_HOST_READ_BIT};
        vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_HOST_BIT,
                             0, 1, &host, 0, NULL, 0, NULL);
        cb_submit(cb);
        for (unsigned i = 0; i < 8; ++i) {
            const unsigned target = i == 3 || i == 4 || i == 7;
            const unsigned source = i == 2 || i == 3 || i == 6 || i == 7;
            for (unsigned d = 0; d < 2; ++d) {
                uint32_t actual;
                memcpy(&actual, dst[d].map + i * 4, 4);
                errors += actual != (d == target ? values[source] : 0);
            }
        }
        if (!round) {
            memset(dst[0].map, 0, 32); memset(dst[1].map, 0, 32);
            VKC(vkResetCommandPool(dev, cpool, 0));
            VkCommandBufferBeginInfo bi = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
            VKC(vkBeginCommandBuffer(cb, &bi));
        }
    }
    for (unsigned rep = 0; rep < 5; ++rep) for (unsigned mode = 0; mode < 2; ++mode) {
        VKC(vkResetCommandPool(dev, cpool, 0));
        VkCommandBufferBeginInfo bi = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        VKC(vkBeginCommandBuffer(cb, &bi));
        struct timespec begin, end;
        clock_gettime(CLOCK_MONOTONIC, &begin);
        for (unsigned i = 0; i < 20000; ++i) {
            info[0].buffer = src[mode ? (i & 1) : 0].buf;
            vkCmdPushDescriptorSetWithTemplateKHR(cb, templ, pipeline_layout, 0, info);
        }
        clock_gettime(CLOCK_MONOTONIC, &end);
        VKC(vkEndCommandBuffer(cb));
        double ms = (end.tv_sec - begin.tv_sec) * 1000.0 + (end.tv_nsec - begin.tv_nsec) / 1e6;
        printf("push_recording rep=%u mode=%s count=20000 ms=%.3f\n", rep, mode ? "alternating" : "identical", ms);
    }
    for (unsigned rep = 0; rep < 5; ++rep) for (unsigned mode = 0; mode < 4; ++mode) {
        VKC(vkResetCommandPool(dev, cpool, 0));
        VkCommandBufferBeginInfo bi = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        VKC(vkBeginCommandBuffer(cb, &bi));
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
        uint32_t index = 0;
        vkCmdPushConstants(cb, pipeline_layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, 4, &index);
        struct timespec begin, end;
        clock_gettime(CLOCK_MONOTONIC, &begin);
        for (unsigned i = 0; i < 5000; ++i) {
            info[0].buffer = src[mode & 1 ? (i & 1) : 0].buf;
            if (mode & 2)
                vkCmdPushDescriptorSetKHR(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline_layout, 0, 2, writes);
            else
                vkCmdPushDescriptorSetWithTemplateKHR(cb, templ, pipeline_layout, 0, info);
            vkCmdDispatch(cb, 1, 1, 1);
        }
        clock_gettime(CLOCK_MONOTONIC, &end);
        VKC(vkEndCommandBuffer(cb));
        double ms = (end.tv_sec - begin.tv_sec) * 1000.0 + (end.tv_nsec - begin.tv_nsec) / 1e6;
        printf("push_dispatch_recording rep=%u api=%s mode=%s count=5000 ms=%.3f\n",
               rep, mode & 2 ? "direct" : "template", mode & 1 ? "alternating" : "identical", ms);
    }
    printf("push_descriptor_cache=%s errors=%u rounds=2 dispatches=16\n", errors ? "FAIL" : "PASS", errors);
    return errors ? 1 : 0;
}
