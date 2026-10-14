/* SPDX-License-Identifier: MIT. Compare GENERAL and optimal color/depth paths,
 * including MSAA clear and resolve, with unifiedImageLayouts enabled. */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#define QUASAR_IMAGE_MEMORY_NO_MAIN
#include "vk-image-memory-probe.c"
#include <math.h>
#pragma clang diagnostic pop

static void read_general(const Img *image, Buf *readback, VkImageAspectFlags aspect)
{
   VkCommandBuffer cb=cb_begin();mem_barrier(cb);
   VkBufferImageCopy copy={.imageSubresource={aspect,0,0,1},.imageExtent={64,64,1}};
   vkCmdCopyImageToBuffer(cb,image->img,VK_IMAGE_LAYOUT_GENERAL,readback->buf,1,&copy);
   mem_barrier(cb);finish(cb);
}

static int color(bool general)
{
   Img image=img_new(VK_FORMAT_R8G8B8A8_UNORM,64,64,1,1,VK_SAMPLE_COUNT_1_BIT,
      VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_STORAGE_BIT|VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT);
   Buf readback=buf_new(64*64*4,0);
   VkCommandBuffer cb=cb_begin();barrier(cb,&image,VK_IMAGE_LAYOUT_UNDEFINED,general?VK_IMAGE_LAYOUT_GENERAL:VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
   VkClearColorValue value={.float32={.25,.5,.75,1}};
   VkImageSubresourceRange range={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
   vkCmdClearColorImage(cb,image.img,general?VK_IMAGE_LAYOUT_GENERAL:VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,&value,1,&range);
   if(!general)barrier(cb,&image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_GENERAL);
   finish(cb);read_general(&image,&readback,VK_IMAGE_ASPECT_COLOR_BIT);
   const unsigned expected[4]={64,128,191,255};unsigned wrong=0;
   for(unsigned p=0;p<64*64;p++)for(unsigned c=0;c<4;c++)wrong+=abs((int)readback.map[p*4+c]-(int)expected[c])>1;
   printf("unified_color layout=%s wrong=%u\n",general?"GENERAL":"optimal",wrong);
   drop_image(&image);drop_buffer(&readback);return wrong!=0;
}

static int depth(VkFormat format, bool general)
{
   Img image=img_new(format,64,64,1,1,VK_SAMPLE_COUNT_1_BIT,U_DS|VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_SAMPLED_BIT);
   const unsigned stride=format==VK_FORMAT_D16_UNORM?2:4;Buf readback=buf_new(64*64*stride,0);
   VkCommandBuffer cb=cb_begin();barrier(cb,&image,VK_IMAGE_LAYOUT_UNDEFINED,general?VK_IMAGE_LAYOUT_GENERAL:VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
   VkClearDepthStencilValue value={.depth=.25,.stencil=0};VkImageSubresourceRange range={VK_IMAGE_ASPECT_DEPTH_BIT,0,1,0,1};
   vkCmdClearDepthStencilImage(cb,image.img,general?VK_IMAGE_LAYOUT_GENERAL:VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,&value,1,&range);
   if(!general)barrier(cb,&image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_GENERAL);
   finish(cb);read_general(&image,&readback,VK_IMAGE_ASPECT_DEPTH_BIT);unsigned wrong=0;
   for(unsigned p=0;p<64*64;p++) {
      if(stride==2){uint16_t actual;memcpy(&actual,readback.map+p*2,2);wrong+=abs((int)actual-16384)>1;}
      else{float actual;memcpy(&actual,readback.map+p*4,4);wrong+=!isfinite(actual)||actual!=.25f;}
   }
   printf("unified_depth format=%u layout=%s wrong=%u\n",format,general?"GENERAL":"optimal",wrong);
   drop_image(&image);drop_buffer(&readback);return wrong!=0;
}

static int msaa(void)
{
   Img image=img_new(VK_FORMAT_R8G8B8A8_UNORM,64,64,1,1,VK_SAMPLE_COUNT_4_BIT,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT);
   Img output=img_new(VK_FORMAT_R8G8B8A8_UNORM,64,64,1,1,VK_SAMPLE_COUNT_1_BIT,U_RT);
   VkAttachmentDescription attachments[2]={
      {.format=VK_FORMAT_R8G8B8A8_UNORM,.samples=VK_SAMPLE_COUNT_4_BIT,.loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR,.storeOp=VK_ATTACHMENT_STORE_OP_DONT_CARE,.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE,.stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE,.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED,.finalLayout=VK_IMAGE_LAYOUT_GENERAL},
      {.format=VK_FORMAT_R8G8B8A8_UNORM,.samples=VK_SAMPLE_COUNT_1_BIT,.loadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE,.storeOp=VK_ATTACHMENT_STORE_OP_STORE,.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE,.stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE,.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED,.finalLayout=VK_IMAGE_LAYOUT_GENERAL}};
   VkAttachmentReference color_ref={0,VK_IMAGE_LAYOUT_GENERAL},resolve_ref={1,VK_IMAGE_LAYOUT_GENERAL};
   VkSubpassDescription subpass={.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS,.colorAttachmentCount=1,.pColorAttachments=&color_ref,.pResolveAttachments=&resolve_ref};
   VkRenderPassCreateInfo info={.sType=VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,.attachmentCount=2,.pAttachments=attachments,.subpassCount=1,.pSubpasses=&subpass};
   VkRenderPass pass;VKC(vkCreateRenderPass(dev,&info,NULL,&pass));VkImageView views[2]={image.view,output.view};
   VkFramebufferCreateInfo fbi={.sType=VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,.renderPass=pass,.attachmentCount=2,.pAttachments=views,.width=64,.height=64,.layers=1};
   VkFramebuffer framebuffer;VKC(vkCreateFramebuffer(dev,&fbi,NULL,&framebuffer));
   VkCommandBuffer cb=cb_begin();VkClearValue value={.color={.float32={0,1,0,1}}};
   VkRenderPassBeginInfo bi={.sType=VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,.renderPass=pass,.framebuffer=framebuffer,.renderArea={{0,0},{64,64}},.clearValueCount=1,.pClearValues=&value};
   vkCmdBeginRenderPass(cb,&bi,VK_SUBPASS_CONTENTS_INLINE);vkCmdEndRenderPass(cb);finish(cb);
   Buf readback=buf_new(64*64*4,0);read_general(&output,&readback,VK_IMAGE_ASPECT_COLOR_BIT);unsigned wrong=0;
   for(unsigned p=0;p<64*64;p++)for(unsigned c=0;c<4;c++)wrong+=readback.map[p*4+c]!=(c==1||c==3?255:0);
   printf("unified_msaa samples=4 layout=GENERAL wrong=%u\n",wrong);
   vkDestroyFramebuffer(dev,framebuffer,NULL);vkDestroyRenderPass(dev,pass,NULL);drop_image(&image);drop_image(&output);drop_buffer(&readback);return wrong!=0;
}

int main(int argc,char **argv)
{
   if(argc!=3)return 2;setvbuf(stdout,NULL,_IONBF,0);spv_dir=argv[2];
   const char *extensions[]={VK_KHR_UNIFIED_IMAGE_LAYOUTS_EXTENSION_NAME};
   VkPhysicalDeviceUnifiedImageLayoutsFeaturesKHR feature={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_UNIFIED_IMAGE_LAYOUTS_FEATURES_KHR,.unifiedImageLayouts=VK_TRUE};
   probe_device_features=&feature;probe_device_extensions=extensions;probe_device_extension_count=1;probe_api_version=VK_API_VERSION_1_3;init_vulkan(argv[1]);
#define LOAD_EXTRA(n) n=(PFN_##n)vkGetDeviceProcAddr(dev,#n);if(!n)return 1;
   EXTRA_FUNCS(LOAD_EXTRA)
   unsigned failed=0;for(unsigned layout=0;layout<2;layout++){failed+=color(layout);failed+=depth(VK_FORMAT_D16_UNORM,layout);failed+=depth(VK_FORMAT_D32_SFLOAT,layout);}failed+=msaa();
   vkDestroyDevice(dev,NULL);printf("unified_layouts=%s cases=7\n",failed?"FAIL":"PASS");return failed?1:0;
}
