/* Compare maintenance4's pre-creation query with the actual image requirements.
 * No image memory is allocated and no GPU commands are submitted. */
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
    const char *extensions[] = {VK_KHR_MAINTENANCE_4_EXTENSION_NAME};
    VkPhysicalDeviceMaintenance4Features m4 = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_4_FEATURES,
        .maintenance4 = VK_TRUE};
    probe_device_extensions = extensions;
    probe_device_extension_count = ARRAY_LEN(extensions);
    probe_device_features = &m4;
    probe_api_version = VK_API_VERSION_1_3;
    init_vulkan(argv[1]);
    PFN_vkGetDeviceImageMemoryRequirements query = (PFN_vkGetDeviceImageMemoryRequirements)
        vkGetDeviceProcAddr(dev, "vkGetDeviceImageMemoryRequirements");
    PFN_vkGetDeviceImageMemoryRequirementsKHR query_khr = (PFN_vkGetDeviceImageMemoryRequirementsKHR)
        vkGetDeviceProcAddr(dev, "vkGetDeviceImageMemoryRequirementsKHR");
    PFN_vkDestroyImage destroy = (PFN_vkDestroyImage)vkGetDeviceProcAddr(dev, "vkDestroyImage");
    if (!query || !query_khr || !destroy) return 2;
    const VkFormat formats[] = {VK_FORMAT_R8G8B8A8_UNORM,
        VK_FORMAT_BC1_RGB_UNORM_BLOCK, VK_FORMAT_BC1_RGB_SRGB_BLOCK,
        VK_FORMAT_BC1_RGBA_UNORM_BLOCK, VK_FORMAT_BC1_RGBA_SRGB_BLOCK,
        VK_FORMAT_BC2_UNORM_BLOCK, VK_FORMAT_BC2_SRGB_BLOCK,
        VK_FORMAT_BC3_UNORM_BLOCK, VK_FORMAT_BC3_SRGB_BLOCK,
        VK_FORMAT_BC4_UNORM_BLOCK, VK_FORMAT_BC4_SNORM_BLOCK,
        VK_FORMAT_BC5_UNORM_BLOCK, VK_FORMAT_BC5_SNORM_BLOCK,
        VK_FORMAT_BC6H_UFLOAT_BLOCK, VK_FORMAT_BC6H_SFLOAT_BLOCK, VK_FORMAT_BC7_UNORM_BLOCK,
        VK_FORMAT_BC7_SRGB_BLOCK};
    const uint32_t sizes[] = {13, 256, 1024};
    unsigned wrong = 0, count = 0;
    for (unsigned f = 0; f < ARRAY_LEN(formats); ++f)
    for (unsigned s = 0; s < ARRAY_LEN(sizes); ++s)
    for (unsigned mip = 1; mip <= 2; ++mip)
    for (unsigned variant = 0; variant < 4; ++variant) {
        VkImageFormatListCreateInfo list = {.sType = VK_STRUCTURE_TYPE_IMAGE_FORMAT_LIST_CREATE_INFO,
            .viewFormatCount = 1, .pViewFormats = &formats[f]};
        VkImageCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
            .pNext = variant == 1 ? &list : NULL,
            .flags = variant == 1 ? VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT : 0,
            .imageType = variant == 3 ? VK_IMAGE_TYPE_3D : VK_IMAGE_TYPE_2D, .format = formats[f],
            .extent = {sizes[s], sizes[s], variant == 3 ? 4 : 1}, .mipLevels = mip,
            .arrayLayers = variant == 2 ? 4 : 1,
            .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = VK_IMAGE_TILING_OPTIMAL,
            .usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
                     VK_IMAGE_USAGE_TRANSFER_DST_BIT};
        VkDeviceImageMemoryRequirements qi = {.sType = VK_STRUCTURE_TYPE_DEVICE_IMAGE_MEMORY_REQUIREMENTS,
            .pCreateInfo = &ci};
        VkMemoryRequirements2 pre = {.sType = VK_STRUCTURE_TYPE_MEMORY_REQUIREMENTS_2};
        VkMemoryRequirements2 khr = {.sType = VK_STRUCTURE_TYPE_MEMORY_REQUIREMENTS_2};
        query(dev, &qi, &pre);
        query_khr(dev, &qi, &khr);
        VkImage image;
        VKC(vkCreateImage(dev, &ci, NULL, &image));
        VkMemoryRequirements actual;
        vkGetImageMemoryRequirements(dev, image, &actual);
        bool equal = pre.memoryRequirements.size == actual.size &&
            pre.memoryRequirements.alignment == actual.alignment &&
            pre.memoryRequirements.memoryTypeBits == actual.memoryTypeBits &&
            khr.memoryRequirements.size == actual.size &&
            khr.memoryRequirements.alignment == actual.alignment &&
            khr.memoryRequirements.memoryTypeBits == actual.memoryTypeBits;
        printf("image_requirements=%s format=%u size=%u mips=%u variant=%u pre=%llu khr=%llu actual=%llu pre_align=%llu actual_align=%llu pre_types=0x%x actual_types=0x%x\n",
            equal ? "PASS" : "FAIL", formats[f], sizes[s], mip, variant,
            (unsigned long long)pre.memoryRequirements.size,
            (unsigned long long)khr.memoryRequirements.size, (unsigned long long)actual.size,
            (unsigned long long)pre.memoryRequirements.alignment, (unsigned long long)actual.alignment,
            pre.memoryRequirements.memoryTypeBits, actual.memoryTypeBits);
        wrong += !equal; ++count;
        destroy(dev, image, NULL);
    }
    printf("image_requirements_summary=%s count=%u wrong=%u gpu_submit=0 game_tested=0\n",
        wrong ? "FAIL" : "PASS", count, wrong);
    return wrong ? 1 : 0;
}
