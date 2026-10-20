#define main quasar_scenes_main
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#pragma clang diagnostic ignored "-Wunused-but-set-variable"
#include "vk-scenes.c"
#pragma clang diagnostic pop
#undef main
int main(int argc, char **argv)
{
   if (argc != 2) return 2;
   probe_api_version = VK_API_VERSION_1_3;
   init_vulkan(argv[1]);
   PFN_vkGetPhysicalDeviceFeatures2 query = (PFN_vkGetPhysicalDeviceFeatures2)gipa(inst,"vkGetPhysicalDeviceFeatures2");
   if (!query) return 2;
   VkPhysicalDeviceVulkan13Features hdr = {.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
   VkPhysicalDeviceFeatures2 features = {.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,.pNext=&hdr};
   query(phys,&features);
   printf("astc_hdr_query ldr=%u hdr=%u device=%s\n",features.features.textureCompressionASTC_LDR,hdr.textureCompressionASTC_HDR,props.deviceName);
   const VkFormat formats[] = {VK_FORMAT_ASTC_4x4_UNORM_BLOCK,VK_FORMAT_ASTC_4x4_SFLOAT_BLOCK,
      VK_FORMAT_ASTC_8x8_UNORM_BLOCK,VK_FORMAT_ASTC_8x8_SFLOAT_BLOCK,VK_FORMAT_R16G16B16A16_SFLOAT};
   for (unsigned i=0;i<ARRAY_LEN(formats);i++) {
      VkFormatProperties fp;vkGetPhysicalDeviceFormatProperties(phys,formats[i],&fp);
      printf("astc_hdr_format format=%u sampled=%u linear_filter=%u transfer_dst=%u optimal=0x%x\n",formats[i],
         !!(fp.optimalTilingFeatures&VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT),
         !!(fp.optimalTilingFeatures&VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT),
         !!(fp.optimalTilingFeatures&VK_FORMAT_FEATURE_TRANSFER_DST_BIT),fp.optimalTilingFeatures);
   }
   puts("astc_hdr_query=PASS no_submit=1");return 0;
}
