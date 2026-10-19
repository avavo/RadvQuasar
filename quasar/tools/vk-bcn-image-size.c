/* Prints the allocation the driver requires for emulated BCn textures (original blocks + carrier). */
#define main quasar_scenes_main
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#pragma clang diagnostic ignored "-Wunused-but-set-variable"
#pragma clang diagnostic ignored "-Wunused-function"
#include "vk-scenes.c"
#pragma clang diagnostic pop
#undef main

static PFN_vkDestroyImage destroy_image;

static void measure(const char *name, VkFormat format, uint32_t size, uint32_t levels, uint32_t layers, bool cube)
{
    VkImageCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .flags = cube ? VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT : 0,
        .imageType = VK_IMAGE_TYPE_2D, .format = format, .extent = {size, size, 1},
        .mipLevels = levels, .arrayLayers = layers, .samples = VK_SAMPLE_COUNT_1_BIT,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
    };
    VkImage image;
    VkResult result = vkCreateImage(dev, &info, NULL, &image);
    if (result != VK_SUCCESS) {
        printf("bcn_image_size=FAIL name=%s result=%d\n", name, result);
        return;
    }
    VkMemoryRequirements req;
    vkGetImageMemoryRequirements(dev, image, &req);
    printf("bcn_image_size=PASS name=%s size=%u levels=%u layers=%u bytes=%llu mib=%.3f\n", name, size, levels,
           layers, (unsigned long long)req.size, req.size / 1048576.0);
    destroy_image(dev, image, NULL);
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        printf("usage: vk-bcn-image-size <icd.so|system>\n");
        return 2;
    }
    init_vulkan(argv[1]);
    destroy_image = (PFN_vkDestroyImage)vkGetDeviceProcAddr(dev, "vkDestroyImage");
    if (!destroy_image) return 1;
    const struct { const char *name; VkFormat format; } formats[] = {
        {"bc5", VK_FORMAT_BC5_UNORM_BLOCK}, {"bc5sn", VK_FORMAT_BC5_SNORM_BLOCK},
        {"bc6u", VK_FORMAT_BC6H_UFLOAT_BLOCK}, {"bc6s", VK_FORMAT_BC6H_SFLOAT_BLOCK},
        {"bc4", VK_FORMAT_BC4_UNORM_BLOCK}, {"bc7", VK_FORMAT_BC7_UNORM_BLOCK}, {"bc7s", VK_FORMAT_BC7_SRGB_BLOCK},
    };
    for (unsigned i = 0; i < ARRAY_LEN(formats); i++) {
        measure(formats[i].name, formats[i].format, 4096, 1, 1, false);
        measure(formats[i].name, formats[i].format, 4096, 13, 1, false);
        measure(formats[i].name, formats[i].format, 2048, 12, 1, false);
    }
    measure("bc6u-cube", VK_FORMAT_BC6H_UFLOAT_BLOCK, 512, 10, 6, true);
    return 0;
}
