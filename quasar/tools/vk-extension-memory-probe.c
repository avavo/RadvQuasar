#define main quasar_scenes_main
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#pragma clang diagnostic ignored "-Wunused-but-set-variable"
#pragma clang diagnostic ignored "-Wunused-function"
#include "vk-scenes.c"
#pragma clang diagnostic pop
#undef main

#define EXTRA_FUNCS(X) X(vkGetBufferDeviceAddress) X(vkGetMemoryFdKHR) X(vkQueueBindSparse) \
    X(vkCreateComputePipelines) X(vkCmdDispatch) X(vkCreateFence) X(vkWaitForFences) X(vkDestroyFence) \
    X(vkGetDescriptorSetLayoutHostMappingInfoVALVE) X(vkGetDescriptorSetHostMappingVALVE) \
    X(vkFreeDescriptorSets) X(vkResetDescriptorPool) X(vkDestroyDescriptorPool) \
    X(vkDestroyDescriptorSetLayout) X(vkDestroyPipelineLayout) X(vkDestroyPipeline) \
    X(vkDestroyBuffer) X(vkUnmapMemory) X(vkFreeMemory) X(vkDestroyDevice)
#define EXTRA_DECL(n) static PFN_##n n;
EXTRA_FUNCS(EXTRA_DECL)
#define CHECK(c) do { if (!(c)) { printf("FAIL line=%d check=%s\n", __LINE__, #c); exit(1); } } while (0)

static unsigned submissions, checks, allocations, pool_sets;
static PFN_vkCmdCopyMemoryIndirectNV copy_memory_nv;
static PFN_vkCmdCopyMemoryToImageIndirectNV copy_image_nv;

static void finish_submit(VkCommandBuffer command)
{
    VKC(vkEndCommandBuffer(command));
    VkFenceCreateInfo info = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VkFence fence;
    VKC(vkCreateFence(dev, &info, NULL, &fence));
    VkSubmitInfo submit = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &command};
    VKC(vkQueueSubmit(queue, 1, &submit, fence));
    VKC(vkWaitForFences(dev, 1, &fence, VK_TRUE, UINT64_C(5000000000)));
    vkDestroyFence(dev, fence, NULL);
    submissions++;
}

static void release_buffer(Buf buffer)
{
    if (buffer.map) vkUnmapMemory(dev, buffer.mem);
    vkDestroyBuffer(dev, buffer.buf, NULL);
    vkFreeMemory(dev, buffer.mem, NULL);
}

static uint32_t memory_type(uint32_t bits)
{
    for (uint32_t i = 0; i < memprops.memoryTypeCount; i++)
        if ((bits & (1u << i)) && (memprops.memoryTypes[i].propertyFlags &
            (VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)) ==
            (VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)) return i;
    CHECK(false);
    return 0;
}

static VkDeviceAddress address(VkBuffer buffer)
{
    VkBufferDeviceAddressInfo info = {.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO, .buffer = buffer};
    VkDeviceAddress result = vkGetBufferDeviceAddress(dev, &info);
    CHECK(result);
    return result;
}

static VkPipeline compute(const char *name, VkPipelineLayout layout)
{
    VkComputePipelineCreateInfo info = {.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT,
            .module = shader(name), .pName = "main"}, .layout = layout};
    VkPipeline pipeline;
    VKC(vkCreateComputePipelines(dev, VK_NULL_HANDLE, 1, &info, NULL, &pipeline));
    return pipeline;
}

