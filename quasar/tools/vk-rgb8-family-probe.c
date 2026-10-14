/* SPDX-License-Identifier: MIT. Test signed/integer/sRGB RGB and BGR transfers and sampling. */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#define QUASAR_RGB8_NO_MAIN
#include "vk-rgb8-probe.c"
#pragma clang diagnostic pop

static void typed_sample(VkFormat format, unsigned mip, unsigned layer)
{
   const unsigned w = 7, h = 5;
   const bool wide = rgb16_application_format(format);
   const bool widest = rgb32_application_format(format);
   const bool bgr = !wide && !widest && format >= VK_FORMAT_B8G8R8_UNORM;
   const unsigned kind = widest ? (unsigned)format - VK_FORMAT_R32G32B32_UINT + 4 :
      (unsigned)format - (wide ? VK_FORMAT_R16G16B16_UNORM : bgr ? VK_FORMAT_B8G8R8_UNORM : VK_FORMAT_R8G8B8_UNORM);
   const unsigned component_bytes = widest ? 4 : wide ? 2 : 1;
   const char *shader = kind == 4 ? "rgb8-family-uint.frag" : kind == 5 ? "rgb8-family-sint.frag" : "rgb8-family-float.frag";
   Img src = img_new(format, w << mip, h << mip, mip + 1, layer + 1, VK_SAMPLE_COUNT_1_BIT,
      VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT);
   uint8_t bytes[w * h * 3 * component_bytes];
   for (unsigned y = 0; y < h; ++y) for (unsigned x = 0; x < w; ++x)
      for (unsigned c = 0; c < 3; ++c) {
         unsigned v=channel(x,y,mip,layer,c);uint32_t bits=widest?v*65793:wide?v*257:v;
         if(wide&&kind==6){_Float16 value=(_Float16)((int)v-128)/64;memcpy(&bits,&value,2);}
         if(widest&&kind==6){float value=((int)v-128)/64.0f;memcpy(&bits,&value,4);}
         if(widest&&kind==5&&v>=128)bits=0u-(v-127u)*65793u;
         memcpy(bytes+((y*w+x)*3+c)*component_bytes,&bits,component_bytes);
      }
   Buf upload = buf_data(0, bytes, sizeof(bytes));
   VkBufferImageCopy region = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT,mip,layer,1},.imageExtent={w,h,1}};
   VkCommandBuffer cb = cb_begin();
   barrier(cb,&src,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
   vkCmdCopyBufferToImage(cb,upload.buf,src.img,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&region);
   barrier(cb,&src,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);finish(cb);
   vkDestroyImageView(dev,src.view,NULL);
   VkImageViewCreateInfo vi = {.sType=VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,.image=src.img,
      .viewType=VK_IMAGE_VIEW_TYPE_2D,.format=format,.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,mip,1,layer,1}};
   if(mip)vi.components=(VkComponentMapping){VK_COMPONENT_SWIZZLE_A,VK_COMPONENT_SWIZZLE_R,VK_COMPONENT_SWIZZLE_G,VK_COMPONENT_SWIZZLE_B};
   VKC(vkCreateImageView(dev,&vi,NULL,&src.view));
   Img dst = img_new(VK_FORMAT_R32G32B32A32_SFLOAT,w,h,1,1,VK_SAMPLE_COUNT_1_BIT,U_RT);
   VkRenderPass rp = rp_new(&(RpDesc){.ncolor=1,.color={dst.fmt}});
   VkFramebuffer fb = fb_new(rp,1,&dst.view,w,h);
   PipeDesc pd = pipe_defaults(rp,"fstri.vert",shader,1);VkPipeline pipeline=pipe_new(&pd);
   VkSampler sampler=smp_new((SmpDesc){.filter=VK_FILTER_NEAREST,.mip=VK_SAMPLER_MIPMAP_MODE_NEAREST,
      .addr=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE});
   cb=cb_begin();rp_begin(cb,rp,fb,w,h,1,&(VkClearValue){0});rect(cb,0,0,w,h);
   vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline);
   ds_bind(cb,ds_new(src.view,sampler,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
   push_color(cb,1,1,1,1,0.5f);
   vkCmdDraw(cb,3,1,0,0);vkCmdEndRenderPass(cb);finish(cb);
   Buf rb=buf_new(w*h*16,0);cb=cb_begin();
   region.imageSubresource=(VkImageSubresourceLayers){VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
   vkCmdCopyImageToBuffer(cb,dst.img,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,rb.buf,1,&region);
   mem_barrier(cb);finish(cb);unsigned wrong=0;
   for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x)for(unsigned c=0;c<4;++c){
      const unsigned logical=mip?(c==0?3:c-1):c;
      unsigned raw=logical==3?0:channel(x,y,mip,layer,bgr?2-logical:logical);
      unsigned v=widest?raw*65793:wide?raw*257:raw;
      int signed_v=widest?(raw>=128?-(int)((raw-127)*65793):(int)v):wide?(int16_t)v:(int8_t)v;
      float want=logical==3?1.0f:kind==4?(float)v:kind==5?(float)signed_v:
         kind==1?fmaxf(-1.0f,(float)signed_v/(wide?32767.0f:127.0f)):(float)v/(wide?65535.0f:255.0f);
      if(logical<3&&kind==6){
         if(widest)want=((int)raw-128)/64.0f;
         else if(wide)want=(float)(_Float16)((int)raw-128)/64;
         else want=srgb_reference()[raw];
      }
      float got=((float*)rb.map)[(y*w+x)*4+c];
      bool bad=!isfinite(got)||fabsf(got-want)>0.00002f;
      if(bad&&wrong<4)printf("sample_mismatch format=%u mip=%u xy=%u,%u component=%u raw=%u got=%.9g want=%.9g\n",format,mip,x,y,c,raw,got,want);
      wrong+=bad;
   }
   char name[96];snprintf(name,sizeof(name),"typed-sample-format%u-mip%u-layer%u",format,mip,layer);result(name,wrong);
   vkResetDescriptorPool(dev,dpool,0);vkDestroyPipeline(dev,pipeline,NULL);vkDestroySampler(dev,sampler,NULL);
   vkDestroyFramebuffer(dev,fb,NULL);vkDestroyRenderPass(dev,rp,NULL);
   release_img(&src);release_img(&dst);release_buf(&upload);release_buf(&rb);
}

int main(int argc,char**argv)
{
   if(argc!=3&&argc!=4)return 2;setvbuf(stdout,NULL,_IONBF,0);spv_dir=argv[2];
   const bool host_mode=argc==4&&!strcmp(argv[3],"host");
   VkPhysicalDeviceMaintenance4Features maintenance={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_4_FEATURES,.maintenance4=VK_TRUE};
   VkPhysicalDeviceHostImageCopyFeaturesEXT host={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_HOST_IMAGE_COPY_FEATURES_EXT,
      .pNext=&maintenance,.hostImageCopy=VK_TRUE};
   const char *extensions[]={VK_EXT_HOST_IMAGE_COPY_EXTENSION_NAME};
   probe_api_version=VK_API_VERSION_1_3;probe_device_features=host_mode?(void*)&host:(void*)&maintenance;
   if(host_mode){probe_device_extensions=extensions;probe_device_extension_count=1;}
   init_vulkan(argv[1]);
#define LOAD_EXTRA(n) n=(PFN_##n)vkGetDeviceProcAddr(dev,#n);if(!n)return 1;
   EXTRA_FUNCS(LOAD_EXTRA)
#undef LOAD_EXTRA
   memory_requirements=(PFN_vkGetDeviceImageMemoryRequirements)vkGetDeviceProcAddr(dev,"vkGetDeviceImageMemoryRequirements");
   if(!memory_requirements)return 2;
   srgb_reference();
   if(argc==4&&!strcmp(argv[3],"srgb"))return errors?1:0;
   if(host_mode){
      host_upload=(PFN_vkCopyMemoryToImageEXT)vkGetDeviceProcAddr(dev,"vkCopyMemoryToImageEXT");
      host_read=(PFN_vkCopyImageToMemoryEXT)vkGetDeviceProcAddr(dev,"vkCopyImageToMemoryEXT");
      host_transition=(PFN_vkTransitionImageLayoutEXT)vkGetDeviceProcAddr(dev,"vkTransitionImageLayoutEXT");
      if(!host_upload||!host_read||!host_transition)return 2;
   }
   const VkFormat formats[]={VK_FORMAT_R8G8B8_UNORM,VK_FORMAT_R8G8B8_SNORM,VK_FORMAT_R8G8B8_UINT,
      VK_FORMAT_R8G8B8_SINT,VK_FORMAT_R8G8B8_SRGB,VK_FORMAT_B8G8R8_UNORM,VK_FORMAT_B8G8R8_SNORM,
      VK_FORMAT_B8G8R8_UINT,VK_FORMAT_B8G8R8_SINT,VK_FORMAT_B8G8R8_SRGB,
      VK_FORMAT_R16G16B16_UNORM,VK_FORMAT_R16G16B16_SNORM,VK_FORMAT_R16G16B16_UINT,VK_FORMAT_R16G16B16_SINT,VK_FORMAT_R16G16B16_SFLOAT,
      VK_FORMAT_R32G32B32_UINT,VK_FORMAT_R32G32B32_SINT,VK_FORMAT_R32G32B32_SFLOAT};
   for(unsigned i=0;i<ARRAY_LEN(formats);++i){
      VkFormatProperties props;vkGetPhysicalDeviceFormatProperties(phys,formats[i],&props);
      if(!(props.optimalTilingFeatures&VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT)){
         printf("RGB8 format=%u UNSUPPORTED\n",formats[i]);continue;
      }
      printf("RGB8 format=%u flags=0x%x\n",formats[i],props.optimalTilingFeatures);
      transfer_round(formats[i],7,5,3,2,true,true);
      typed_sample(formats[i],0,0);typed_sample(formats[i],2,1);
      if(host_mode)host_round(formats[i]);
   }
   PFN_vkDestroyDevice destroy_device=(PFN_vkDestroyDevice)vkGetDeviceProcAddr(dev,"vkDestroyDevice");
   if(!destroy_device)return 2;
   destroy_device(dev,NULL);printf("rgb8_family_probe=%s checked=%u errors=%u\n",errors?"FAIL":"PASS",checked,errors);
   return errors?1:0;
}
