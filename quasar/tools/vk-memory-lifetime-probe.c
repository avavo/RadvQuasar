/* SPDX-License-Identifier: MIT */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#define QUASAR_IMAGE_MEMORY_NO_MAIN
#include "vk-image-memory-probe.c"
#pragma clang diagnostic pop

static PFN_vkGetPhysicalDeviceMemoryProperties2 memory_properties2;
static uint64_t usage(const char *phase)
{
    VkPhysicalDeviceMemoryBudgetPropertiesEXT budget = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_BUDGET_PROPERTIES_EXT};
    VkPhysicalDeviceMemoryProperties2 properties = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_PROPERTIES_2, .pNext = &budget};
    memory_properties2(phys, &properties);
    uint64_t bytes = 0;
    for (unsigned i = 0; i < properties.memoryProperties.memoryHeapCount; ++i) bytes += budget.heapUsage[i];
    printf("memory_lifetime phase=%s bytes=%llu\n", phase, (unsigned long long)bytes);
    return bytes;
}

int main(int argc, char **argv)
{
    if (argc != 3) return 2;
    setvbuf(stdout, NULL, _IONBF, 0);
    spv_dir = argv[2];
    init_vulkan(argv[1]);
#define LOAD_EXTRA(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n); if (!n) return 1;
    EXTRA_FUNCS(LOAD_EXTRA)
    memory_properties2 = (PFN_vkGetPhysicalDeviceMemoryProperties2)gipa(inst, "vkGetPhysicalDeviceMemoryProperties2");
    PFN_vkResetCommandBuffer reset = (PFN_vkResetCommandBuffer)vkGetDeviceProcAddr(dev, "vkResetCommandBuffer");
    PFN_vkDestroyCommandPool destroy_pool = (PFN_vkDestroyCommandPool)vkGetDeviceProcAddr(dev, "vkDestroyCommandPool");
    if (!memory_properties2 || !reset || !destroy_pool) return 1;
    destroy_pool(dev, cpool, NULL);
    VkCommandPoolCreateInfo pool = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, .queueFamilyIndex = qfam};
    VKC(vkCreateCommandPool(dev, &pool, NULL, &cpool));
    Buf upload = buf_new(16, 0);
    memset(upload.map, 0, 16); upload.map[0] = 0x40;
    Img image = img_new(VK_FORMAT_BC7_UNORM_BLOCK, 4, 4, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_TEX);
    VkCommandBuffer cb = cb_begin();
    barrier(cb, &image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkBufferImageCopy copy = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {4, 4, 1}};
    for (unsigned i = 0; i < 16384; ++i)
        vkCmdCopyBufferToImage(cb, upload.buf, image.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
    VKC(vkEndCommandBuffer(cb));
    usage("recorded_unsubmitted");
    VKC(reset(cb, 0));
    uint64_t retained = usage("reset_retained");
    VkCommandBufferBeginInfo begin = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    VKC(vkBeginCommandBuffer(cb, &begin));
    VKC(vkEndCommandBuffer(cb));
    VKC(reset(cb, VK_COMMAND_BUFFER_RESET_RELEASE_RESOURCES_BIT));
    uint64_t released = usage("reset_released");
    vkFreeCommandBuffers(dev, cpool, 1, &cb);
    drop_image(&image); drop_buffer(&upload);
    uint64_t floor = 0, peak = 0, final = 0;
    const VkFormat formats[] = {VK_FORMAT_BC4_UNORM_BLOCK, VK_FORMAT_BC5_UNORM_BLOCK,
                               VK_FORMAT_BC6H_UFLOAT_BLOCK, VK_FORMAT_BC7_UNORM_BLOCK};
    for (unsigned round = 0; round < 12; ++round) {
        for (unsigned f = 0; f < ARRAY_LEN(formats); ++f) {
            unsigned block_bytes = f == 0 ? 8 : 16;
            Buf input = buf_new((VkDeviceSize)512 * 512 * block_bytes, 0);
            memset(input.map, 0, input.size);
            if (f == 3) for (unsigned b = 0; b < 512 * 512; ++b) input.map[b * 16] = 0x40;
            Img texture = img_new(formats[f], 2048, 2048, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_TEX);
            cb = cb_begin();
            barrier(cb, &texture, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
            copy.imageExtent = (VkExtent3D){2048, 2048, 1};
            vkCmdCopyBufferToImage(cb, input.buf, texture.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
            finish(cb);
            drop_image(&texture); drop_buffer(&input);
        }
        final = usage("cycle_released");
        if (round == 0) floor = final;
        if (final > peak) peak = final;
    }
    bool bounded = peak <= floor + (UINT64_C(8) << 20);
    destroy_pool(dev, cpool, NULL);
    vkDestroyDevice(dev, NULL);
    printf("memory_lifetime_probe=%s cycles=12 textures=48 reset_freed_bytes=%llu cycle_first=%llu cycle_last=%llu cycle_peak=%llu game_tested=0 device_8gb_tested=0\n",
        bounded ? "PASS" : "FAIL", (unsigned long long)(retained >= released ? retained - released : 0),
        (unsigned long long)floor, (unsigned long long)final, (unsigned long long)peak);
    return bounded ? 0 : 1;
}