static void test_alignment(void)
{
    CHECK(vkGetMemoryFdKHR && vkQueueBindSparse);
    PFN_vkGetPhysicalDeviceProperties2 query = (PFN_vkGetPhysicalDeviceProperties2)gipa(inst, "vkGetPhysicalDeviceProperties2");
    CHECK(query);
    VkPhysicalDeviceBufferDeviceAddressAllocationAlignmentPropertiesVALVE alignment_property = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BUFFER_DEVICE_ADDRESS_ALLOCATION_ALIGNMENT_PROPERTIES_VALVE};
    VkPhysicalDeviceProperties2 properties = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &alignment_property};
    query(phys, &properties);
    CHECK(alignment_property.maxBufferDeviceAddressAllocationAlignment == 65536);
    VkPushConstantRange range = {.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT, .size = 16};
    VkPipelineLayoutCreateInfo lci = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .pushConstantRangeCount = 1, .pPushConstantRanges = &range};
    VkPipelineLayout layout;
    VKC(vkCreatePipelineLayout(dev, &lci, NULL, &layout));
    VkPipeline pipeline = compute("extension-bda.comp", layout);
    const unsigned alignments[] = {0, 1, 2, 16, 4096, 32768, 65536};
    for (unsigned test = 0; test < ARRAY_LEN(alignments); test++) {
        Buf input = {.size = 512}, output = {.size = 512};
        VkExternalMemoryBufferCreateInfo external = {.sType = VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_BUFFER_CREATE_INFO,
            .handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT};
        VkBufferCreateInfo bci = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .pNext = &external, .size = 512,
            .usage = VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT};
        VkBufferDeviceAddressAlignmentAllocateInfoVALVE align_info = {
            .sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_ALIGNMENT_ALLOCATE_INFO_VALVE, .alignment = alignments[test]};
        VkExportMemoryAllocateInfo export_info = {.sType = VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO,
            .pNext = &align_info, .handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT};
        VkMemoryAllocateFlagsInfo flags = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO,
            .pNext = &export_info, .flags = VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT};
        Buf *buffers[] = {&input, &output};
        for (unsigned j = 0; j < 2; j++) {
            VKC(vkCreateBuffer(dev, &bci, NULL, &buffers[j]->buf));
            VkMemoryRequirements req;
            vkGetBufferMemoryRequirements(dev, buffers[j]->buf, &req);
            VkMemoryAllocateInfo alloc = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .pNext = &flags,
                .allocationSize = req.size, .memoryTypeIndex = memory_type(req.memoryTypeBits)};
            VKC(vkAllocateMemory(dev, &alloc, NULL, &buffers[j]->mem));
            VKC(vkBindBufferMemory(dev, buffers[j]->buf, buffers[j]->mem, 0));
            VKC(vkMapMemory(dev, buffers[j]->mem, 0, VK_WHOLE_SIZE, 0, (void **)&buffers[j]->map));
            memset(buffers[j]->map, 0xa5, 512);
            CHECK(!alignments[test] || !(address(buffers[j]->buf) & (alignments[test] - 1)));
            allocations++;
        }
        for (unsigned i = 0; i < 64; i++) ((uint32_t *)input.map)[i] = i * 19 + test;
        VkDeviceAddress addresses[] = {address(input.buf), address(output.buf) + 128};
        VkCommandBuffer cb = cb_begin();
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
        vkCmdPushConstants(cb, layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(addresses), addresses);
        vkCmdDispatch(cb, 1, 1, 1);
        mem_barrier(cb);
        finish_submit(cb);
        for (unsigned i = 0; i < 64; i++) { CHECK(((uint32_t *)(output.map + 128))[i] == (i * 19 + test) * 3 + 7); checks++; }
        for (unsigned i = 0; i < 128; i++) { CHECK(output.map[i] == 0xa5 && output.map[384 + i] == 0xa5); checks++; }
        if (test == ARRAY_LEN(alignments) - 1) {
            VkMemoryGetFdInfoKHR fd_info = {.sType = VK_STRUCTURE_TYPE_MEMORY_GET_FD_INFO_KHR,
                .memory = input.mem, .handleType = VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT};
            int fd;
            VKC(vkGetMemoryFdKHR(dev, &fd_info, &fd));
            Buf imported = {.size = 512};
            VKC(vkCreateBuffer(dev, &bci, NULL, &imported.buf));
            VkMemoryRequirements req;
            vkGetBufferMemoryRequirements(dev, imported.buf, &req);
            VkImportMemoryFdInfoKHR import_info = {.sType = VK_STRUCTURE_TYPE_IMPORT_MEMORY_FD_INFO_KHR,
                .pNext = &align_info, .handleType = VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT, .fd = fd};
            flags.pNext = &import_info;
            VkMemoryAllocateInfo alloc = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .pNext = &flags,
                .allocationSize = req.size, .memoryTypeIndex = memory_type(req.memoryTypeBits)};
            VKC(vkAllocateMemory(dev, &alloc, NULL, &imported.mem));
            VKC(vkBindBufferMemory(dev, imported.buf, imported.mem, 0));
            CHECK(!(address(imported.buf) & 65535));
            addresses[0] = address(imported.buf);
            memset(output.map, 0xa5, 512);
            cb = cb_begin();
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
            vkCmdPushConstants(cb, layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(addresses), addresses);
            vkCmdDispatch(cb, 1, 1, 1);
            mem_barrier(cb);
            finish_submit(cb);
            for (unsigned i = 0; i < 64; i++) { CHECK(((uint32_t *)(output.map + 128))[i] == (i * 19 + test) * 3 + 7); checks++; }
            for (unsigned i = 0; i < 128; i++) CHECK(output.map[i] == 0xa5 && output.map[384 + i] == 0xa5);
            release_buffer(imported);
            allocations++;
        }
        release_buffer(input); release_buffer(output);
    }
    VkBufferDeviceAddressAlignmentAllocateInfoVALVE sparse_alignment = {
        .sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_ALIGNMENT_ALLOCATE_INFO_VALVE, .alignment = 65536};
    VkBufferCreateInfo sparse = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .pNext = &sparse_alignment,
        .flags = VK_BUFFER_CREATE_SPARSE_BINDING_BIT, .size = 65536, .usage = VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT};
    VkBuffer sparse_buffer;
    VKC(vkCreateBuffer(dev, &sparse, NULL, &sparse_buffer));
    CHECK(!(address(sparse_buffer) & 65535));
    VkMemoryRequirements sparse_req;
    vkGetBufferMemoryRequirements(dev, sparse_buffer, &sparse_req);
    VkMemoryAllocateFlagsInfo sparse_flags = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO,
        .flags = VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT};
    VkMemoryAllocateInfo sparse_alloc = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .pNext = &sparse_flags,
        .allocationSize = sparse_req.size, .memoryTypeIndex = memory_type(sparse_req.memoryTypeBits)};
    VkDeviceMemory sparse_memory;
    VKC(vkAllocateMemory(dev, &sparse_alloc, NULL, &sparse_memory));
    uint8_t *sparse_map;
    VKC(vkMapMemory(dev, sparse_memory, 0, VK_WHOLE_SIZE, 0, (void **)&sparse_map));
    memset(sparse_map, 0xa5, sparse_req.size);
    for (unsigned i = 0; i < 64; i++) ((uint32_t *)sparse_map)[i] = i + 13;
    VkSparseMemoryBind bind = {.size = sparse_req.size, .memory = sparse_memory};
    VkSparseBufferMemoryBindInfo buffer_bind = {.buffer = sparse_buffer, .bindCount = 1, .pBinds = &bind};
    VkBindSparseInfo bind_info = {.sType = VK_STRUCTURE_TYPE_BIND_SPARSE_INFO,
        .bufferBindCount = 1, .pBufferBinds = &buffer_bind};
    VkFenceCreateInfo fence_info = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VkFence fence;
    VKC(vkCreateFence(dev, &fence_info, NULL, &fence));
    VKC(vkQueueBindSparse(queue, 1, &bind_info, fence));
    VKC(vkWaitForFences(dev, 1, &fence, VK_TRUE, UINT64_C(5000000000)));
    vkDestroyFence(dev, fence, NULL);
    VkDeviceAddress sparse_addresses[] = {address(sparse_buffer), address(sparse_buffer) + 512};
    VkCommandBuffer sparse_cb = cb_begin();
    vkCmdBindPipeline(sparse_cb, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
    vkCmdPushConstants(sparse_cb, layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(sparse_addresses), sparse_addresses);
    vkCmdDispatch(sparse_cb, 1, 1, 1);
    mem_barrier(sparse_cb);
    finish_submit(sparse_cb);
    for (unsigned i = 0; i < 64; i++) { CHECK(((uint32_t *)(sparse_map + 512))[i] == (i + 13) * 3 + 7); checks++; }
    for (unsigned i = 256; i < 512; i++) CHECK(sparse_map[i] == 0xa5);
    for (unsigned i = 768; i < sparse_req.size; i++) CHECK(sparse_map[i] == 0xa5);
    vkUnmapMemory(dev, sparse_memory);
    vkDestroyBuffer(dev, sparse_buffer, NULL);
    vkFreeMemory(dev, sparse_memory, NULL);
    vkDestroyPipeline(dev, pipeline, NULL);
    vkDestroyPipelineLayout(dev, layout, NULL);
    printf("alignment_contract=PASS alignments=7 native_allocations=14 fd_import_gpu=1 sparse_va_gpu=1 max_alignment=65536 wrong=0 guard_violations=0\n");
}

