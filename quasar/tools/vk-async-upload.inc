static VkCommandPool probe_upload_pool;
static PFN_vkCreateSemaphore probe_create_semaphore;
static PFN_vkDestroySemaphore probe_destroy_semaphore;
static PFN_vkCreateFence probe_create_fence;
static PFN_vkDestroyFence probe_destroy_fence;
static PFN_vkWaitForFences probe_wait_fences;
static PFN_vkFreeCommandBuffers probe_free_commands;
static PFN_vkDestroyCommandPool probe_destroy_pool;

static void probe_upload_setup(void)
{
    if (!probe_async_upload) return;
#define UPLOAD_LOAD(field, name) field = (PFN_##name)vkGetDeviceProcAddr(dev, #name); if (!field) exit(1);
    UPLOAD_LOAD(probe_create_semaphore, vkCreateSemaphore)
    UPLOAD_LOAD(probe_destroy_semaphore, vkDestroySemaphore)
    UPLOAD_LOAD(probe_create_fence, vkCreateFence)
    UPLOAD_LOAD(probe_destroy_fence, vkDestroyFence)
    UPLOAD_LOAD(probe_wait_fences, vkWaitForFences)
    UPLOAD_LOAD(probe_free_commands, vkFreeCommandBuffers)
    UPLOAD_LOAD(probe_destroy_pool, vkDestroyCommandPool)
#undef UPLOAD_LOAD
    VkCommandPoolCreateInfo pool = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .queueFamilyIndex = probe_upload_family};
    VKC(vkCreateCommandPool(dev, &pool, NULL, &probe_upload_pool));
    printf("probe_async_upload upload_family=%u graphics_family=%u ownership=exclusive semaphore=1\n",
           probe_upload_family, qfam);
}

static VkCommandBuffer probe_upload_begin(void)
{
    if (!probe_async_upload) return cb_begin();
    VkCommandBufferAllocateInfo alloc = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = probe_upload_pool, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1};
    VkCommandBufferBeginInfo begin = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    VkCommandBuffer cb;
    VKC(vkAllocateCommandBuffers(dev, &alloc, &cb));
    VKC(vkBeginCommandBuffer(cb, &begin));
    return cb;
}

static void probe_upload_finish(VkCommandBuffer cb, const Img *texture)
{
    VkImageMemoryBarrier handoff = {.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
        .oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, .newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        .srcQueueFamilyIndex = probe_upload_family, .dstQueueFamilyIndex = qfam,
        .image = texture->img, .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
                         0, 0, NULL, 0, NULL, 1, &handoff);
    VKC(vkEndCommandBuffer(cb));
    VkSemaphoreCreateInfo sem_info = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    VkSemaphore sem;
    VKC(probe_create_semaphore(dev, &sem_info, NULL, &sem));
    VkSubmitInfo upload = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
        .commandBufferCount = 1, .pCommandBuffers = &cb, .signalSemaphoreCount = 1, .pSignalSemaphores = &sem};
    VKC(vkQueueSubmit(probe_upload_queue, 1, &upload, VK_NULL_HANDLE));
    VkCommandBuffer acquire = cb_begin();
    handoff.srcAccessMask = 0;
    handoff.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    vkCmdPipelineBarrier(acquire, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                         0, 0, NULL, 0, NULL, 1, &handoff);
    VKC(vkEndCommandBuffer(acquire));
    VkPipelineStageFlags wait_stage = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
    VkSubmitInfo sample = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
        .waitSemaphoreCount = 1, .pWaitSemaphores = &sem, .pWaitDstStageMask = &wait_stage,
        .commandBufferCount = 1, .pCommandBuffers = &acquire};
    VkFenceCreateInfo fence_info = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VkFence fence;
    VKC(probe_create_fence(dev, &fence_info, NULL, &fence));
    VKC(vkQueueSubmit(queue, 1, &sample, fence));
    VkResult result = probe_wait_fences(dev, 1, &fence, VK_TRUE, 15000000000ull);
    if (result != VK_SUCCESS) { printf("FAIL async_upload_wait=%d no_further_submit=1\n", result); exit(1); }
    probe_destroy_fence(dev, fence, NULL);
    probe_destroy_semaphore(dev, sem, NULL);
    probe_free_commands(dev, probe_upload_pool, 1, &cb);
    probe_free_commands(dev, cpool, 1, &acquire);
}

static void probe_upload_cleanup(void)
{
    if (probe_async_upload) probe_destroy_pool(dev, probe_upload_pool, NULL);
}
