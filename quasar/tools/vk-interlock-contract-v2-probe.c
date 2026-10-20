/* SPDX-License-Identifier: MIT */
#define main quasar_scenes_main
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#pragma clang diagnostic ignored "-Wunused-but-set-variable"
#pragma clang diagnostic ignored "-Wunused-function"
#include "vk-scenes.c"
#pragma clang diagnostic pop
#undef main
#pragma clang diagnostic ignored "-Wmissing-field-initializers"

static void require_fragment_storage(void)
{
    VkPhysicalDeviceFeatures supported;
    vkGetPhysicalDeviceFeatures(phys, &supported);
    if (!supported.fragmentStoresAndAtomics || !supported.shaderInt64) {
        printf("INTERLOCKCASE result=UNSUPPORTED fragment_storage=%u shader_int64=%u\n",
               supported.fragmentStoresAndAtomics, supported.shaderInt64);
        exit(3);
    }
    feats.shaderInt64 = VK_TRUE;
}

int main(int argc, char **argv)
{
    if (argc < 3 || argc > 6) return 2;
    const bool interlock = !(argc > 3 && !strcmp(argv[3], "noil"));
    const uint32_t draws = argc > 4 ? strtoul(argv[4], NULL, 10) : 64;
    const uint32_t side = argc > 5 ? strtoul(argv[5], NULL, 10) : 64;
    if (!draws || draws > 4096 || !side || side > 256) return 2;
    setvbuf(stdout, NULL, _IONBF, 0);
    spv_dir = argv[2];
    probe_api_version = VK_API_VERSION_1_3;
    VkPhysicalDeviceBufferDeviceAddressFeatures bda = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BUFFER_DEVICE_ADDRESS_FEATURES,
        .bufferDeviceAddress = VK_TRUE};
    VkPhysicalDeviceFragmentShaderInterlockFeaturesEXT fsi = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADER_INTERLOCK_FEATURES_EXT,
        .pNext = &bda, .fragmentShaderPixelInterlock = VK_TRUE};
    static const char *const exts[] = {VK_EXT_FRAGMENT_SHADER_INTERLOCK_EXTENSION_NAME};
    probe_device_extensions = exts;
    probe_device_extension_count = 1;
    probe_device_features = &fsi;
    probe_fragment_stores = true;
    probe_check_device_capabilities = require_fragment_storage;
    init_vulkan(argv[1]);
    PFN_vkGetBufferDeviceAddress get_bda = (PFN_vkGetBufferDeviceAddress)vkGetDeviceProcAddr(dev, "vkGetBufferDeviceAddress");
    PFN_vkCreateFence create_fence = (PFN_vkCreateFence)vkGetDeviceProcAddr(dev, "vkCreateFence");
    PFN_vkWaitForFences wait_fences = (PFN_vkWaitForFences)vkGetDeviceProcAddr(dev, "vkWaitForFences");
    PFN_vkDestroyFence destroy_fence = (PFN_vkDestroyFence)vkGetDeviceProcAddr(dev, "vkDestroyFence");
    if (!get_bda || !create_fence || !wait_fences || !destroy_fence) return 2;
    const size_t payload = (size_t)side * side * 8, guard = 256;
    VkBufferCreateInfo bci = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = payload + 2 * guard,
        .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE};
    VkBuffer buf;
    VKC(vkCreateBuffer(dev, &bci, NULL, &buf));
    VkMemoryRequirements req;
    vkGetBufferMemoryRequirements(dev, buf, &req);
    uint32_t type = UINT32_MAX;
    for (uint32_t i = 0; i < memprops.memoryTypeCount; i++) {
        const VkMemoryPropertyFlags want = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        if ((req.memoryTypeBits & (1u << i)) && (memprops.memoryTypes[i].propertyFlags & want) == want) { type = i; break; }
    }
    if (type == UINT32_MAX) return 2;
    VkMemoryAllocateFlagsInfo af = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO,
        .flags = VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT};
    VkMemoryAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .pNext = &af,
        .allocationSize = req.size, .memoryTypeIndex = type};
    VkDeviceMemory mem;
    VKC(vkAllocateMemory(dev, &ai, NULL, &mem));
    VKC(vkBindBufferMemory(dev, buf, mem, 0));
    uint8_t *mapped;
    VKC(vkMapMemory(dev, mem, 0, VK_WHOLE_SIZE, 0, (void **)&mapped));
    memset(mapped, 0xa5, payload + 2 * guard);
    memset(mapped + guard, 0, payload);
    VkBufferDeviceAddressInfo bai = {.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO, .buffer = buf};
    const uint64_t address = get_bda(dev, &bai) + guard;
    Target t = target_begin(VK_FORMAT_R8G8B8A8_UNORM, side, side);
    PipeDesc pd = pipe_defaults(t.rp, "pops-order.vert", interlock ? "pops-order.frag" : "pops-order-noil.frag", 1);
    vkCmdBindPipeline(t.cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe_new(&pd));
    float pc[16] = {0};
    memcpy(&pc[0], &address, 8);
    memcpy(&pc[2], &side, 4);
    pc[4] = 64.0f;
    push(t.cb, pc);
    vkCmdDraw(t.cb, 3, draws, 0, 0);
    vkCmdEndRenderPass(t.cb);
    VkMemoryBarrier host_read = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT, .dstAccessMask = VK_ACCESS_HOST_READ_BIT};
    vkCmdPipelineBarrier(t.cb, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_HOST_BIT,
                         0, 1, &host_read, 0, NULL, 0, NULL);
    VKC(vkEndCommandBuffer(t.cb));
    VkFenceCreateInfo fci = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VkFence fence;
    VKC(create_fence(dev, &fci, NULL, &fence));
    VkSubmitInfo si = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &t.cb};
    VKC(vkQueueSubmit(queue, 1, &si, fence));
    VkResult waited = wait_fences(dev, 1, &fence, VK_TRUE, UINT64_C(15000000000));
    if (waited != VK_SUCCESS) {
        printf("INTERLOCKCASE interlock=%d draws=%u side=%u result=WAIT_FAILED vk_result=%d\n", interlock, draws, side, waited);
        return 1;
    }
    destroy_fence(dev, fence, NULL);
    const uint32_t *counts = (const uint32_t *)(mapped + guard);
    unsigned bad_count = 0, bad_order = 0, bad_guard = 0;
    uint32_t min = UINT32_MAX, max = 0;
    for (uint32_t i = 0; i < side * side; i++) {
        bad_count += counts[2 * i] != draws;
        bad_order += counts[2 * i + 1] != 0;
        if (counts[2 * i] < min) min = counts[2 * i];
        if (counts[2 * i] > max) max = counts[2 * i];
    }
    for (size_t i = 0; i < guard; i++) bad_guard += mapped[i] != 0xa5 || mapped[guard + payload + i] != 0xa5;
    printf("INTERLOCKCASE interlock=%d draws=%u side=%u result=%s bad_count=%u bad_order=%u bad_guard=%u min=%u max=%u\n",
           interlock, draws, side, bad_count || bad_order || bad_guard ? "FAIL" : "PASS", bad_count, bad_order, bad_guard, min, max);
    return bad_count || bad_order || bad_guard ? 1 : 0;
}
