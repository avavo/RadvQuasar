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
   if(argc!=4)return 2;
   setvbuf(stdout,NULL,_IONBF,0); spv_dir=argv[2];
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
   if(AImageReader_newWithUsage(64,64,AIMAGE_FORMAT_RGBA_8888,AHARDWAREBUFFER_USAGE_CPU_READ_OFTEN,4,&reader)!=AMEDIA_OK)return 1;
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
      .surface=surface,.minImageCount=caps.minImageCount,.imageFormat=VK_FORMAT_R8G8B8A8_UNORM,
      .imageColorSpace=VK_COLOR_SPACE_SRGB_NONLINEAR_KHR,.imageExtent={64,64},.imageArrayLayers=1,
      .imageUsage=VK_IMAGE_USAGE_TRANSFER_DST_BIT,.imageSharingMode=VK_SHARING_MODE_EXCLUSIVE,
      .preTransform=caps.currentTransform,.compositeAlpha=VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
      .presentMode=latest?VK_PRESENT_MODE_FIFO_LATEST_READY_KHR:VK_PRESENT_MODE_FIFO_KHR,.clipped=VK_TRUE};
   VkSwapchainKHR chain;VKC(create_swapchain(dev,&ci,NULL,&chain));
   uint64_t domain_id=0;
   if(timing) {
      VKC(timing_queue(dev,chain,16));
      VkSwapchainTimingPropertiesEXT tp={.sType=VK_STRUCTURE_TYPE_SWAPCHAIN_TIMING_PROPERTIES_EXT};uint64_t counter=0;
      VKC(timing_properties(dev,chain,&tp,&counter));
      VkTimeDomainKHR domains[16];uint64_t ids[16];VkSwapchainTimeDomainPropertiesEXT dp={.sType=VK_STRUCTURE_TYPE_SWAPCHAIN_TIME_DOMAIN_PROPERTIES_EXT};
      VKC(timing_domains(dev,chain,&dp,&counter));if(!dp.timeDomainCount||dp.timeDomainCount>16)return 1;
      dp.pTimeDomains=domains;dp.pTimeDomainIds=ids;VKC(timing_domains(dev,chain,&dp,&counter));domain_id=ids[0];
      printf("timing_domains=%u first=%u id=%llu refresh=%llu\n",dp.timeDomainCount,domains[0],(unsigned long long)domain_id,(unsigned long long)tp.refreshDuration);
   }
   uint32_t image_count=0;VKC(get_images(dev,chain,&image_count,NULL));VkImage images[16];if(image_count>16)return 1;VKC(get_images(dev,chain,&image_count,images));
   bool initialized[16]={0}; unsigned wrong=0;
   for(unsigned frame=0;frame<8;frame++) {
      VkFence acquired;VKC(vkCreateFence(dev,&(VkFenceCreateInfo){.sType=VK_STRUCTURE_TYPE_FENCE_CREATE_INFO},NULL,&acquired));
      uint32_t index;VKC(acquire(dev,chain,10000000000ull,VK_NULL_HANDLE,acquired,&index));VKC(vkWaitForFences(dev,1,&acquired,VK_TRUE,10000000000ull));vkDestroyFence(dev,acquired,NULL);
      if(maintenance&&frame==0){VkReleaseSwapchainImagesInfoKHR ri={.sType=VK_STRUCTURE_TYPE_RELEASE_SWAPCHAIN_IMAGES_INFO_KHR,.swapchain=chain,.imageIndexCount=1,.pImageIndices=&index};VKC(release(dev,&ri));puts("release_acquired_image=PASS");continue;}
      VkCommandBuffer cb=cb_begin();
      VkImageMemoryBarrier barrier_info={.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_MEMORY_READ_BIT,.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,
         .oldLayout=initialized[index]?VK_IMAGE_LAYOUT_PRESENT_SRC_KHR:VK_IMAGE_LAYOUT_UNDEFINED,.newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
         .srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.image=images[index],.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}};
      vkCmdPipelineBarrier(cb,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,NULL,0,NULL,1,&barrier_info);
      VkClearColorValue color={.float32={frame%3==0,frame%3==1,frame%3==2,1}};vkCmdClearColorImage(cb,images[index],VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,&color,1,&barrier_info.subresourceRange);
      barrier_info.oldLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;barrier_info.newLayout=VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;barrier_info.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;barrier_info.dstAccessMask=VK_ACCESS_MEMORY_READ_BIT;
      vkCmdPipelineBarrier(cb,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,0,0,NULL,0,NULL,1,&barrier_info);finish(cb);initialized[index]=true;
      uint64_t id=frame+1;
      VkPresentIdKHR old_id={.sType=VK_STRUCTURE_TYPE_PRESENT_ID_KHR,.swapchainCount=1,.pPresentIds=&id};
      VkPresentId2KHR new_id={.sType=VK_STRUCTURE_TYPE_PRESENT_ID_2_KHR,.swapchainCount=1,.pPresentIds=&id};
      VkPresentTimingInfoEXT ti={.sType=VK_STRUCTURE_TYPE_PRESENT_TIMING_INFO_EXT,.timeDomainId=domain_id,.presentStageQueries=VK_PRESENT_STAGE_QUEUE_OPERATIONS_END_BIT_EXT};
      VkPresentTimingsInfoEXT times={.sType=VK_STRUCTURE_TYPE_PRESENT_TIMINGS_INFO_EXT,.pNext=&new_id,.swapchainCount=1,.pTimingInfos=&ti};
      VkPresentInfoKHR pi={.sType=VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,.pNext=old_wait?(void*)&old_id:new_wait?(void*)&new_id:timing?(void*)&times:NULL,.swapchainCount=1,.pSwapchains=&chain,.pImageIndices=&index};VKC(present(queue,&pi));
      AImage *received=NULL;uint64_t deadline=clock_ns()+3000000000ull;media_status_t mr;
      do{mr=AImageReader_acquireLatestImage(reader,&received);if(mr!=AMEDIA_OK)nanosleep(&(struct timespec){.tv_nsec=2000000},NULL);}while(mr!=AMEDIA_OK&&clock_ns()<deadline);
      if(mr!=AMEDIA_OK||!received){printf("FAIL consumer=%d\n",mr);return 1;}
      uint8_t *pixels=NULL;int length=0,stride=0,pixel_stride=0;
      if(AImage_getPlaneData(received,0,&pixels,&length)!=AMEDIA_OK||AImage_getPlaneRowStride(received,0,&stride)!=AMEDIA_OK||AImage_getPlanePixelStride(received,0,&pixel_stride)!=AMEDIA_OK||pixel_stride<4||stride<64*pixel_stride||length<63*stride+64*pixel_stride)return 1;
      for(unsigned y=0;y<64;y++)for(unsigned x=0;x<64;x++)for(unsigned c=0;c<4;c++)wrong+=pixels[y*stride+x*pixel_stride+c]!=(c==3||c==frame%3?255:0);
      AImage_delete(received);if(wrong){printf("FAIL pixels=%u\n",wrong);return 1;}
      if(old_wait){VkResult r=wait_old(dev,chain,id,1000000000ull);printf("legacy_present_wait=%d\n",r);if(r!=VK_SUCCESS)return 1;}
      if(new_wait){VkPresentWait2InfoKHR wi={.sType=VK_STRUCTURE_TYPE_PRESENT_WAIT_2_INFO_KHR,.presentId=id,.timeout=1000000000ull};VKC(wait_new(dev,chain,&wi));}
      vkFreeCommandBuffers(dev,cpool,1,&cb);printf("native_present frame=%u pixels=PASS\n",frame);
   }
   if(timing) {
      VkPastPresentationTimingInfoEXT info={.sType=VK_STRUCTURE_TYPE_PAST_PRESENTATION_TIMING_INFO_EXT,.swapchain=chain};
      VkPresentStageTimeEXT stages[16][4]={0};VkPastPresentationTimingEXT records[16]={0};
      for(unsigned i=0;i<16;i++)records[i]=(VkPastPresentationTimingEXT){.sType=VK_STRUCTURE_TYPE_PAST_PRESENTATION_TIMING_EXT,.presentStageCount=4,.pPresentStages=stages[i]};
      VkPastPresentationTimingPropertiesEXT result={.sType=VK_STRUCTURE_TYPE_PAST_PRESENTATION_TIMING_PROPERTIES_EXT,.presentationTimingCount=16,.pPresentationTimings=records};
      VKC(past_timing(dev,&info,&result));printf("past_timing count=%u properties=%llu domains=%llu\n",result.presentationTimingCount,(unsigned long long)result.timingPropertiesCounter,(unsigned long long)result.timeDomainsCounter);if(result.presentationTimingCount!=8)return 1;
      for(unsigned i=0;i<result.presentationTimingCount;i++) {
         /* The specification permits time=0 when this surface cannot provide
          * that stage's timestamp. Validate the record and report availability. */
         printf("present_timing id=%llu stages=%u first_time=%llu complete=%u timestamp_available=%u\n",(unsigned long long)records[i].presentId,records[i].presentStageCount,(unsigned long long)stages[i][0].time,records[i].reportComplete,stages[i][0].time!=0);
         if(records[i].presentId!=i+1||!records[i].reportComplete||records[i].presentStageCount!=1||stages[i][0].stage!=VK_PRESENT_STAGE_QUEUE_OPERATIONS_END_BIT_EXT)return 1;
      }
   }
   destroy_swapchain(dev,chain,NULL);destroy_surface(inst,surface,NULL);AImageReader_delete(reader);vkDestroyDevice(dev,NULL);
   printf("present_parity=PASS mode=%s physical_scanout_tested=0\n",argv[3]);return 0;
}
