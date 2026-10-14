/* SPDX-License-Identifier: MIT. Shared-present through Android's loader and an AImageReader surface.
 * Uses an existing AdrenoTools library; never patches or rebuilds the user's Wrapper.
 * The reader validates pixels and BufferQueue operations, not physical display scanout. */
#define VK_USE_PLATFORM_ANDROID_KHR
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#define QUASAR_IMAGE_MEMORY_NO_MAIN
#include "vk-image-memory-probe.c"
#pragma clang diagnostic pop
#include <android/hardware_buffer.h>
#include <android/native_window.h>
#include <media/NdkImageReader.h>
#include <media/NdkImage.h>
#include <time.h>

static uint64_t now_ns(void)
{struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint64_t)t.tv_sec*1000000000ull+t.tv_nsec;}

int main(int argc,char **argv)
{
   if(argc!=3&&argc!=7)return 2;setvbuf(stdout,NULL,_IONBF,0);spv_dir=argv[2];
   const bool custom=argc==7;
   if(custom){
      void *tools=dlopen(argv[3],RTLD_NOW|RTLD_LOCAL);
      void *(*open_vulkan)(int,int,const char*,const char*,const char*,const char*,const char*,void**)=
         tools?dlsym(tools,"adrenotools_open_libvulkan"):NULL;
      if(!open_vulkan){printf("shared_surface_probe=SKIP adrenotools_entry_unavailable=1\n");return 3;}
      probe_loader_override=open_vulkan(RTLD_NOW,1,NULL,argv[4],argv[5],argv[6],NULL,NULL);
      if(!probe_loader_override){printf("FAIL adrenotools_loader=0\n");return 1;}
   }
   const char *instance_exts[]={VK_KHR_SURFACE_EXTENSION_NAME,VK_KHR_ANDROID_SURFACE_EXTENSION_NAME,VK_KHR_GET_SURFACE_CAPABILITIES_2_EXTENSION_NAME};
   const char *device_exts[]={VK_KHR_SWAPCHAIN_EXTENSION_NAME,VK_KHR_SHARED_PRESENTABLE_IMAGE_EXTENSION_NAME};
   probe_instance_extensions=instance_exts;probe_instance_extension_count=ARRAY_LEN(instance_exts);
   probe_device_extensions=device_exts;probe_device_extension_count=2;
   probe_api_version=VK_API_VERSION_1_3;init_vulkan(custom?"system":argv[1]);
   if(custom&&!strstr(props.deviceName,"Quasar")){printf("FAIL unexpected_system_fallback=1\n");return 1;}
#define LOAD_EXTRA(n) n=(PFN_##n)vkGetDeviceProcAddr(dev,#n);if(!n)return 1;
   EXTRA_FUNCS(LOAD_EXTRA)
#undef LOAD_EXTRA
#define IP(type,var,name) type var=(type)gipa(inst,name);if(!var)return 2
#define DP(type,var,name) type var=(type)vkGetDeviceProcAddr(dev,name);if(!var)return 2
   IP(PFN_vkCreateAndroidSurfaceKHR,create_surface,"vkCreateAndroidSurfaceKHR");
   IP(PFN_vkGetPhysicalDeviceSurfaceSupportKHR,surface_support,"vkGetPhysicalDeviceSurfaceSupportKHR");
   IP(PFN_vkGetPhysicalDeviceSurfaceCapabilitiesKHR,surface_caps,"vkGetPhysicalDeviceSurfaceCapabilitiesKHR");
   IP(PFN_vkGetPhysicalDeviceSurfaceCapabilities2KHR,surface_caps2,"vkGetPhysicalDeviceSurfaceCapabilities2KHR");
   IP(PFN_vkGetPhysicalDeviceSurfacePresentModesKHR,surface_modes,"vkGetPhysicalDeviceSurfacePresentModesKHR");
   IP(PFN_vkDestroySurfaceKHR,destroy_surface,"vkDestroySurfaceKHR");
   DP(PFN_vkCreateSwapchainKHR,create_swapchain,"vkCreateSwapchainKHR");
   DP(PFN_vkGetSwapchainImagesKHR,swapchain_images,"vkGetSwapchainImagesKHR");
   DP(PFN_vkAcquireNextImageKHR,acquire,"vkAcquireNextImageKHR");
   DP(PFN_vkQueuePresentKHR,present,"vkQueuePresentKHR");
   DP(PFN_vkGetSwapchainStatusKHR,status,"vkGetSwapchainStatusKHR");
   DP(PFN_vkDestroySwapchainKHR,destroy_swapchain,"vkDestroySwapchainKHR");
#undef IP
#undef DP
   AImageReader *reader=NULL;
   if(AImageReader_newWithUsage(64,64,AIMAGE_FORMAT_RGBA_8888,AHARDWAREBUFFER_USAGE_CPU_READ_OFTEN,3,&reader)!=AMEDIA_OK)return 3;
   ANativeWindow *window=NULL;if(AImageReader_getWindow(reader,&window)!=AMEDIA_OK)return 2;
   VkSurfaceKHR surface;VKC(create_surface(inst,&(VkAndroidSurfaceCreateInfoKHR){.sType=VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR,.window=window},NULL,&surface));
   VkBool32 supported=0;VKC(surface_support(phys,qfam,surface,&supported));if(!supported)return 3;
   uint32_t n=0;VKC(surface_modes(phys,surface,&n,NULL));VkPresentModeKHR *modes=calloc(n,sizeof(*modes));if(!modes)return 2;
   VKC(surface_modes(phys,surface,&n,modes));bool demand=false;
   for(unsigned i=0;i<n;++i){printf("shared_surface_mode=%u\n",modes[i]);demand|=modes[i]==VK_PRESENT_MODE_SHARED_DEMAND_REFRESH_KHR;}
   free(modes);if(!demand){printf("shared_surface_probe=SKIP shared_mode_unavailable=1\n");return 3;}
   VkSurfaceCapabilitiesKHR caps;VKC(surface_caps(phys,surface,&caps));
   VkSharedPresentSurfaceCapabilitiesKHR shared_caps={.sType=VK_STRUCTURE_TYPE_SHARED_PRESENT_SURFACE_CAPABILITIES_KHR};
   VkSurfaceCapabilities2KHR caps2={.sType=VK_STRUCTURE_TYPE_SURFACE_CAPABILITIES_2_KHR,.pNext=&shared_caps};
   VkPhysicalDeviceSurfaceInfo2KHR surface_info={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SURFACE_INFO_2_KHR,.surface=surface};
   VKC(surface_caps2(phys,&surface_info,&caps2));
   if(!(shared_caps.sharedPresentSupportedUsageFlags&VK_IMAGE_USAGE_TRANSFER_DST_BIT))return 3;
   VkSwapchainCreateInfoKHR ci={.sType=VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,.surface=surface,.minImageCount=1,
      .imageFormat=VK_FORMAT_R8G8B8A8_UNORM,.imageColorSpace=VK_COLOR_SPACE_SRGB_NONLINEAR_KHR,.imageExtent={64,64},
      .imageArrayLayers=1,.imageUsage=VK_IMAGE_USAGE_TRANSFER_DST_BIT,.imageSharingMode=VK_SHARING_MODE_EXCLUSIVE,
      .preTransform=caps.currentTransform,.compositeAlpha=VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
      .presentMode=VK_PRESENT_MODE_SHARED_DEMAND_REFRESH_KHR,.clipped=VK_TRUE};
   if(!caps.supportedCompositeAlpha)return 3;
   ci.compositeAlpha=(VkCompositeAlphaFlagBitsKHR)(caps.supportedCompositeAlpha&(~caps.supportedCompositeAlpha+1u));
   VkSwapchainKHR swapchain;VKC(create_swapchain(dev,&ci,NULL,&swapchain));
   n=1;VkImage image;VKC(swapchain_images(dev,swapchain,&n,&image));if(n!=1)return 1;
   VkFence fence;VKC(vkCreateFence(dev,&(VkFenceCreateInfo){.sType=VK_STRUCTURE_TYPE_FENCE_CREATE_INFO},NULL,&fence));
   uint32_t index=UINT32_MAX;VKC(acquire(dev,swapchain,10000000000ull,VK_NULL_HANDLE,fence,&index));if(index!=0)return 1;
   VKC(vkWaitForFences(dev,1,&fence,VK_TRUE,10000000000ull));vkDestroyFence(dev,fence,NULL);
   unsigned wrong=0;
   for(unsigned frame=0;frame<12;++frame){
      VkCommandBuffer cb=cb_begin();
      VkImageMemoryBarrier barrier_info={.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
         .srcAccessMask=frame?VK_ACCESS_MEMORY_READ_BIT:0,.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,
         .oldLayout=frame?VK_IMAGE_LAYOUT_SHARED_PRESENT_KHR:VK_IMAGE_LAYOUT_UNDEFINED,.newLayout=VK_IMAGE_LAYOUT_SHARED_PRESENT_KHR,
         .srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,
         .image=image,.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}};
      vkCmdPipelineBarrier(cb,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,0,0,NULL,0,NULL,1,&barrier_info);
      VkClearColorValue color={.float32={frame%3==0,frame%3==1,frame%3==2,1}};
      vkCmdClearColorImage(cb,image,VK_IMAGE_LAYOUT_SHARED_PRESENT_KHR,&color,1,&barrier_info.subresourceRange);
      barrier_info.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;barrier_info.dstAccessMask=VK_ACCESS_MEMORY_READ_BIT;
      barrier_info.oldLayout=VK_IMAGE_LAYOUT_SHARED_PRESENT_KHR;
      vkCmdPipelineBarrier(cb,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,0,0,NULL,0,NULL,1,&barrier_info);
      finish(cb); /* Host wait isolates shared ownership from incomplete producer rendering. */
      VkPresentInfoKHR pi={.sType=VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,.swapchainCount=1,.pSwapchains=&swapchain,.pImageIndices=&index};
      VKC(present(queue,&pi));VKC(status(dev,swapchain));
      AImage *received=NULL;uint64_t deadline=now_ns()+3000000000ull;media_status_t mr;
      do{mr=AImageReader_acquireLatestImage(reader,&received);
         if(mr!=AMEDIA_OK)nanosleep(&(struct timespec){.tv_nsec=2000000},NULL);
      }while(mr!=AMEDIA_OK&&now_ns()<deadline);
      if(mr!=AMEDIA_OK||!received){printf("FAIL image_reader_result=%d frame=%u\n",mr,frame);return 1;}
      uint8_t *pixels=NULL;int length=0,stride=0,pixel_stride=0;
      if(AImage_getPlaneData(received,0,&pixels,&length)!=AMEDIA_OK||AImage_getPlaneRowStride(received,0,&stride)!=AMEDIA_OK||
         AImage_getPlanePixelStride(received,0,&pixel_stride)!=AMEDIA_OK||pixel_stride<4||stride<64*pixel_stride||length<63*stride+64*pixel_stride)return 2;
      for(unsigned y=0;y<64;++y)for(unsigned x=0;x<64;++x)for(unsigned c=0;c<4;++c)
         wrong+=pixels[y*stride+x*pixel_stride+c]!=(c==3||c==frame%3?255:0);
      AImage_delete(received);printf("shared_surface_frame=%u wrong=%u\n",frame,wrong);if(wrong)return 1;
   }
   destroy_swapchain(dev,swapchain,NULL);destroy_surface(inst,surface,NULL);AImageReader_delete(reader);vkDestroyDevice(dev,NULL);
   printf("shared_surface_probe=PASS frames=12 physical_scanout_tested=0\n");return 0;
}
