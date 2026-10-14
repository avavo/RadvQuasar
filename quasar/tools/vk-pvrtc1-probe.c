#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#define QUASAR_RGB8_NO_MAIN
#include "vk-rgb8-probe.c"
#pragma clang diagnostic pop
#define MAX2(a,b) ((a)>(b)?(a):(b))

struct pvr_mip {unsigned w,h,bytes;uint8_t *compressed,*reference;VkDeviceSize offset;};

static void sample_mip(Img *image,const struct pvr_mip *m,unsigned level,unsigned layer,bool srgb)
{
   if(image->view)vkDestroyImageView(dev,image->view,NULL);
   VkImageViewCreateInfo vi={.sType=VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,.image=image->img,
      .viewType=VK_IMAGE_VIEW_TYPE_2D,.format=image->fmt,
      .subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,level,1,layer,1}};
   VKC(vkCreateImageView(dev,&vi,NULL,&image->view));
   Img target=img_new(VK_FORMAT_R32G32B32A32_SFLOAT,m->w,m->h,1,1,VK_SAMPLE_COUNT_1_BIT,U_RT);
   VkRenderPass rp=rp_new(&(RpDesc){.ncolor=1,.color={target.fmt}});
   VkFramebuffer fb=fb_new(rp,1,&target.view,m->w,m->h);
   PipeDesc pd=pipe_defaults(rp,"fstri.vert","rgb8-family-float.frag",1);VkPipeline pipeline=pipe_new(&pd);
   VkSampler sampler=smp_simple(VK_FILTER_NEAREST);VkCommandBuffer cb=cb_begin();
   rp_begin(cb,rp,fb,m->w,m->h,1,&(VkClearValue){0});rect(cb,0,0,m->w,m->h);
   vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline);
   ds_bind(cb,ds_new(image->view,sampler,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
   push_color(cb,1,1,1,1,0.5f);
   vkCmdDraw(cb,3,1,0,0);vkCmdEndRenderPass(cb);finish(cb);
   Buf rb=buf_new((VkDeviceSize)m->w*m->h*16,0);cb=cb_begin();
   VkBufferImageCopy region={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={m->w,m->h,1}};
   vkCmdCopyImageToBuffer(cb,target.img,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,rb.buf,1,&region);mem_barrier(cb);finish(cb);
   unsigned wrong=0;for(unsigned i=0;i<m->w*m->h*4;++i){
      float want=m->reference[i]/255.0f;
      if(srgb&&i%4!=3)want=srgb_reference()[m->reference[i]];
      float got=((float*)rb.map)[i];bool bad=!isfinite(got)||fabsf(got-want)>0.00002f;
      if(bad&&wrong<3)printf("pvrtc_sample_mismatch format=%u mip=%u index=%u raw=%u got=%.9g want=%.9g\n",image->fmt,level,i,m->reference[i],got,want);
      wrong+=bad;
   }
   char name[96];snprintf(name,sizeof(name),"pvrtc1-sample-format%u-mip%u-layer%u",image->fmt,level,layer);result(name,wrong);
   vkResetDescriptorPool(dev,dpool,0);vkDestroySampler(dev,sampler,NULL);vkDestroyPipeline(dev,pipeline,NULL);
   vkDestroyFramebuffer(dev,fb,NULL);vkDestroyRenderPass(dev,rp,NULL);release_img(&target);release_buf(&rb);
}

int main(int argc,char **argv)
{
   if(argc!=4)return 2;setvbuf(stdout,NULL,_IONBF,0);spv_dir=argv[2];
   FILE *file=fopen(argv[3],"rb");if(!file)return 2;uint32_t header[7];
   if(fread(header,sizeof(header),1,file)!=1||header[0]!=0x36545650u||
      (header[1]!=2&&header[1]!=4)||header[2]>1||header[3]>1024||header[4]>1024||
      !header[3]||!header[4]||!header[5]||header[5]>12||!header[6]||header[6]>6)return 2;
   struct pvr_mip mip[72];VkBufferImageCopy regions[72];unsigned count=0;VkDeviceSize total=48;
   for(unsigned layer=0;layer<header[6];++layer)for(unsigned level=0;level<header[5];++level){
      uint32_t sizes[2];if(fread(sizes,sizeof(sizes),1,file)!=1)return 2;
      struct pvr_mip *m=&mip[count];m->w=MAX2(1u,header[3]>>level);m->h=MAX2(1u,header[4]>>level);
      unsigned ww=header[1]==2?8:4,bytes=MAX2(2u,(m->w+ww-1)/ww)*MAX2(2u,(m->h+3)/4)*8;
      if(sizes[0]!=bytes||sizes[1]!=m->w*m->h*4)return 2;
      m->bytes=bytes;m->compressed=malloc(bytes);m->reference=malloc(sizes[1]);m->offset=total;
      if(!m->compressed||!m->reference||fread(m->compressed,bytes,1,file)!=1||fread(m->reference,sizes[1],1,file)!=1)return 2;
      regions[count]=(VkBufferImageCopy){.bufferOffset=total,.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,level,layer,1},.imageExtent={m->w,m->h,1}};
      total+=bytes+32;++count;
   }
   if(fgetc(file)!=EOF)return 2;fclose(file);total+=48;if(total>65536)return 2;
   const char *extensions[]={VK_IMG_FORMAT_PVRTC_EXTENSION_NAME};
   probe_device_extensions=extensions;probe_device_extension_count=1;probe_api_version=VK_API_VERSION_1_3;init_vulkan(argv[1]);
#define LOAD_EXTRA(n) n=(PFN_##n)vkGetDeviceProcAddr(dev,#n);if(!n)return 2;
   EXTRA_FUNCS(LOAD_EXTRA)
#undef LOAD_EXTRA
   if(header[2])srgb_reference();
   PFN_vkCmdUpdateBuffer update=(PFN_vkCmdUpdateBuffer)vkGetDeviceProcAddr(dev,"vkCmdUpdateBuffer");if(!update)return 2;
   VkFormat format=header[1]==2?(header[2]?VK_FORMAT_PVRTC1_2BPP_SRGB_BLOCK_IMG:VK_FORMAT_PVRTC1_2BPP_UNORM_BLOCK_IMG):
      header[2]?VK_FORMAT_PVRTC1_4BPP_SRGB_BLOCK_IMG:VK_FORMAT_PVRTC1_4BPP_UNORM_BLOCK_IMG;
   VkFormatProperties props;vkGetPhysicalDeviceFormatProperties(phys,format,&props);
   if(!(props.optimalTilingFeatures&VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT)){printf("pvrtc1_probe=UNSUPPORTED format=%u\n",format);return 3;}
   Img image=img_new(format,header[3],header[4],header[5],header[6],VK_SAMPLE_COUNT_1_BIT,U_TEX|VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
   Img clone=img_new(format,header[3],header[4],header[5],header[6],VK_SAMPLE_COUNT_1_BIT,U_TEX|VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
   Buf upload=buf_new(total,0),rb=buf_new(total,0);uint8_t *source=malloc((size_t)total),*expected=malloc((size_t)total);
   if(!source||!expected)return 2;memset(source,0xd3,(size_t)total);memset(expected,0xa5,(size_t)total);
   memset(upload.map,0xde,(size_t)total);memset(rb.map,0xa5,(size_t)total);
   for(unsigned i=0;i<count;++i){memcpy(source+mip[i].offset,mip[i].compressed,mip[i].bytes);memcpy(expected+mip[i].offset,mip[i].compressed,mip[i].bytes);}
   VkCommandBuffer cb=cb_begin();update(cb,upload.buf,0,total,source);
   VkMemoryBarrier ready={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT};
   vkCmdPipelineBarrier(cb,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,1,&ready,0,NULL,0,NULL);
   barrier(cb,&image,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
   vkCmdCopyBufferToImage(cb,upload.buf,image.img,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,count,regions);
   barrier(cb,&image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
   vkCmdCopyImageToBuffer(cb,image.img,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,rb.buf,count,regions);mem_barrier(cb);finish(cb);
   unsigned wrong=0;for(VkDeviceSize i=0;i<total;++i)wrong+=rb.map[i]!=expected[i];result("pvrtc1-gpu-produced-transfer-and-guards",wrong);
   cb=cb_begin();barrier(cb,&clone,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
   for(unsigned i=0;i<count;++i){VkImageCopy copy={.srcSubresource=regions[i].imageSubresource,.dstSubresource=regions[i].imageSubresource,.extent=regions[i].imageExtent};
      vkCmdCopyImage(cb,image.img,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,clone.img,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);}
   barrier(cb,&clone,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);finish(cb);
   for(unsigned layer=0;layer<header[6];++layer)for(unsigned level=0;level<header[5];++level)
      sample_mip(&clone,&mip[layer*header[5]+level],level,layer,header[2]);
   release_img(&image);release_img(&clone);release_buf(&upload);release_buf(&rb);free(source);free(expected);
   for(unsigned i=0;i<count;++i){free(mip[i].compressed);free(mip[i].reference);}
   printf("pvrtc1_probe=%s checks=%u errors=%u\n",errors?"FAIL":"PASS",checked,errors);return errors?1:0;
}
