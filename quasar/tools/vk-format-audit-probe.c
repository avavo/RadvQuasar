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
    probe_api_version = VK_API_VERSION_1_3;
    VkPhysicalDeviceSamplerYcbcrConversionFeatures ycbcr = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SAMPLER_YCBCR_CONVERSION_FEATURES,
        .samplerYcbcrConversion = VK_TRUE};
    probe_device_features = &ycbcr;
    init_vulkan(argv[1]);
    PFN_vkGetPhysicalDeviceFormatProperties2 properties2 = (PFN_vkGetPhysicalDeviceFormatProperties2)
        gipa(inst, "vkGetPhysicalDeviceFormatProperties2");
    PFN_vkGetPhysicalDeviceImageFormatProperties2 image2 = (PFN_vkGetPhysicalDeviceImageFormatProperties2)
        gipa(inst, "vkGetPhysicalDeviceImageFormatProperties2");
    PFN_vkDestroyImage destroy = (PFN_vkDestroyImage)vkGetDeviceProcAddr(dev, "vkDestroyImage");
    const VkFormat formats[] = {
        VK_FORMAT_R8G8B8_UNORM, VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_A2B10G10R10_UNORM_PACK32,
        VK_FORMAT_R16G16B16A16_SFLOAT, VK_FORMAT_D32_SFLOAT_S8_UINT,
        VK_FORMAT_BC1_RGB_UNORM_BLOCK, VK_FORMAT_BC4_UNORM_BLOCK, VK_FORMAT_BC7_UNORM_BLOCK,
        VK_FORMAT_ETC2_R8G8B8_UNORM_BLOCK, VK_FORMAT_EAC_R11_UNORM_BLOCK, VK_FORMAT_ASTC_4x4_UNORM_BLOCK,
        VK_FORMAT_R10X6_UNORM_PACK16, VK_FORMAT_R12X4_UNORM_PACK16,
        VK_FORMAT_G8_B8R8_2PLANE_420_UNORM,
        VK_FORMAT_G10X6_B10X6R10X6_2PLANE_420_UNORM_3PACK16,
        VK_FORMAT_G12X4_B12X4R12X4_2PLANE_420_UNORM_3PACK16,
        VK_FORMAT_PVRTC1_2BPP_UNORM_BLOCK_IMG, VK_FORMAT_PVRTC1_4BPP_UNORM_BLOCK_IMG,
    };
    const VkImageUsageFlags usages[] = {VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_USAGE_STORAGE_BIT,
        VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
        VK_IMAGE_USAGE_TRANSFER_SRC_BIT, VK_IMAGE_USAGE_TRANSFER_DST_BIT,
        VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT};
    const VkFormatFeatureFlags2 requirements[] = {VK_FORMAT_FEATURE_2_SAMPLED_IMAGE_BIT,
        VK_FORMAT_FEATURE_2_STORAGE_IMAGE_BIT, VK_FORMAT_FEATURE_2_COLOR_ATTACHMENT_BIT,
        VK_FORMAT_FEATURE_2_DEPTH_STENCIL_ATTACHMENT_BIT, VK_FORMAT_FEATURE_2_TRANSFER_SRC_BIT,
        VK_FORMAT_FEATURE_2_TRANSFER_DST_BIT, VK_FORMAT_FEATURE_2_SAMPLED_IMAGE_BIT |
        VK_FORMAT_FEATURE_2_TRANSFER_SRC_BIT | VK_FORMAT_FEATURE_2_TRANSFER_DST_BIT};
    unsigned errors = 0, queries = 0, created = 0;
    for (unsigned f = 0; f < ARRAY_LEN(formats); ++f) {
        VkFormatProperties legacy;
        vkGetPhysicalDeviceFormatProperties(phys, formats[f], &legacy);
        VkFormatProperties3 p3 = {.sType = VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_3};
        VkFormatProperties2 p2 = {.sType = VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_2, .pNext = &p3};
        properties2(phys, formats[f], &p2);
        bool consistent = !memcmp(&legacy, &p2.formatProperties, sizeof(legacy)) &&
            legacy.optimalTilingFeatures == (p3.optimalTilingFeatures & 0x7fffffffull) &&
            legacy.linearTilingFeatures == (p3.linearTilingFeatures & 0x7fffffffull) &&
            legacy.bufferFeatures == (p3.bufferFeatures & 0x7fffffffull);
        errors += !consistent;
        printf("FORMAT vk=%u linear=0x%llx optimal=0x%llx buffer=0x%llx consistent=%u\n",
            formats[f], (unsigned long long)p3.linearTilingFeatures,
            (unsigned long long)p3.optimalTilingFeatures, (unsigned long long)p3.bufferFeatures, consistent);
        for (unsigned t = 0; t < 2; ++t) for (unsigned u = 0; u < ARRAY_LEN(usages); ++u) {
            VkPhysicalDeviceImageFormatInfo2 info = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_FORMAT_INFO_2,
                .format = formats[f], .type = VK_IMAGE_TYPE_2D,
                .tiling = t ? VK_IMAGE_TILING_LINEAR : VK_IMAGE_TILING_OPTIMAL, .usage = usages[u]};
            VkImageFormatProperties2 props2 = {.sType = VK_STRUCTURE_TYPE_IMAGE_FORMAT_PROPERTIES_2};
            VkResult result = image2(phys, &info, &props2);
            VkFormatFeatureFlags2 flags = t ? p3.linearTilingFeatures : p3.optimalTilingFeatures;
            bool expected = (flags & requirements[u]) == requirements[u];
            bool correct = expected == (result == VK_SUCCESS);
            if (result == VK_SUCCESS) {
                VkImageCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = info.type,
                    .format = info.format, .extent = {16, 16, 1}, .mipLevels = 1, .arrayLayers = 1,
                    .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = info.tiling, .usage = info.usage};
                VkImage image;
                VkResult creation = vkCreateImage(dev, &ci, NULL, &image);
                correct &= creation == VK_SUCCESS;
                if (creation == VK_SUCCESS) { destroy(dev, image, NULL); ++created; }
            }
            if (result == VK_ERROR_FORMAT_NOT_SUPPORTED) {
                VkImageFormatProperties *p = &props2.imageFormatProperties;
                correct &= !p->maxExtent.width && !p->maxExtent.height && !p->maxExtent.depth &&
                    !p->maxMipLevels && !p->maxArrayLayers && !p->sampleCounts && !p->maxResourceSize;
            }
            ++queries; errors += !correct;
            printf("QUERY vk=%u tiling=%u usage=0x%x result=%d expected=%u check=%s\n",
                formats[f], info.tiling, info.usage, result, expected, correct ? "PASS" : "FAIL");
        }
    }
    printf("format_audit=%s formats=%zu queries=%u created=%u errors=%u gpu_submit=0\n",
        errors ? "FAIL" : "PASS", ARRAY_LEN(formats), queries, created, errors);
    return errors ? 1 : 0;
}
