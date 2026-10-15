/* SPDX-License-Identifier: MIT. Exercise presentation through Android's loader
 * with a real BufferQueue consumer and verify every delivered frame. */
#define VK_USE_PLATFORM_ANDROID_KHR
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#define QUASAR_IMAGE_MEMORY_NO_MAIN
#include "vk-image-memory-probe.c"
#pragma clang diagnostic pop
#include <android/hardware_buffer.h>
#include <media/NdkImageReader.h>
#include <media/NdkImage.h>
#include <time.h>

static uint64_t clock_ns(void)
{ struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return (uint64_t)t.tv_sec*1000000000ull+t.tv_nsec; }

int main(int argc,char **argv)
{
   if(argc!=6)return 2;
   setvbuf(stdout,NULL,_IONBF,0); spv_dir=argv[2];
   const unsigned test_width=(unsigned)atoi(argv[4]),test_height=(unsigned)atoi(argv[5]);
   if(!test_width||!test_height||test_width>4096||test_height>4096)return 2;
   bool old_wait=!strcmp(argv[3],"wait1"), new_wait=!strcmp(argv[3],"wait2"),
        compression=!strcmp(argv[3],"compression"), maintenance=!strcmp(argv[3],"maintenance"),
        latest=!strcmp(argv[3],"latest"), timing=!strcmp(argv[3],"timing"), caps_only=!strcmp(argv[3],"caps");
   if(!old_wait&&!new_wait&&!compression&&!maintenance&&!latest&&!timing&&!caps_only)return 2;
   if(strcmp(argv[1],"system")) {
      const char *hooks=getenv("ADRENOTOOLS_HOOKS_PATH"); if(!hooks)return 2;
      void *tools=dlopen("/data/user/0/com.winlator.vanilla/files/imagefs/usr/lib/libadrenotools.so",RTLD_NOW|RTLD_LOCAL);
      void *(*open_vulkan)(int,int,const char*,const char*,const char*,const char*,const char*,void**)=
         tools?dlsym(tools,"adrenotools_open_libvulkan"):NULL;
      if(!open_vulkan)return 1;
      char *directory=strdup(argv[1]), *slash=strrchr(directory,'/'); if(!slash)return 2;
      char *name=strdup(slash+1); slash[1]=0;
      probe_loader_override=open_vulkan(RTLD_NOW,1,NULL,hooks,directory,name,NULL,NULL);
      free(name); free(directory); if(!probe_loader_override)return 1;
   }
   const char *instance_exts[]={VK_KHR_SURFACE_EXTENSION_NAME,VK_KHR_ANDROID_SURFACE_EXTENSION_NAME,VK_KHR_GET_SURFACE_CAPABILITIES_2_EXTENSION_NAME};
   const char *device_exts[8]={VK_KHR_SWAPCHAIN_EXTENSION_NAME}; unsigned ext_count=1;
   VkPhysicalDevicePresentIdFeaturesKHR id1={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_ID_FEATURES_KHR,.presentId=VK_TRUE};
   VkPhysicalDevicePresentWaitFeaturesKHR wait1={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_WAIT_FEATURES_KHR,.presentWait=VK_TRUE,.pNext=&id1};
   VkPhysicalDevicePresentId2FeaturesKHR id2={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_ID_2_FEATURES_KHR,.presentId2=VK_TRUE};
   VkPhysicalDevicePresentWait2FeaturesKHR wait2={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_WAIT_2_FEATURES_KHR,.presentWait2=VK_TRUE,.pNext=&id2};
   VkPhysicalDeviceImageCompressionControlSwapchainFeaturesEXT comp={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_COMPRESSION_CONTROL_SWAPCHAIN_FEATURES_EXT,.imageCompressionControlSwapchain=VK_TRUE};
   VkPhysicalDeviceSwapchainMaintenance1FeaturesKHR maint={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SWAPCHAIN_MAINTENANCE_1_FEATURES_KHR,.swapchainMaintenance1=VK_TRUE};
   VkPhysicalDevicePresentModeFifoLatestReadyFeaturesKHR fifo={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_MODE_FIFO_LATEST_READY_FEATURES_KHR,.presentModeFifoLatestReady=VK_TRUE};
   VkPhysicalDevicePresentTimingFeaturesEXT time_feature={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_TIMING_FEATURES_EXT,.presentTiming=VK_TRUE,.pNext=&id2};
   if(old_wait){ device_exts[ext_count++]=VK_KHR_PRESENT_ID_EXTENSION_NAME; device_exts[ext_count++]=VK_KHR_PRESENT_WAIT_EXTENSION_NAME; probe_device_features=&wait1; }
   if(new_wait){ device_exts[ext_count++]=VK_KHR_PRESENT_ID_2_EXTENSION_NAME; device_exts[ext_count++]=VK_KHR_PRESENT_WAIT_2_EXTENSION_NAME; probe_device_features=&wait2; }
   if(compression){ device_exts[ext_count++]=VK_EXT_IMAGE_COMPRESSION_CONTROL_SWAPCHAIN_EXTENSION_NAME; probe_device_features=&comp; }
   if(maintenance){ device_exts[ext_count++]=VK_KHR_SWAPCHAIN_MAINTENANCE_1_EXTENSION_NAME; probe_device_features=&maint; }
   if(latest){ device_exts[ext_count++]=VK_EXT_PRESENT_MODE_FIFO_LATEST_READY_EXTENSION_NAME; probe_device_features=&fifo; }
   if(timing){ device_exts[ext_count++]=VK_EXT_PRESENT_TIMING_EXTENSION_NAME; device_exts[ext_count++]=VK_KHR_PRESENT_ID_2_EXTENSION_NAME; device_exts[ext_count++]=VK_KHR_CALIBRATED_TIMESTAMPS_EXTENSION_NAME; probe_device_features=&time_feature; }
   probe_instance_extensions=instance_exts; probe_instance_extension_count=ARRAY_LEN(instance_exts);
   probe_device_extensions=device_exts; probe_device_extension_count=ext_count;
   probe_api_version=VK_API_VERSION_1_3; init_vulkan("system");
   if(strcmp(argv[1],"system")&&!strstr(props.deviceName,"Quasar"))return 1;
#define IP(type,var,name) type var=(type)gipa(inst,name);if(!var){printf("FAIL missing %s\n",name);return 1;}
#define DP(type,var,name) type var=(type)vkGetDeviceProcAddr(dev,name);if(!var){printf("FAIL missing %s\n",name);return 1;}
   IP(PFN_vkCreateAndroidSurfaceKHR,create_surface,"vkCreateAndroidSurfaceKHR");
   IP(PFN_vkGetPhysicalDeviceSurfaceCapabilitiesKHR,surface_caps,"vkGetPhysicalDeviceSurfaceCapabilitiesKHR");
   IP(PFN_vkGetPhysicalDeviceSurfaceCapabilities2KHR,surface_caps2,"vkGetPhysicalDeviceSurfaceCapabilities2KHR");
   IP(PFN_vkGetPhysicalDeviceSurfacePresentModesKHR,surface_modes,"vkGetPhysicalDeviceSurfacePresentModesKHR");
   IP(PFN_vkDestroySurfaceKHR,destroy_surface,"vkDestroySurfaceKHR");
   DP(PFN_vkCreateSwapchainKHR,create_swapchain,"vkCreateSwapchainKHR");
   DP(PFN_vkGetSwapchainImagesKHR,get_images,"vkGetSwapchainImagesKHR");
   DP(PFN_vkAcquireNextImageKHR,acquire,"vkAcquireNextImageKHR");
   DP(PFN_vkQueuePresentKHR,present,"vkQueuePresentKHR");
   DP(PFN_vkDestroySwapchainKHR,destroy_swapchain,"vkDestroySwapchainKHR");
   PFN_vkWaitForPresentKHR wait_old=(PFN_vkWaitForPresentKHR)vkGetDeviceProcAddr(dev,"vkWaitForPresentKHR");
   PFN_vkWaitForPresent2KHR wait_new=(PFN_vkWaitForPresent2KHR)vkGetDeviceProcAddr(dev,"vkWaitForPresent2KHR");
   PFN_vkReleaseSwapchainImagesKHR release=(PFN_vkReleaseSwapchainImagesKHR)vkGetDeviceProcAddr(dev,"vkReleaseSwapchainImagesKHR");
   PFN_vkSetSwapchainPresentTimingQueueSizeEXT timing_queue=(PFN_vkSetSwapchainPresentTimingQueueSizeEXT)vkGetDeviceProcAddr(dev,"vkSetSwapchainPresentTimingQueueSizeEXT");
   PFN_vkGetSwapchainTimingPropertiesEXT timing_properties=(PFN_vkGetSwapchainTimingPropertiesEXT)vkGetDeviceProcAddr(dev,"vkGetSwapchainTimingPropertiesEXT");
   PFN_vkGetSwapchainTimeDomainPropertiesEXT timing_domains=(PFN_vkGetSwapchainTimeDomainPropertiesEXT)vkGetDeviceProcAddr(dev,"vkGetSwapchainTimeDomainPropertiesEXT");
   PFN_vkGetPastPresentationTimingEXT past_timing=(PFN_vkGetPastPresentationTimingEXT)vkGetDeviceProcAddr(dev,"vkGetPastPresentationTimingEXT");
#define LOAD_EXTRA(n) n=(PFN_##n)vkGetDeviceProcAddr(dev,#n);if(!n)return 1;
   EXTRA_FUNCS(LOAD_EXTRA)
   AImageReader *reader=NULL;
   if(AImageReader_newWithUsage(test_width,test_height,AIMAGE_FORMAT_RGBA_8888,AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE|AHARDWAREBUFFER_USAGE_GPU_FRAMEBUFFER,4,&reader)!=AMEDIA_OK)return 1;
   ANativeWindow *window=NULL;if(AImageReader_getWindow(reader,&window)!=AMEDIA_OK)return 1;
   VkSurfaceKHR surface; VKC(create_surface(inst,&(VkAndroidSurfaceCreateInfoKHR){.sType=VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR,.window=window},NULL,&surface));
   VkSurfaceCapabilitiesKHR caps;VKC(surface_caps(phys,surface,&caps));
   VkSurfaceCapabilitiesPresentWait2KHR wait_caps={.sType=VK_STRUCTURE_TYPE_SURFACE_CAPABILITIES_PRESENT_WAIT_2_KHR};
   VkPresentTimingSurfaceCapabilitiesEXT timing_caps={.sType=VK_STRUCTURE_TYPE_PRESENT_TIMING_SURFACE_CAPABILITIES_EXT,.pNext=&wait_caps};
   VkSurfaceCapabilities2KHR caps2={.sType=VK_STRUCTURE_TYPE_SURFACE_CAPABILITIES_2_KHR,.pNext=&timing_caps};
   VkPhysicalDeviceSurfaceInfo2KHR si={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SURFACE_INFO_2_KHR,.surface=surface};
   VKC(surface_caps2(phys,&si,&caps2));
   printf("native_surface wait2=%u timing=%u timing_stages=0x%x\n",wait_caps.presentWait2Supported,timing_caps.presentTimingSupported,timing_caps.presentStageQueries);
   uint32_t mode_count=0;VKC(surface_modes(phys,surface,&mode_count,NULL));VkPresentModeKHR modes[32];if(mode_count>32)return 1;
   VKC(surface_modes(phys,surface,&mode_count,modes));bool found_latest=false;
   for(unsigned i=0;i<mode_count;i++){printf("native_present_mode=%u\n",modes[i]);found_latest|=modes[i]==VK_PRESENT_MODE_FIFO_LATEST_READY_KHR;}
   if(caps_only){destroy_surface(inst,surface,NULL);AImageReader_delete(reader);vkDestroyDevice(dev,NULL);puts("present_caps=PASS");return 0;}
   if((new_wait&&!wait_caps.presentWait2Supported)||(latest&&!found_latest)){puts("surface_feature_unavailable=1");return 3;}
   if((old_wait&&!wait_old)||(new_wait&&!wait_new)||(maintenance&&!release))return 1;
   if(timing&&(!timing_queue||!timing_properties||!timing_domains||!past_timing||!timing_caps.presentTimingSupported))return 1;
   VkImageCompressionControlEXT cc={.sType=VK_STRUCTURE_TYPE_IMAGE_COMPRESSION_CONTROL_EXT,.flags=VK_IMAGE_COMPRESSION_DISABLED_EXT};
   VkSwapchainCreateInfoKHR ci={.sType=VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,.pNext=compression?&cc:NULL,
      .flags=new_wait?VK_SWAPCHAIN_CREATE_PRESENT_ID_2_BIT_KHR|VK_SWAPCHAIN_CREATE_PRESENT_WAIT_2_BIT_KHR:timing?VK_SWAPCHAIN_CREATE_PRESENT_ID_2_BIT_KHR|VK_SWAPCHAIN_CREATE_PRESENT_TIMING_BIT_EXT:0,
      .surface=surface,.minImageCount=caps.minImageCount,.imageFormat=VK_FORMAT_R8G8B8A8_SRGB,
      .imageColorSpace=VK_COLOR_SPACE_SRGB_NONLINEAR_KHR,.imageExtent={test_width,test_height},.imageArrayLayers=1,
      .imageUsage=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT,.imageSharingMode=VK_SHARING_MODE_EXCLUSIVE,
      .preTransform=caps.currentTransform,.compositeAlpha=VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
      .presentMode=latest?VK_PRESENT_MODE_FIFO_LATEST_READY_KHR:VK_PRESENT_MODE_FIFO_KHR,.clipped=VK_TRUE};
   PFN_vkGetPhysicalDeviceImageFormatProperties2 image_props=(PFN_vkGetPhysicalDeviceImageFormatProperties2)gipa(inst,"vkGetPhysicalDeviceImageFormatProperties2");
   for(unsigned protected_image=0;protected_image<2;++protected_image){
      VkAndroidHardwareBufferUsageANDROID ahb={.sType=VK_STRUCTURE_TYPE_ANDROID_HARDWARE_BUFFER_USAGE_ANDROID};
      VkImageFormatProperties2 fp={.sType=VK_STRUCTURE_TYPE_IMAGE_FORMAT_PROPERTIES_2,.pNext=&ahb};
      VkPhysicalDeviceImageFormatInfo2 fi={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_FORMAT_INFO_2,.format=ci.imageFormat,.type=VK_IMAGE_TYPE_2D,.tiling=VK_IMAGE_TILING_OPTIMAL,.usage=ci.imageUsage,.flags=protected_image?VK_IMAGE_CREATE_PROTECTED_BIT:0};
      VKC(image_props(phys,&fi,&fp));
      printf("ahb_query protected=%u usage=0x%llx cpu_bits=0x%llx\n",protected_image,(unsigned long long)ahb.androidHardwareBufferUsage,(unsigned long long)(ahb.androidHardwareBufferUsage&0xff));
      if(protected_image&&(ahb.androidHardwareBufferUsage&0xff))return 1;
   }
   VkSwapchainKHR chain;VKC(create_swapchain(dev,&ci,NULL,&chain));
   uint32_t image_count=0;VKC(get_images(dev,chain,&image_count,NULL));if(!image_count||image_count>16)return 1;
   VkImage images[16];VKC(get_images(dev,chain,&image_count,images));
   VkImageView views[16];VkFramebuffer framebuffers[16];
   VkAttachmentDescription attachment={.format=ci.imageFormat,.samples=VK_SAMPLE_COUNT_1_BIT,.loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR,.storeOp=VK_ATTACHMENT_STORE_OP_STORE,.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE,.stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE,.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED,.finalLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
   VkAttachmentReference ref={0,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
   VkSubpassDescription subpass={.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS,.colorAttachmentCount=1,.pColorAttachments=&ref};
   VkRenderPass renderpass;VKC(vkCreateRenderPass(dev,&(VkRenderPassCreateInfo){.sType=VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,.attachmentCount=1,.pAttachments=&attachment,.subpassCount=1,.pSubpasses=&subpass},NULL,&renderpass));
   for(unsigned i=0;i<image_count;++i){
      VKC(vkCreateImageView(dev,&(VkImageViewCreateInfo){.sType=VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,.image=images[i],.viewType=VK_IMAGE_VIEW_TYPE_2D,.format=ci.imageFormat,.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}},NULL,&views[i]));
      VKC(vkCreateFramebuffer(dev,&(VkFramebufferCreateInfo){.sType=VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,.renderPass=renderpass,.attachmentCount=1,.pAttachments=&views[i],.width=test_width,.height=test_height,.layers=1},NULL,&framebuffers[i]));
   }
   Buf rb=buf_new(test_width*test_height*4,0);unsigned wrong=0;
   for(unsigned frame=0;frame<8;++frame){
      VkFence ready;VKC(vkCreateFence(dev,&(VkFenceCreateInfo){.sType=VK_STRUCTURE_TYPE_FENCE_CREATE_INFO},NULL,&ready));
      uint32_t index;VKC(acquire(dev,chain,10000000000ull,VK_NULL_HANDLE,ready,&index));VKC(vkWaitForFences(dev,1,&ready,VK_TRUE,10000000000ull));vkDestroyFence(dev,ready,NULL);
      VkCommandBuffer cb=cb_begin();VkClearValue clear={.color={.float32={frame%3==0,frame%3==1,frame%3==2,1}}};
      VkRenderPassBeginInfo begin={.sType=VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,.renderPass=renderpass,.framebuffer=framebuffers[index],.renderArea={{0,0},{test_width,test_height}},.clearValueCount=1,.pClearValues=&clear};
      vkCmdBeginRenderPass(cb,&begin,VK_SUBPASS_CONTENTS_INLINE);vkCmdEndRenderPass(cb);
      VkImageMemoryBarrier barrier={.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT,.oldLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,.newLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.image=images[index],.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}};
      vkCmdPipelineBarrier(cb,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,NULL,0,NULL,1,&barrier);
      VkBufferImageCopy region={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={test_width,test_height,1}};vkCmdCopyImageToBuffer(cb,images[index],VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,rb.buf,1,&region);
      barrier.srcAccessMask=VK_ACCESS_TRANSFER_READ_BIT;barrier.dstAccessMask=0;barrier.oldLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;barrier.newLayout=VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
      vkCmdPipelineBarrier(cb,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,0,0,NULL,0,NULL,1,&barrier);
      VkMemoryBarrier host={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,.dstAccessMask=VK_ACCESS_HOST_READ_BIT};vkCmdPipelineBarrier(cb,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,1,&host,0,NULL,0,NULL);finish(cb);
      for(unsigned pixel=0;pixel<test_width*test_height;++pixel)for(unsigned c=0;c<4;++c)wrong+=rb.map[pixel*4+c]!=(c==3||c==frame%3?255:0);
      if(wrong){printf("FAIL pixels=%u\n",wrong);return 1;}
      VkPresentInfoKHR pi={.sType=VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,.swapchainCount=1,.pSwapchains=&chain,.pImageIndices=&index};VKC(present(queue,&pi));
      AImage *received=NULL;uint64_t deadline=clock_ns()+3000000000ull;media_status_t mr;
      do{mr=AImageReader_acquireLatestImage(reader,&received);if(mr!=AMEDIA_OK)nanosleep(&(struct timespec){.tv_nsec=2000000},NULL);}while(mr!=AMEDIA_OK&&clock_ns()<deadline);
      if(mr!=AMEDIA_OK||!received){printf("FAIL consumer=%d\n",mr);return 1;}
      AImage_delete(received);printf("gpu_only_frame=%u wrong=%u consumer=PASS\n",frame,wrong);
   }
   drop_buffer(&rb);for(unsigned i=0;i<image_count;++i){vkDestroyFramebuffer(dev,framebuffers[i],NULL);vkDestroyImageView(dev,views[i],NULL);}vkDestroyRenderPass(dev,renderpass,NULL);
   destroy_swapchain(dev,chain,NULL);destroy_surface(inst,surface,NULL);AImageReader_delete(reader);vkDestroyDevice(dev,NULL);
   printf("gpu_only_swapchain=PASS width=%u height=%u format=%u frames=8 readback_before_present=1 physical_scanout_tested=0\n",test_width,test_height,ci.imageFormat);return 0;
}
