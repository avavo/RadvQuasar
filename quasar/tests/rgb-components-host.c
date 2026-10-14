#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#undef NDEBUG
#include <assert.h>
#include "vulkan/vulkan_core.h"
#define AC_XCLIPSE_940 940
struct radv_physical_device {struct {int xclipse_model;} info;bool xclipse_rgb8,xclipse_pvrtc1;};
struct vk_image {VkImageTiling tiling;VkFormat format;};
static unsigned vk_format_get_blocksize(VkFormat f){
   if(f>=VK_FORMAT_R8G8B8_UNORM&&f<=VK_FORMAT_B8G8R8_SRGB)return 3;
   if(f>=VK_FORMAT_R16G16B16_UNORM&&f<=VK_FORMAT_R16G16B16_SFLOAT)return 6;
   if(f>=VK_FORMAT_R32G32B32_UINT&&f<=VK_FORMAT_R32G32B32_SFLOAT)return 12;
   return 0;
}
static bool vk_format_is_96bit(VkFormat f){return vk_format_get_blocksize(f)==12;}
static bool vk_format_is_int(VkFormat f){return f==VK_FORMAT_R8G8B8_UINT||f==VK_FORMAT_R8G8B8_SINT||
   f==VK_FORMAT_B8G8R8_UINT||f==VK_FORMAT_B8G8R8_SINT||f==VK_FORMAT_R16G16B16_UINT||f==VK_FORMAT_R16G16B16_SINT||
   f==VK_FORMAT_R32G32B32_UINT||f==VK_FORMAT_R32G32B32_SINT;}
static bool radv_xclipse940_no_linear_filter(struct radv_physical_device *p,VkFormat f){(void)p;
   return f==VK_FORMAT_R16G16B16_UNORM||f==VK_FORMAT_R16G16B16_SNORM||f==VK_FORMAT_R32G32B32_SFLOAT;}
static bool radv_host_image_copy_enabled(struct radv_physical_device *p){(void)p;return true;}
static void radv_physical_device_get_native_format_properties(struct radv_physical_device *p,VkFormat f,VkFormatProperties3 *o){
   (void)p;(void)f;o->linearTilingFeatures=0xc001;o->optimalTilingFeatures=0;o->bufferFeatures=0x20000058;}
#include "tested_rgb_components.inc"
int main(void){
   const VkFormat formats[]={VK_FORMAT_R8G8B8_UNORM,VK_FORMAT_R8G8B8_SNORM,VK_FORMAT_R8G8B8_UINT,
      VK_FORMAT_R8G8B8_SINT,VK_FORMAT_R8G8B8_SRGB,VK_FORMAT_B8G8R8_UNORM,VK_FORMAT_B8G8R8_SNORM,
      VK_FORMAT_B8G8R8_UINT,VK_FORMAT_B8G8R8_SINT,VK_FORMAT_B8G8R8_SRGB,
      VK_FORMAT_R16G16B16_UNORM,VK_FORMAT_R16G16B16_SNORM,VK_FORMAT_R16G16B16_UINT,VK_FORMAT_R16G16B16_SINT,
      VK_FORMAT_R16G16B16_SFLOAT,VK_FORMAT_R32G32B32_UINT,VK_FORMAT_R32G32B32_SINT,VK_FORMAT_R32G32B32_SFLOAT};
   struct radv_physical_device p={.info={940},.xclipse_rgb8=true,.xclipse_pvrtc1=true};unsigned cases=0;
   for(unsigned i=0;i<sizeof(formats)/sizeof(formats[0]);++i){
      VkFormat f=formats[i],component=radv_xclipse_rgb_component_format(f);unsigned width=i<10?1:i<15?2:4;
      assert(component==(width==1?VK_FORMAT_R8_UINT:width==2?VK_FORMAT_R16_UINT:VK_FORMAT_R32_UINT));
      assert(radv_xclipse_rgb_component_bytes(f)==width);
      struct vk_image image={VK_IMAGE_TILING_OPTIMAL,f};assert(radv_xclipse_rgb_image(&p,&image));
      image.tiling=VK_IMAGE_TILING_LINEAR;assert(!radv_xclipse_rgb_image(&p,&image));
      VkFormatProperties3 props={0};radv_physical_device_get_format_properties(&p,f,&props);
      assert(props.bufferFeatures==0x20000058&&props.linearTilingFeatures==(width==4?0xc001u:0));
      assert(!(props.optimalTilingFeatures&VK_FORMAT_FEATURE_2_STORAGE_IMAGE_BIT));
      assert(!(props.optimalTilingFeatures&VK_FORMAT_FEATURE_2_COLOR_ATTACHMENT_BIT));
      assert(!!(props.optimalTilingFeatures&VK_FORMAT_FEATURE_2_SAMPLED_IMAGE_FILTER_LINEAR_BIT)==
         (!vk_format_is_int(f)&&!radv_xclipse940_no_linear_filter(&p,f)));
      ++cases;
   }
   const VkFormat reject[]={VK_FORMAT_R8G8B8_USCALED,VK_FORMAT_R16G16B16_SSCALED,VK_FORMAT_R64G64B64_SFLOAT};
   for(unsigned i=0;i<3;++i){assert(radv_xclipse_rgb8_backing_format(reject[i])==VK_FORMAT_UNDEFINED);++cases;}
   for(unsigned i=0;i<8;++i){
      VkFormat f=(VkFormat)(VK_FORMAT_PVRTC1_2BPP_UNORM_BLOCK_IMG+i);bool supported=i%4<2;
      assert(radv_xclipse_pvrtc1_format(&p,f)==supported);++cases;
   }
   printf("rgb_component_formats=PASS cases=%u gpu_tested=0\n",cases);return 0;
}
