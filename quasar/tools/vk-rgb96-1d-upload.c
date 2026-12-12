#define main quasar_scene_main
#include "vk-scenes.c"
#undef main
int main(int argc,char **argv) {
 if(argc!=3)return 2;
 setvbuf(stdout,NULL,_IONBF,0); spv_dir=argv[2]; init_vulkan(argv[1]);
 VkImageCreateInfo ci={.sType=VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,.imageType=VK_IMAGE_TYPE_1D,
  .format=VK_FORMAT_R32G32B32_SFLOAT,.extent={17,1,1},.mipLevels=1,.arrayLayers=1,
  .samples=VK_SAMPLE_COUNT_1_BIT,.tiling=VK_IMAGE_TILING_LINEAR,
  .usage=VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
  .sharingMode=VK_SHARING_MODE_EXCLUSIVE,.initialLayout=VK_IMAGE_LAYOUT_PREINITIALIZED};
 VkImage img; VKC(vkCreateImage(dev,&ci,NULL,&img));
 VkMemoryRequirements req;vkGetImageMemoryRequirements(dev,img,&req);
 VkDeviceMemory mem=mem_alloc(req,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,0);
 VKC(vkBindImageMemory(dev,img,mem,0));
 void *map;VKC(vkMapMemory(dev,mem,0,VK_WHOLE_SIZE,0,&map));
 PFN_vkGetImageSubresourceLayout get_layout=(PFN_vkGetImageSubresourceLayout)vkGetDeviceProcAddr(dev,"vkGetImageSubresourceLayout");
 VkImageSubresource sub={VK_IMAGE_ASPECT_COLOR_BIT,0,0};VkSubresourceLayout sl;get_layout(dev,img,&sub,&sl);
 float pix[3]={.25f,.5f,.75f};
 for(unsigned y=0;y<1;y++)for(unsigned x=0;x<17;x++)memcpy((uint8_t *)map+sl.offset+y*sl.rowPitch+x*12,pix,12);
 VkImageViewCreateInfo vi={.sType=VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,.image=img,.viewType=VK_IMAGE_VIEW_TYPE_1D,
  .format=VK_FORMAT_R32G32B32_SFLOAT,.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}};
 VkImageView view;VKC(vkCreateImageView(dev,&vi,NULL,&view));
 Buf upload=buf_new(17*1*12,0);
 float source_pixel[3]={.75f,.25f,.5f};
 for(unsigned i=0;i<17*1;i++)memcpy(upload.map+i*12,source_pixel,12);
 VkCommandBuffer barrier_cb=cb_begin();
 VkImageMemoryBarrier ib={.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_HOST_WRITE_BIT,
  .dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,.oldLayout=VK_IMAGE_LAYOUT_PREINITIALIZED,
  .newLayout=VK_IMAGE_LAYOUT_GENERAL,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,
  .dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.image=img,.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}};
 vkCmdPipelineBarrier(barrier_cb,VK_PIPELINE_STAGE_HOST_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,NULL,0,NULL,1,&ib);
 VkBufferImageCopy up={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={17,1,1}};
 vkCmdCopyBufferToImage(barrier_cb,upload.buf,img,VK_IMAGE_LAYOUT_GENERAL,1,&up);
 ib.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;ib.dstAccessMask=VK_ACCESS_SHADER_READ_BIT;
 ib.oldLayout=VK_IMAGE_LAYOUT_GENERAL;ib.newLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
 vkCmdPipelineBarrier(barrier_cb,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,0,0,NULL,0,NULL,1,&ib);cb_submit(barrier_cb);
 Target target=target_begin(VK_FORMAT_R8G8B8A8_UNORM,16,16);
 PipeDesc pd=pipe_defaults(target.rp,"fstri.vert","rgb96-1d.frag",1);
 vkCmdBindPipeline(target.cb,VK_PIPELINE_BIND_POINT_GRAPHICS,pipe_new(&pd));
 ds_bind(target.cb,ds_new(view,smp_simple(VK_FILTER_NEAREST),VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
 float pc[16]={0,0,1.0f/16,1.0f/16,0,0,0,1};push(target.cb,pc);vkCmdDraw(target.cb,3,1,0,0);vkCmdEndRenderPass(target.cb);cb_submit(target.cb);
 Buf out=buf_new(16*16*4,0);VkCommandBuffer cb=cb_begin();VkBufferImageCopy copy={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={16,16,1}};
 vkCmdCopyImageToBuffer(cb,target.rt.img,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,out.buf,1,&copy);mem_barrier(cb);cb_submit(cb);
 unsigned wrong=0;for(unsigned i=0;i<16*16;i++){uint8_t *p=out.map+4*i;if(abs((int)p[0]-191)>1||abs((int)p[1]-64)>1||abs((int)p[2]-128)>1||p[3]!=255)wrong++;}
 printf("rgb96_upload=%s wrong=%u first=%u,%u,%u,%u pitch=%llu\n",wrong?"FAIL":"PASS",wrong,out.map[0],out.map[1],out.map[2],out.map[3],(unsigned long long)sl.rowPitch);
 return wrong?1:0;
}