static VkDescriptorPool new_pool(VkDescriptorPoolCreateFlags flags, unsigned max_sets, unsigned count)
{
    VkDescriptorPoolSize sizes[] = {{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, count}, {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, count * 3}};
    VkDescriptorPoolCreateInfo info = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .flags = flags, .maxSets = max_sets, .poolSizeCount = count ? 2 : 0, .pPoolSizes = count ? sizes : NULL};
    VkDescriptorPool pool;
    VKC(vkCreateDescriptorPool(dev, &info, NULL, &pool));
    return pool;
}

static VkDescriptorSet new_set(VkDescriptorPool pool, VkDescriptorSetLayout layout)
{
    VkDescriptorSetAllocateInfo info = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = pool, .descriptorSetCount = 1, .pSetLayouts = &layout};
    VkDescriptorSet set;
    VKC(vkAllocateDescriptorSets(dev, &info, &set));
    pool_sets++;
    return set;
}

static void test_descriptors(void)
{
    CHECK(vkGetDescriptorSetHostMappingVALVE && vkGetDescriptorSetLayoutHostMappingInfoVALVE);
    VkDescriptorSetLayoutBinding bindings[] = {
        {.binding = 0, .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT},
        {.binding = 3, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .descriptorCount = 2, .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT},
        {.binding = 7, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT}};
    VkDescriptorSetLayoutCreateInfo lci = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 3, .pBindings = bindings};
    VkDescriptorSetLayout layout;
    VKC(vkCreateDescriptorSetLayout(dev, &lci, NULL, &layout));
    VkDescriptorSetLayoutHostMappingInfoVALVE mapping[3];
    for (unsigned j = 0; j < 3; j++) {
        mapping[j] = (VkDescriptorSetLayoutHostMappingInfoVALVE){.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_HOST_MAPPING_INFO_VALVE};
        VkDescriptorSetBindingReferenceVALVE binding = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_BINDING_REFERENCE_VALVE,
            .descriptorSetLayout = layout, .binding = bindings[j].binding};
        vkGetDescriptorSetLayoutHostMappingInfoVALVE(dev, &binding, &mapping[j]);
        CHECK(mapping[j].descriptorSize == 16);
    }
    CHECK(mapping[0].descriptorOffset + 16 <= mapping[1].descriptorOffset);
    VkDescriptorSetBindingReferenceVALVE hole = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_BINDING_REFERENCE_VALVE,
        .descriptorSetLayout = layout, .binding = 2};
    VkDescriptorSetLayoutHostMappingInfoVALVE hole_result = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_HOST_MAPPING_INFO_VALVE};
    vkGetDescriptorSetLayoutHostMappingInfoVALVE(dev, &hole, &hole_result);
    CHECK(hole_result.descriptorSize == 0);
    Buf data = buf_new(2048, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
    Buf output = buf_new(512, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    for (unsigned i = 0; i < 64; i++) {
        ((uint32_t *)(data.map + 256))[i] = i * 11;
        ((uint32_t *)(data.map + 512))[i] = 1000 - i * 3;
    }
    *(uint32_t *)(data.map + 1280) = 37;
    CHECK(props.limits.minUniformBufferOffsetAlignment <= 256);
    VkDescriptorPool source_pool = new_pool(VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT, 2, 2);
    VkDescriptorSet source = new_set(source_pool, layout);
    VkDescriptorBufferInfo uniform = {.buffer = data.buf, .offset = 1024, .range = 16};
    VkDescriptorBufferInfo inputs[] = {{data.buf, 256, 256}, {data.buf, 512, 256}};
    VkDescriptorBufferInfo target = {.buffer = output.buf, .offset = 128, .range = 256};
    VkWriteDescriptorSet writes[] = {
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = source, .dstBinding = 0, .descriptorCount = 1,
            .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, .pBufferInfo = &uniform},
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = source, .dstBinding = 3, .descriptorCount = 2,
            .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = inputs},
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = source, .dstBinding = 7, .descriptorCount = 1,
            .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &target}};
    vkUpdateDescriptorSets(dev, 3, writes, 0, NULL);
    void *source_map;
    vkGetDescriptorSetHostMappingVALVE(dev, source, &source_map);
    CHECK(source_map);
    VkDescriptorPool host_pool = new_pool(VK_DESCRIPTOR_POOL_CREATE_HOST_ONLY_BIT_EXT |
        VK_DESCRIPTOR_POOL_CREATE_ALLOW_OVERALLOCATION_SETS_BIT_NV | VK_DESCRIPTOR_POOL_CREATE_ALLOW_OVERALLOCATION_POOLS_BIT_NV, 0, 0);
    lci.flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_HOST_ONLY_POOL_BIT_EXT;
    VkDescriptorSetLayout host_layout;
    VKC(vkCreateDescriptorSetLayout(dev, &lci, NULL, &host_layout));
    VkDescriptorSet host = new_set(host_pool, host_layout);
    void *host_map;
    vkGetDescriptorSetHostMappingVALVE(dev, host, &host_map);
    CHECK(host_map);
    for (unsigned j = 0; j < 3; j++) {
        size_t bytes = mapping[j].descriptorSize * bindings[j].descriptorCount;
        memcpy((uint8_t *)host_map + mapping[j].descriptorOffset, (uint8_t *)source_map + mapping[j].descriptorOffset, bytes);
    }
    VkPipelineLayoutCreateInfo pci = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1, .pSetLayouts = &layout};
    VkPipelineLayout pipeline_layout;
    VKC(vkCreatePipelineLayout(dev, &pci, NULL, &pipeline_layout));
    VkPipeline pipeline = compute("extension-descriptors.comp", pipeline_layout);
    const VkDescriptorPoolCreateFlags flags[] = {
        VK_DESCRIPTOR_POOL_CREATE_ALLOW_OVERALLOCATION_SETS_BIT_NV,
        VK_DESCRIPTOR_POOL_CREATE_ALLOW_OVERALLOCATION_POOLS_BIT_NV,
        VK_DESCRIPTOR_POOL_CREATE_ALLOW_OVERALLOCATION_SETS_BIT_NV | VK_DESCRIPTOR_POOL_CREATE_ALLOW_OVERALLOCATION_POOLS_BIT_NV};
    for (unsigned mode = 0; mode < 3; mode++) {
        for (unsigned free_sets = 0; free_sets < 2; free_sets++) {
            printf("POOL mode=%u free=%u\n", mode, free_sets);
            VkDescriptorPool pool = new_pool(flags[mode] | (free_sets ? VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT : 0),
                mode == 0 ? 1 : mode == 1 ? 12 : 0, mode == 0 ? 12 : mode == 1 ? 1 : 0);
            for (unsigned cycle = 0; cycle < 2; cycle++) {
                VkDescriptorSet sets[12];
                for (unsigned i = 0; i < 12; i++) {
                    sets[i] = new_set(pool, layout);
                    void *destination;
                    vkGetDescriptorSetHostMappingVALVE(dev, sets[i], &destination);
                    CHECK(destination);
                    if (i % 2) {
                        VkCopyDescriptorSet copies[3];
                        for (unsigned j = 0; j < 3; j++) copies[j] = (VkCopyDescriptorSet){.sType = VK_STRUCTURE_TYPE_COPY_DESCRIPTOR_SET,
                            .srcSet = host, .srcBinding = bindings[j].binding, .dstSet = sets[i], .dstBinding = bindings[j].binding,
                            .descriptorCount = bindings[j].descriptorCount};
                        vkUpdateDescriptorSets(dev, 0, NULL, 3, copies);
                    } else for (unsigned j = 0; j < 3; j++) {
                        size_t bytes = mapping[j].descriptorSize * bindings[j].descriptorCount;
                        memcpy((uint8_t *)destination + mapping[j].descriptorOffset, (uint8_t *)host_map + mapping[j].descriptorOffset, bytes);
                    }
                    for (unsigned j = 0; j < 3; j++) CHECK(!memcmp((uint8_t *)destination + mapping[j].descriptorOffset,
                        (uint8_t *)source_map + mapping[j].descriptorOffset, mapping[j].descriptorSize * bindings[j].descriptorCount));
                    memset(output.map, 0xa5, 512);
                    VkCommandBuffer cb = cb_begin();
                    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
                    uint32_t dynamic_offset = 256;
                    vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline_layout, 0, 1, &sets[i], 1, &dynamic_offset);
                    vkCmdDispatch(cb, 1, 1, 1);
                    mem_barrier(cb);
                    finish_submit(cb);
                    for (unsigned k = 0; k < 64; k++) { CHECK(((uint32_t *)(output.map + 128))[k] == k * 8 + 1037); checks++; }
                    for (unsigned k = 0; k < 128; k++) { CHECK(output.map[k] == 0xa5 && output.map[384 + k] == 0xa5); checks++; }
                }
                if (free_sets) {
                    VKC(vkFreeDescriptorSets(dev, pool, 12, sets));
                    VkDescriptorSet again = new_set(pool, layout);
                    VKC(vkFreeDescriptorSets(dev, pool, 1, &again));
                }
                VKC(vkResetDescriptorPool(dev, pool, 0));
            }
            vkDestroyDescriptorPool(dev, pool, NULL);
        }
    }
    VkDescriptorPool limited = new_pool(VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT, 1, 1);
    VkDescriptorSet initial = new_set(limited, layout);
    VkDescriptorSetAllocateInfo allocate = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = limited, .descriptorSetCount = 1, .pSetLayouts = &layout};
    VkDescriptorSet excess;
    CHECK(vkAllocateDescriptorSets(dev, &allocate, &excess) == VK_ERROR_OUT_OF_POOL_MEMORY);
    VKC(vkFreeDescriptorSets(dev, limited, 1, &initial));
    vkDestroyDescriptorPool(dev, limited, NULL);
    vkDestroyPipeline(dev, pipeline, NULL); vkDestroyPipelineLayout(dev, pipeline_layout, NULL);
    vkDestroyDescriptorPool(dev, host_pool, NULL); vkDestroyDescriptorPool(dev, source_pool, NULL);
    vkDestroyDescriptorSetLayout(dev, host_layout, NULL);
    vkDestroyDescriptorSetLayout(dev, layout, NULL);
    release_buffer(data); release_buffer(output);
    puts("descriptor_contract=PASS gpu_dispatches=144 dynamic_uniform=1 storage_array=2 binding_holes=1 host_only=1 direct_copy=1 api_copy=1 free_reset=1 separate_flags=1 ordinary_limit=1 wrong=0 guard_violations=0");
}

