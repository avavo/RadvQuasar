#define main quasar_scenes_main
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#pragma clang diagnostic ignored "-Wunused-but-set-variable"
#pragma clang diagnostic ignored "-Wunused-function"
#include "vk-scenes.c"
#pragma clang diagnostic pop
#undef main

#define REQUIRE(condition) do { if (!(condition)) { printf("BUFFERMARKER result=FAIL line=%d\n", __LINE__); return 1; } } while (0)

int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    setvbuf(stdout, NULL, _IONBF, 0);
    probe_api_version = VK_API_VERSION_1_3;
    static const char *const extensions[] = {VK_AMD_BUFFER_MARKER_EXTENSION_NAME};
    probe_device_extensions = extensions;
    probe_device_extension_count = 1;
    VkPhysicalDeviceSynchronization2Features sync = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SYNCHRONIZATION_2_FEATURES,
        .synchronization2 = VK_TRUE};
    probe_device_features = &sync;
    init_vulkan(argv[1]);
    PFN_vkCmdWriteBufferMarkerAMD write1 = (PFN_vkCmdWriteBufferMarkerAMD)vkGetDeviceProcAddr(dev, "vkCmdWriteBufferMarkerAMD");
    PFN_vkCmdWriteBufferMarker2AMD write2 = (PFN_vkCmdWriteBufferMarker2AMD)vkGetDeviceProcAddr(dev, "vkCmdWriteBufferMarker2AMD");
    PFN_vkCreateFence create_fence = (PFN_vkCreateFence)vkGetDeviceProcAddr(dev, "vkCreateFence");
    PFN_vkWaitForFences wait_fences = (PFN_vkWaitForFences)vkGetDeviceProcAddr(dev, "vkWaitForFences");
    PFN_vkDestroyFence destroy_fence = (PFN_vkDestroyFence)vkGetDeviceProcAddr(dev, "vkDestroyFence");
    REQUIRE(write1 && write2 && create_fence && wait_fences && destroy_fence);
    VkBufferCreateInfo buffer_info = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = 2048, .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT};
    VkBuffer buffer;
    VKC(vkCreateBuffer(dev, &buffer_info, NULL, &buffer));
    VkMemoryRequirements requirements;
    vkGetBufferMemoryRequirements(dev, buffer, &requirements);
    uint32_t type = UINT32_MAX;
    for (uint32_t i = 0; i < memprops.memoryTypeCount; i++) {
        const VkMemoryPropertyFlags wanted = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        if ((requirements.memoryTypeBits & (1u << i)) && (memprops.memoryTypes[i].propertyFlags & wanted) == wanted) {
            type = i;
            break;
        }
    }
    REQUIRE(type != UINT32_MAX);
    VkMemoryAllocateInfo allocation = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
        .allocationSize = requirements.size, .memoryTypeIndex = type};
    VkDeviceMemory memory;
    VKC(vkAllocateMemory(dev, &allocation, NULL, &memory));
    VKC(vkBindBufferMemory(dev, buffer, memory, 0));
    uint8_t *mapped;
    VKC(vkMapMemory(dev, memory, 0, VK_WHOLE_SIZE, 0, (void **)&mapped));
    const VkPipelineStageFlagBits stages[] = {VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
        VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT};
    unsigned markers = 0, guards = 0;
    for (unsigned round = 0; round < 4; round++) {
        memset(mapped, 0xa5, 2048);
        VkCommandBuffer cb = cb_begin();
        for (unsigned i = 0; i < 128; i++) {
            const uint32_t value = 0xcaf00000u | (round << 12) | i;
            if (i < 64) write1(cb, stages[i % 4], buffer, 256 + i * 4, value);
            else write2(cb, stages[i % 4], buffer, 256 + i * 4, value);
        }
        VkMemoryBarrier barrier = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
            .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT, .dstAccessMask = VK_ACCESS_HOST_READ_BIT};
        vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_HOST_BIT,
            0, 1, &barrier, 0, NULL, 0, NULL);
        VKC(vkEndCommandBuffer(cb));
        VkFenceCreateInfo fence_info = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        VkFence fence;
        VKC(create_fence(dev, &fence_info, NULL, &fence));
        VkSubmitInfo submit = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
            .commandBufferCount = 1, .pCommandBuffers = &cb};
        VKC(vkQueueSubmit(queue, 1, &submit, fence));
        VKC(wait_fences(dev, 1, &fence, VK_TRUE, UINT64_C(5000000000)));
        destroy_fence(dev, fence, NULL);
        for (unsigned i = 0; i < 128; i++) {
            REQUIRE(((uint32_t *)(mapped + 256))[i] == (0xcaf00000u | (round << 12) | i));
            markers++;
        }
        for (unsigned i = 0; i < 2048; i++) {
            if (i >= 256 && i < 768) continue;
            REQUIRE(mapped[i] == 0xa5);
            guards++;
        }
    }
    printf("BUFFERMARKER result=PASS variants=2 stages=4 submits=4 markers=%u guard_bytes=%u\n", markers, guards);
    return 0;
}
