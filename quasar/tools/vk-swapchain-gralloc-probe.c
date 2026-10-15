/* SPDX-License-Identifier: MIT. Exercise the Android driver/WSI contract on an actual gralloc buffer.
 * No display surface: this checks buffer import, repeated release, native fences and queue ordering;
 * it cannot certify concurrent compositor presentation. */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#define QUASAR_IMAGE_MEMORY_NO_MAIN
#include "vk-image-memory-probe.c"
#pragma clang diagnostic pop
#include <android/hardware_buffer.h>
#include <vulkan/vk_android_native_buffer.h>
#include <poll.h>
#include <time.h>

int main(int argc,char **argv)
{
   if(argc!=7)return 2;setvbuf(stdout,NULL,_IONBF,0);spv_dir=argv[2];
   const unsigned width=(unsigned)strtoul(argv[3],NULL,10),height=(unsigned)strtoul(argv[4],NULL,10);
   if(!width||!height||width>4096||height>4096)return 2;
   const VkFormat format=atoi(argv[5])?VK_FORMAT_R8G8B8A8_SRGB:VK_FORMAT_R8G8B8A8_UNORM;
   const bool protection=atoi(argv[6])!=0;
   VkPhysicalDeviceProtectedMemoryFeatures protected_features={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROTECTED_MEMORY_FEATURES,.protectedMemory=protection};
   probe_device_features=&protected_features;
   const char *extensions[]={"VK_ANDROID_native_buffer","VK_KHR_external_semaphore_fd"};
   probe_device_extensions=extensions;probe_device_extension_count=ARRAY_LEN(extensions);
   probe_api_version=VK_API_VERSION_1_3;init_vulkan(argv[1]);
#define LOAD_EXTRA(n) n=(PFN_##n)vkGetDeviceProcAddr(dev,#n);if(!n)return 1;
   EXTRA_FUNCS(LOAD_EXTRA)
#undef LOAD_EXTRA
   PFN_vkGetSwapchainGrallocUsage2ANDROID get_usage=(PFN_vkGetSwapchainGrallocUsage2ANDROID)vkGetDeviceProcAddr(dev,"vkGetSwapchainGrallocUsage2ANDROID");
   PFN_vkQueueSignalReleaseImageANDROID release=(PFN_vkQueueSignalReleaseImageANDROID)vkGetDeviceProcAddr(dev,"vkQueueSignalReleaseImageANDROID");
   PFN_vkAcquireImageANDROID acquire=(PFN_vkAcquireImageANDROID)vkGetDeviceProcAddr(dev,"vkAcquireImageANDROID");
   PFN_vkCreateSemaphore create_sema=(PFN_vkCreateSemaphore)vkGetDeviceProcAddr(dev,"vkCreateSemaphore");
   PFN_vkDestroySemaphore destroy_sema=(PFN_vkDestroySemaphore)vkGetDeviceProcAddr(dev,"vkDestroySemaphore");
   if(!get_usage||!release||!acquire||!create_sema||!destroy_sema)return 2;
   const VkImageUsageFlags usage=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
   uint64_t consumer=0,producer=0;VKC(get_usage(dev,format,usage,0,&consumer,&producer));
   printf("gralloc_query width=%u height=%u format=%u protected=%u consumer=0x%llx producer=0x%llx\n",width,height,format,protection,(unsigned long long)consumer,(unsigned long long)producer);
   if(protection){printf("protected_usage_cpu_bits=%llu\n",(unsigned long long)((consumer|producer)&0xff));vkDestroyDevice(dev,NULL);return ((consumer|producer)&0xff)?1:0;}
   AHardwareBuffer_Desc desc={.width=width,.height=height,.layers=1,.format=AHARDWAREBUFFER_FORMAT_R8G8B8A8_UNORM,
      .usage=AHARDWAREBUFFER_USAGE_GPU_FRAMEBUFFER|AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE|producer|consumer};
   if(AHardwareBuffer_isSupported(&desc)<=0)return 3;
   AHardwareBuffer *ahb=NULL;if(AHardwareBuffer_allocate(&desc,&ahb))return 2;
   AHardwareBuffer_describe(ahb,&desc);
   void *native=dlopen("libnativewindow.so",RTLD_NOW|RTLD_LOCAL);
   const void *(*native_handle)(const AHardwareBuffer*)=native?dlsym(native,"AHardwareBuffer_getNativeHandle"):NULL;
   if(!native_handle){printf("swapchain_gralloc_probe=SKIP native_handle_function_unavailable=1\n");AHardwareBuffer_release(ahb);return 3;}
   VkNativeBufferANDROID buffer={.sType=VK_STRUCTURE_TYPE_NATIVE_BUFFER_ANDROID,
      .handle=native_handle(ahb),.stride=(int)desc.stride,.format=(int)desc.format,
      .usage2={consumer,producer},.usage3=desc.usage,.ahb=ahb};
   VkImageCreateInfo ci={.sType=VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,.pNext=&buffer,
      .imageType=VK_IMAGE_TYPE_2D,.format=format,.extent={width,height,1},
      .mipLevels=1,.arrayLayers=1,.samples=VK_SAMPLE_COUNT_1_BIT,.tiling=VK_IMAGE_TILING_OPTIMAL,.usage=usage};
   VkImage image;VKC(vkCreateImage(dev,&ci,NULL,&image));
   VKC(acquire(dev,image,-1,VK_NULL_HANDLE,VK_NULL_HANDLE));
   VkSemaphore sema;VKC(create_sema(dev,&(VkSemaphoreCreateInfo){.sType=VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO},NULL,&sema));
   Buf rb=buf_new(width*height*4,0);unsigned wrong=0;
   for(unsigned frame=0;frame<16;++frame){
      VkCommandBuffer cb=cb_begin();
      VkImageMemoryBarrier barrier_info={.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
         .srcAccessMask=frame?VK_ACCESS_TRANSFER_READ_BIT:0,.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,
         .oldLayout=frame?VK_IMAGE_LAYOUT_GENERAL:VK_IMAGE_LAYOUT_UNDEFINED,.newLayout=VK_IMAGE_LAYOUT_GENERAL,
         .srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,
         .image=image,.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}};
      vkCmdPipelineBarrier(cb,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,0,0,NULL,0,NULL,1,&barrier_info);
      VkClearColorValue color={.float32={frame%3==0,frame%3==1,frame%3==2,1}};
      vkCmdClearColorImage(cb,image,VK_IMAGE_LAYOUT_GENERAL,&color,1,&barrier_info.subresourceRange);
      mem_barrier(cb);
      VkBufferImageCopy region={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={width,height,1}};
      vkCmdCopyImageToBuffer(cb,image,VK_IMAGE_LAYOUT_GENERAL,rb.buf,1,&region);mem_barrier(cb);
      VKC(vkEndCommandBuffer(cb));VkFence fence;
      VKC(vkCreateFence(dev,&(VkFenceCreateInfo){.sType=VK_STRUCTURE_TYPE_FENCE_CREATE_INFO},NULL,&fence));
      VkSubmitInfo submit={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,.commandBufferCount=1,.pCommandBuffers=&cb,
         .signalSemaphoreCount=frame%2,.pSignalSemaphores=frame%2?&sema:NULL};
      VKC(vkQueueSubmit(queue,1,&submit,fence));int fd=-2;
      VKC(release(queue,frame%2,frame%2?&sema:NULL,image,&fd));
      if(fd>=0){struct pollfd poll_fd={fd,POLLIN,0};int r;
         do{r=poll(&poll_fd,1,10000);}while(r<0&&errno==EINTR);
         if(r!=1||!(poll_fd.revents&POLLIN)){printf("FAIL native_fence=%d revents=%d\n",r,poll_fd.revents);return 1;}
         close(fd);
      }else if(fd!=-1)return 1;
      VKC(vkWaitForFences(dev,1,&fence,VK_TRUE,10000000000ull));
      for(unsigned pixel=0;pixel<width*height;++pixel)for(unsigned c=0;c<4;++c)
         wrong+=rb.map[pixel*4+c]!=(c==3||c==frame%3?255:0);
      printf("android_release_frame=%u waits=%u fd=%d wrong=%u\n",frame,frame%2,fd,wrong);
      vkDestroyFence(dev,fence,NULL);vkFreeCommandBuffers(dev,cpool,1,&cb);
      if(wrong)return 1;
   }
   drop_buffer(&rb);destroy_sema(dev,sema,NULL);vkDestroyImage(dev,image,NULL);
   AHardwareBuffer_release(ahb);vkDestroyDevice(dev,NULL);
   printf("swapchain_gralloc_probe=PASS frames=16 compositor_tested=0\n");return 0;
}
