/* Dump core Vulkan 1.1-1.4 feature booleans and subgroup/float-control properties, one per line,
 * so two drivers can be diffed (vkd3d-proton picks shader paths from these).
 *   vk-features-dump <icd.so|system> */
#define main quasar_scenes_main
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#pragma clang diagnostic ignored "-Wunused-but-set-variable"
#pragma clang diagnostic ignored "-Wunused-function"
#include "vk-scenes.c"
#pragma clang diagnostic pop
#undef main

static void dump_bools(const char *tag, const void *s, size_t size)
{
    /* Feature structs: sType, pNext, then VkBool32 fields. */
    const VkBool32 *b = (const VkBool32 *)((const char *)s + sizeof(VkStructureType) + sizeof(void *) +
                                           (sizeof(void *) == 8 ? 4 : 0));
    const size_t n = (size - ((const char *)b - (const char *)s)) / sizeof(VkBool32);
    for (size_t i = 0; i < n; i++)
        printf("%s[%zu]=%u\n", tag, i, b[i]);
}

int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    setvbuf(stdout, NULL, _IONBF, 0);
    probe_api_version = VK_API_VERSION_1_3;
    init_vulkan(argv[1]);
    PFN_vkGetPhysicalDeviceFeatures2 gf2 = (PFN_vkGetPhysicalDeviceFeatures2)gipa(inst, "vkGetPhysicalDeviceFeatures2");
    PFN_vkGetPhysicalDeviceProperties2 gp2 = (PFN_vkGetPhysicalDeviceProperties2)gipa(inst, "vkGetPhysicalDeviceProperties2");
    VkPhysicalDeviceVulkan14Features f14 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_4_FEATURES};
    VkPhysicalDeviceVulkan13Features f13 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, .pNext = &f14};
    VkPhysicalDeviceVulkan12Features f12 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, .pNext = &f13};
    VkPhysicalDeviceVulkan11Features f11 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES, .pNext = &f12};
    VkPhysicalDeviceFeatures2 f = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &f11};
    gf2(phys, &f);
    const VkBool32 *core = (const VkBool32 *)&f.features;
    for (size_t i = 0; i < sizeof(f.features) / sizeof(VkBool32); i++) printf("core[%zu]=%u\n", i, core[i]);
    dump_bools("v11", &f11, sizeof(f11));
    dump_bools("v12", &f12, sizeof(f12));
    dump_bools("v13", &f13, sizeof(f13));
    dump_bools("v14", &f14, sizeof(f14));
    VkPhysicalDeviceVulkan13Properties p13 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_PROPERTIES};
    VkPhysicalDeviceVulkan12Properties p12 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_PROPERTIES, .pNext = &p13};
    VkPhysicalDeviceVulkan11Properties p11 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_PROPERTIES, .pNext = &p12};
    VkPhysicalDeviceProperties2 p = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &p11};
    gp2(phys, &p);
    printf("subgroupSize=%u stages=0x%x ops=0x%x quadAllStages=%u\n", p11.subgroupSize, p11.subgroupSupportedStages,
           p11.subgroupSupportedOperations, p11.subgroupQuadOperationsInAllStages);
    printf("minSubgroup=%u maxSubgroup=%u requiredStages=0x%x\n", p13.minSubgroupSize, p13.maxSubgroupSize,
           p13.requiredSubgroupSizeStages);
    printf("denormBehavior=%u roundingMode=%u f16denorm=%u f32denorm=%u f16rte=%u f32rte=%u f16rtz=%u f32rtz=%u "
           "f16ftz=%u f32ftz=%u f16sz=%u f32sz=%u\n",
           p12.denormBehaviorIndependence, p12.roundingModeIndependence, p12.shaderDenormPreserveFloat16,
           p12.shaderDenormPreserveFloat32, p12.shaderRoundingModeRTEFloat16, p12.shaderRoundingModeRTEFloat32,
           p12.shaderRoundingModeRTZFloat16, p12.shaderRoundingModeRTZFloat32, p12.shaderDenormFlushToZeroFloat16,
           p12.shaderDenormFlushToZeroFloat32, p12.shaderSignedZeroInfNanPreserveFloat16,
           p12.shaderSignedZeroInfNanPreserveFloat32);
    printf("maxPerStageSamplers=%u maxDescriptorSetSampledImages=%u maxPushConstants=%u\n",
           p.properties.limits.maxPerStageDescriptorSamplers, p.properties.limits.maxDescriptorSetSampledImages,
           p.properties.limits.maxPushConstantsSize);
    return 0;
}
