static void state_case(VkFormat format)
{
    PFN_vkCreateComputePipelines create = (PFN_vkCreateComputePipelines)vkGetDeviceProcAddr(dev, "vkCreateComputePipelines");
    PFN_vkCmdDispatch dispatch = (PFN_vkCmdDispatch)vkGetDeviceProcAddr(dev, "vkCmdDispatch");
    PFN_vkResetCommandBuffer reset = (PFN_vkResetCommandBuffer)vkGetDeviceProcAddr(dev, "vkResetCommandBuffer");
    PFN_vkResetCommandPool reset_pool = (PFN_vkResetCommandPool)vkGetDeviceProcAddr(dev, "vkResetCommandPool");
    PFN_vkResetFences reset_fences = (PFN_vkResetFences)vkGetDeviceProcAddr(dev, "vkResetFences");
    PFN_vkDestroyDescriptorPool destroy_pool = (PFN_vkDestroyDescriptorPool)vkGetDeviceProcAddr(dev, "vkDestroyDescriptorPool");
    PFN_vkDestroyPipelineLayout destroy_layout = (PFN_vkDestroyPipelineLayout)vkGetDeviceProcAddr(dev, "vkDestroyPipelineLayout");
    PFN_vkDestroyDescriptorSetLayout destroy_set_layout = (PFN_vkDestroyDescriptorSetLayout)vkGetDeviceProcAddr(dev, "vkDestroyDescriptorSetLayout");
    PFN_vkDestroyShaderModule destroy_shader = (PFN_vkDestroyShaderModule)vkGetDeviceProcAddr(dev, "vkDestroyShaderModule");
    PFN_vkBindBufferMemory2 bind2 = (PFN_vkBindBufferMemory2)vkGetDeviceProcAddr(dev,
        !strcmp(upload_api, "khr") ? "vkBindBufferMemory2KHR" : "vkBindBufferMemory2");
    if (!create || !dispatch || !reset || !reset_pool || !bind2 || !reset_fences ||
        !destroy_pool || !destroy_layout || !destroy_set_layout || !destroy_shader) exit(1);
    uint32_t offset = props.limits.minStorageBufferOffsetAlignment;
    if (offset < 256) offset = 256;
    Buf input = buf_new(offset + 256, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    Buf output = buf_new(offset + 1024, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    memset(input.map, 0, input.size); memset(output.map, 0xa5, output.size);
    *(uint32_t *)(input.map + offset) = 1000;
    VkDescriptorSetLayout layouts[2];
    VkDescriptorSetLayoutBinding binding = {0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL};
    VkDescriptorSetLayoutCreateInfo li = {.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount=1, .pBindings=&binding};
    for (unsigned i=0; i<2; i++) VKC(vkCreateDescriptorSetLayout(dev, &li, NULL, &layouts[i]));
    VkPushConstantRange range = {VK_SHADER_STAGE_COMPUTE_BIT, 0, 16};
    VkPipelineLayoutCreateInfo pi = {.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount=2,
        .pSetLayouts=layouts, .pushConstantRangeCount=1, .pPushConstantRanges=&range};
    VkPipelineLayout layout; VKC(vkCreatePipelineLayout(dev, &pi, NULL, &layout));
    VkComputePipelineCreateInfo ci = {.sType=VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage={.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage=VK_SHADER_STAGE_COMPUTE_BIT,
            .module=shader("bcn-state.comp"), .pName="main"}, .layout=layout, .basePipelineIndex=-1};
    VkPipeline pipeline; VKC(create(dev, VK_NULL_HANDLE, 1, &ci, NULL, &pipeline));
    destroy_shader(dev, ci.stage.module, NULL);
    VkDescriptorPoolSize ps = {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC, 2};
    VkDescriptorPoolCreateInfo pool_info = {.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets=2, .poolSizeCount=1, .pPoolSizes=&ps};
    VkDescriptorPool pool; VKC(vkCreateDescriptorPool(dev, &pool_info, NULL, &pool));
    VkDescriptorSetAllocateInfo ai = {.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool=pool, .descriptorSetCount=2, .pSetLayouts=layouts};
    VkDescriptorSet sets[2]; VKC(vkAllocateDescriptorSets(dev, &ai, sets));
    VkDescriptorBufferInfo buffers[2] = {{input.buf, 0, 4}, {output.buf, 0, 1024}};
    VkWriteDescriptorSet writes[2] = {0};
    for (unsigned i=0; i<2; i++) {
        writes[i].sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; writes[i].dstSet=sets[i];
        writes[i].descriptorCount=1; writes[i].descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC;
        writes[i].pBufferInfo=&buffers[i];
    }
    vkUpdateDescriptorSets(dev, 2, writes, 0, NULL);
    Img image = img_new(format, 4, 4, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_TEX);
    Buf upload = buf_new(16, 0); memset(upload.map, 0, 16);
    rng_state=0x12345678; make_block(upload.map, format, 0);
    VkCommandBuffer cb=cb_begin();
    barrier(cb, &image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL);
    finish(cb);
    VkCommandBufferAllocateInfo ca = {.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool=cpool, .level=VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount=1};
    VKC(vkAllocateCommandBuffers(dev, &ca, &cb));
    VkFenceCreateInfo fence_info = {.sType=VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VkFence fence; VKC(vkCreateFence(dev, &fence_info, NULL, &fence));
    unsigned wrong=0, guards=0;
    for (unsigned iteration=0; iteration<3; iteration++) {
        memset(output.map, 0xa5, output.size);
        *(uint32_t *)(input.map + offset) = 1000 + iteration;
        VkCommandBufferBeginInfo bi = {.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        VKC(vkBeginCommandBuffer(cb, &bi));
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
        for (unsigned set=0; set<2; set++)
            vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, layout, set, 1, &sets[set], 1, &offset);
        uint32_t pc[4]={17,31,0,0};
        vkCmdPushConstants(cb, layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, 8, pc);
        for (unsigned i=0; i<140; i++) {
            if (i) mem_barrier(cb);
            pc[2]=i;
            vkCmdPushConstants(cb, layout, VK_SHADER_STAGE_COMPUTE_BIT, 8, 8, pc+2);
            VkBufferImageCopy region = {.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1}, .imageExtent={4,4,1}};
            if (copy_buffer_to_image2) {
                VkBufferImageCopy2 r={.sType=VK_STRUCTURE_TYPE_BUFFER_IMAGE_COPY_2,
                    .imageSubresource=region.imageSubresource, .imageExtent=region.imageExtent};
                VkCopyBufferToImageInfo2 info={.sType=VK_STRUCTURE_TYPE_COPY_BUFFER_TO_IMAGE_INFO_2,
                    .srcBuffer=upload.buf, .dstImage=image.img, .dstImageLayout=VK_IMAGE_LAYOUT_GENERAL, .regionCount=1, .pRegions=&r};
                copy_buffer_to_image2(cb, &info);
            } else vkCmdCopyBufferToImage(cb, upload.buf, image.img, VK_IMAGE_LAYOUT_GENERAL, 1, &region);
            dispatch(cb,1,1,1);
        }
        mem_barrier(cb);
        VKC(vkEndCommandBuffer(cb));
        VkSubmitInfo submit={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,.commandBufferCount=1,.pCommandBuffers=&cb};
        VKC(reset_fences(dev,1,&fence));
        VKC(vkQueueSubmit(queue,1,&submit,fence));
        VKC(vkWaitForFences(dev,1,&fence,VK_TRUE,15000000000ull));
        for (unsigned i=0; i<140; i++) wrong+=((uint32_t *)(output.map+offset))[i]!=(1048+iteration);
        for (unsigned i=0; i<offset; i++) guards+=output.map[i]!=0xa5;
        for (unsigned i=offset+560; i<output.size; i++) guards+=output.map[i]!=0xa5;
        if (iteration==0) VKC(reset(cb,0));
        if (iteration==1) VKC(reset_pool(dev,cpool,0));
    }
    vkFreeCommandBuffers(dev,cpool,1,&cb);
    vkDestroyFence(dev,fence,NULL);
    printf("bcn_state=%s api=%s dispatches=420 multiple_sets=2 dynamic_offsets=2 partial_push=1 cb_reset=1 pool_reset=1 wrong=%u guard_violations=%u gpu_tested=1 game_tested=0\n",
        wrong||guards?"FAIL":"PASS",upload_api,wrong,guards);
    total_wrong+=wrong; total_guards+=guards;
    vkDestroyPipeline(dev,pipeline,NULL);
    destroy_pool(dev,pool,NULL);
    destroy_layout(dev,layout,NULL);
    for (unsigned i=0;i<2;i++) destroy_set_layout(dev,layouts[i],NULL);
    drop_buffer(&upload); drop_buffer(&input); drop_buffer(&output); drop_image(&image);
}
