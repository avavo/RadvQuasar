#define main quasar_scenes_main
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#pragma clang diagnostic ignored "-Wunused-but-set-variable"
#include "vk-scenes.c"
#pragma clang diagnostic pop
#undef main

int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    setvbuf(stdout, NULL, _IONBF, 0);
    init_vulkan(argv[1]);
    PFN_vkDestroyImage destroy_image = (PFN_vkDestroyImage)vkGetDeviceProcAddr(dev, "vkDestroyImage");
    PFN_vkDestroyDevice destroy_device = (PFN_vkDestroyDevice)vkGetDeviceProcAddr(dev, "vkDestroyDevice");
    if (!destroy_image || !destroy_device) return 2;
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
