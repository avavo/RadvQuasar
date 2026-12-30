#define main quasar_scenes_main
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#pragma clang diagnostic ignored "-Wunused-but-set-variable"
#include "vk-scenes.c"
#pragma clang diagnostic pop
#undef main

static int
report_budget(void)
{
    PFN_vkGetPhysicalDeviceMemoryProperties2 query =
        (PFN_vkGetPhysicalDeviceMemoryProperties2)gipa(inst, "vkGetPhysicalDeviceMemoryProperties2");
    if (!query) return 2;
    VkPhysicalDeviceMemoryBudgetPropertiesEXT budget = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_BUDGET_PROPERTIES_EXT};
    VkPhysicalDeviceMemoryProperties2 properties = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_PROPERTIES_2, .pNext = &budget};
    query(phys, &properties);
    for (unsigned i = 0; i < properties.memoryProperties.memoryHeapCount; ++i)
        printf("memory_budget heap=%u size=%llu budget=%llu usage=%llu flags=0x%x\n", i,
               (unsigned long long)properties.memoryProperties.memoryHeaps[i].size,
               (unsigned long long)budget.heapBudget[i], (unsigned long long)budget.heapUsage[i],
               properties.memoryProperties.memoryHeaps[i].flags);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc != 2 && (argc != 3 || (strcmp(argv[2], "--bc6h-sweep") && strcmp(argv[2], "--budget")))) return 2;
    setvbuf(stdout, NULL, _IONBF, 0);
    init_vulkan(argv[1]);
    PFN_vkDestroyImage destroy_image = (PFN_vkDestroyImage)vkGetDeviceProcAddr(dev, "vkDestroyImage");
    PFN_vkDestroyDevice destroy_device = (PFN_vkDestroyDevice)vkGetDeviceProcAddr(dev, "vkDestroyDevice");
    if (!destroy_image || !destroy_device) return 2;
    if (argc == 3 && !strcmp(argv[2], "--budget")) {
        int result = report_budget();
        destroy_device(dev, NULL);
        return result;
    }
    if (argc == 3) {
        const struct { uint32_t w, h, d, layers; } sizes[] = {
            {1,1,1,1}, {4,4,1,1}, {16,16,1,1}, {32,32,1,1}, {64,64,1,1},
            {128,128,1,1}, {256,256,1,1}, {257,129,1,1}, {512,512,1,1},
            {1024,1,1,1}, {1024,1024,1,1}, {2048,2048,1,1}, {4096,4096,1,1},
            {256,256,1,6}, {128,128,8,1}, {512,512,8,1},
        };
        for (unsigned i = 0; i < ARRAY_LEN(sizes); i++) {
            for (unsigned chain = 0; chain < 2; chain++) {
                unsigned levels = 1, dimension = sizes[i].w;
                if (sizes[i].h > dimension) dimension = sizes[i].h;
                if (sizes[i].d > dimension) dimension = sizes[i].d;
                if (chain) while (dimension > 1) { dimension >>= 1; levels++; }
                VkImageCreateInfo info = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
                    .imageType = sizes[i].d > 1 ? VK_IMAGE_TYPE_3D : VK_IMAGE_TYPE_2D,
                    .format = VK_FORMAT_BC6H_UFLOAT_BLOCK,
                    .extent = {sizes[i].w, sizes[i].h, sizes[i].d}, .mipLevels = levels,
                    .arrayLayers = sizes[i].layers, .samples = VK_SAMPLE_COUNT_1_BIT,
                    .tiling = VK_IMAGE_TILING_OPTIMAL,
                    .usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                    .sharingMode = VK_SHARING_MODE_EXCLUSIVE, .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED};
                VkImage image;
                VkResult result = vkCreateImage(dev, &info, NULL, &image);
                if (result != VK_SUCCESS) {
                    printf("bc6h_allocation=FAIL index=%u levels=%u result=%d\n", i, levels, result);
                    return 1;
                }
                VkMemoryRequirements req;
                vkGetImageMemoryRequirements(dev, image, &req);
                printf("bc6h_allocation=PASS size=%ux%ux%u layers=%u levels=%u bytes=%llu alignment=%llu\n",
                       sizes[i].w, sizes[i].h, sizes[i].d, sizes[i].layers, levels,
                       (unsigned long long)req.size, (unsigned long long)req.alignment);
                destroy_image(dev, image, NULL);
            }
        }
        destroy_device(dev, NULL);
        return 0;
    }
    const struct { const char *name; VkFormat format; } formats[] = {
        {"bc1", VK_FORMAT_BC1_RGBA_UNORM_BLOCK}, {"bc2", VK_FORMAT_BC2_UNORM_BLOCK},
        {"bc3", VK_FORMAT_BC3_UNORM_BLOCK}, {"bc4", VK_FORMAT_BC4_UNORM_BLOCK},
        {"bc4sn", VK_FORMAT_BC4_SNORM_BLOCK}, {"bc5", VK_FORMAT_BC5_UNORM_BLOCK},
        {"bc5sn", VK_FORMAT_BC5_SNORM_BLOCK}, {"bc6u", VK_FORMAT_BC6H_UFLOAT_BLOCK},
        {"bc6s", VK_FORMAT_BC6H_SFLOAT_BLOCK}, {"bc7", VK_FORMAT_BC7_UNORM_BLOCK},
        {"bc7s", VK_FORMAT_BC7_SRGB_BLOCK},
    };
    for (unsigned f = 0; f < ARRAY_LEN(formats); f++) {
        for (unsigned chain = 0; chain < 2; chain++) {
            VkImageCreateInfo info = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
                .imageType = VK_IMAGE_TYPE_2D, .format = formats[f].format,
                .extent = {4096, 4096, 1}, .mipLevels = chain ? 13 : 1,
                .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT,
                .tiling = VK_IMAGE_TILING_OPTIMAL,
                .usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                .sharingMode = VK_SHARING_MODE_EXCLUSIVE, .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED};
            VkImage image;
            VkResult result = vkCreateImage(dev, &info, NULL, &image);
            if (result != VK_SUCCESS) {
                printf("bcn_allocation=FAIL format=%s result=%d\n", formats[f].name, result);
                return 1;
            }
            VkMemoryRequirements requirements;
            vkGetImageMemoryRequirements(dev, image, &requirements);
            printf("bcn_allocation=PASS format=%s size=4096x4096 levels=%u bytes=%llu alignment=%llu memory_types=0x%x gpu_work_submitted=0 memory_bound=0\n",
                formats[f].name, info.mipLevels, (unsigned long long)requirements.size,
                (unsigned long long)requirements.alignment, requirements.memoryTypeBits);
            destroy_image(dev, image, NULL);
        }
    }
    destroy_device(dev, NULL);
    return 0;
}