static Buf address_buffer(unsigned size)
{
    Buf buffer = {.size = size};
    VkBufferCreateInfo info = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = size,
        .usage = VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT |
            VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT};
    VKC(vkCreateBuffer(dev, &info, NULL, &buffer.buf));
    VkMemoryRequirements req;
    vkGetBufferMemoryRequirements(dev, buffer.buf, &req);
    VkMemoryAllocateFlagsInfo flags = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO,
        .flags = VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT};
    VkMemoryAllocateInfo allocate = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .pNext = &flags,
        .allocationSize = req.size, .memoryTypeIndex = memory_type(req.memoryTypeBits)};
    VKC(vkAllocateMemory(dev, &allocate, NULL, &buffer.mem));
    VKC(vkBindBufferMemory(dev, buffer.buf, buffer.mem, 0));
    VKC(vkMapMemory(dev, buffer.mem, 0, VK_WHOLE_SIZE, 0, (void **)&buffer.map));
    return buffer;
}

static void test_copy(void)
{
    copy_memory_nv = (PFN_vkCmdCopyMemoryIndirectNV)vkGetDeviceProcAddr(dev, "vkCmdCopyMemoryIndirectNV");
    copy_image_nv = (PFN_vkCmdCopyMemoryToImageIndirectNV)vkGetDeviceProcAddr(dev, "vkCmdCopyMemoryToImageIndirectNV");
    CHECK(copy_memory_nv && copy_image_nv);
    Buf source = address_buffer(4096), destination = address_buffer(4096), parameters = address_buffer(512);
    for (unsigned i = 0; i < 4096; i++) source.map[i] = (uint8_t)(i * 73 + 11);
    const unsigned strides[] = {24, 32, 40, 64};
    const unsigned sizes[] = {4, 12, 64, 260};
    for (unsigned s = 0; s < ARRAY_LEN(strides); s++) for (unsigned n = 0; n < ARRAY_LEN(sizes); n++) {
        uint8_t commands[128] = {0};
        uint8_t expected[4096];
        memset(destination.map, 0xa5, 4096); memset(expected, 0xa5, 4096);
        for (unsigned i = 0; i < 2; i++) {
            VkCopyMemoryIndirectCommandNV command = {.srcAddress = address(source.buf) + 128 + i * 512,
                .dstAddress = address(destination.buf) + 256 + i * 768, .size = sizes[n]};
            memcpy(commands + i * strides[s], &command, sizeof(command));
            memcpy(expected + 256 + i * 768, source.map + 128 + i * 512, sizes[n]);
        }
        VkCommandBuffer cb = cb_begin();
        vkCmdUpdateBuffer(cb, parameters.buf, 0, strides[s] * 2, commands);
        mem_barrier(cb);
        copy_memory_nv(cb, address(parameters.buf), 0, strides[s]);
        copy_memory_nv(cb, address(parameters.buf), 2, strides[s]);
        mem_barrier(cb);
        finish_submit(cb);
        if (memcmp(destination.map, expected, 4096)) {
            for (unsigned i = 0; i < 4096; i++) if (destination.map[i] != expected[i]) {
                printf("COPY_MISMATCH stride=%u bytes=%u offset=%u actual=%u expected=%u\n",
                    strides[s], sizes[n], i, destination.map[i], expected[i]); break;
            }
            CHECK(false);
        }
        checks += 4096;
    }
    const VkFormat formats[] = {VK_FORMAT_R8_UNORM, VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R32_UINT};
    for (unsigned f = 0; f < ARRAY_LEN(formats); f++) {
        Img image = img_new(formats[f], 8, 8, 2, 2, VK_SAMPLE_COUNT_1_BIT,
            VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT);
        unsigned bpp = f ? 4 : 1;
        VkCopyMemoryToImageIndirectCommandNV commands[2] = {0};
        VkImageSubresourceLayers layers[2];
        for (unsigned i = 0; i < 2; i++) {
            layers[i] = (VkImageSubresourceLayers){VK_IMAGE_ASPECT_COLOR_BIT, i, i, 1};
            commands[i] = (VkCopyMemoryToImageIndirectCommandNV){.srcAddress = address(source.buf) + i * 512,
                .bufferRowLength = 8, .bufferImageHeight = 8, .imageSubresource = layers[i],
                .imageOffset = {1, 1, 0}, .imageExtent = {3, 2, 1}};
        }
        VkCommandBuffer cb = cb_begin();
        barrier_sub(cb, &image, VK_IMAGE_ASPECT_COLOR_BIT, 0, 2, 0, 2,
            VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        vkCmdUpdateBuffer(cb, parameters.buf, 0, sizeof(commands), commands);
        mem_barrier(cb);
        copy_image_nv(cb, address(parameters.buf), 2, sizeof(commands[0]), image.img,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, layers);
        barrier_sub(cb, &image, VK_IMAGE_ASPECT_COLOR_BIT, 0, 2, 0, 2,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        Buf readback = buf_new(512, 0);
        memset(readback.map, 0xa5, 512);
        VkBufferImageCopy regions[2] = {0};
        for (unsigned i = 0; i < 2; i++) regions[i] = (VkBufferImageCopy){.bufferOffset = 128 + i * 128,
            .imageSubresource = layers[i], .imageOffset = {1, 1, 0}, .imageExtent = {3, 2, 1}};
        vkCmdCopyImageToBuffer(cb, image.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback.buf, 2, regions);
        mem_barrier(cb);
        finish_submit(cb);
        uint8_t expected[512]; memset(expected, 0xa5, 512);
        for (unsigned i = 0; i < 2; i++) for (unsigned y = 0; y < 2; y++)
            memcpy(expected + 128 + i * 128 + y * 3 * bpp, source.map + i * 512 + y * 8 * bpp, 3 * bpp);
        CHECK(!memcmp(readback.map, expected, 512)); checks += 512;
        PFN_vkDestroyImageView destroy_view = (PFN_vkDestroyImageView)vkGetDeviceProcAddr(dev, "vkDestroyImageView");
        PFN_vkDestroyImage destroy_image = (PFN_vkDestroyImage)vkGetDeviceProcAddr(dev, "vkDestroyImage");
        CHECK(destroy_view && destroy_image);
        if (image.view) destroy_view(dev, image.view, NULL);
        if (image.sview && image.sview != image.view) destroy_view(dev, image.sview, NULL);
        destroy_image(dev, image.img, NULL); vkFreeMemory(dev, image.mem, NULL);
        release_buffer(readback);
    }
    release_buffer(source); release_buffer(destination); release_buffer(parameters);
    puts("indirect_copy_contract=PASS buffer_cases=16 image_formats=3 mip_array_regions=6 gpu_written_parameters=1 zero_count=1 wrong=0 guard_violations=0");
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc != 4 || (strcmp(argv[3], "alignment") && strcmp(argv[3], "descriptors") && strcmp(argv[3], "copy"))) return 2;
    spv_dir = argv[2];
    probe_api_version = VK_API_VERSION_1_2;
    feats.sparseBinding = VK_TRUE;
    const char *extensions[] = {VK_VALVE_BUFFER_DEVICE_ADDRESS_ALLOCATION_ALIGNMENT_EXTENSION_NAME,
        VK_VALVE_DESCRIPTOR_SET_HOST_MAPPING_EXTENSION_NAME, VK_NV_DESCRIPTOR_POOL_OVERALLOCATION_EXTENSION_NAME,
        VK_KHR_EXTERNAL_MEMORY_FD_EXTENSION_NAME, VK_EXT_MUTABLE_DESCRIPTOR_TYPE_EXTENSION_NAME};
    VkPhysicalDeviceDescriptorPoolOverallocationFeaturesNV over = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_POOL_OVERALLOCATION_FEATURES_NV, .descriptorPoolOverallocation = VK_TRUE};
    VkPhysicalDeviceMutableDescriptorTypeFeaturesEXT mutable = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MUTABLE_DESCRIPTOR_TYPE_FEATURES_EXT, .mutableDescriptorType = VK_TRUE};
    over.pNext = &mutable;
    VkPhysicalDeviceDescriptorSetHostMappingFeaturesVALVE host = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_SET_HOST_MAPPING_FEATURES_VALVE, .pNext = &over, .descriptorSetHostMapping = VK_TRUE};
    VkPhysicalDeviceBufferDeviceAddressAllocationAlignmentFeaturesVALVE alignment = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BUFFER_DEVICE_ADDRESS_ALLOCATION_ALIGNMENT_FEATURES_VALVE,
        .pNext = &host, .bufferDeviceAddressAllocationAlignment = VK_TRUE};
    VkPhysicalDeviceBufferDeviceAddressFeatures bda = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BUFFER_DEVICE_ADDRESS_FEATURES, .pNext = &alignment, .bufferDeviceAddress = VK_TRUE};
    VkPhysicalDeviceCopyMemoryIndirectFeaturesNV indirect = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_COPY_MEMORY_INDIRECT_FEATURES_NV, .indirectCopy = VK_TRUE};
    const char *copy_extensions[] = {VK_NV_COPY_MEMORY_INDIRECT_EXTENSION_NAME};
    bool alignment_mode = !strcmp(argv[3], "alignment");
    probe_device_extensions = extensions + (alignment_mode ? 0 : 1);
    probe_device_extension_count = ARRAY_LEN(extensions) - (alignment_mode ? 0 : 1);
    if (!alignment_mode) bda.pNext = &host;
    bool copy_mode = !strcmp(argv[3], "copy");
    if (copy_mode) {
        bda.pNext = &indirect;
        probe_device_extensions = copy_extensions;
        probe_device_extension_count = ARRAY_LEN(copy_extensions);
    }
    probe_device_features = &bda;
    init_vulkan(argv[1]);
#define EXTRA_LOAD(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n);
    EXTRA_FUNCS(EXTRA_LOAD)
    CHECK(vkGetBufferDeviceAddress && vkCreateFence && vkWaitForFences && vkCreateComputePipelines);
    if (alignment_mode) test_alignment(); else if (copy_mode) test_copy(); else test_descriptors();
    vkDestroyDevice(dev, NULL);
    printf("extension_memory_probe=PASS mode=%s checks=%u allocations=%u sets=%u gpu_submits=%u wrong=0 guard_violations=0 game_tested=0\n",
        argv[3], checks, allocations, pool_sets, submissions);
    return 0;
}
