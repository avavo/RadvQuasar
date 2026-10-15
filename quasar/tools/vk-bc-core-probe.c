#define QUASAR_BCN_PATTERN_NO_MAIN
#include "vk-bcn-pattern-probe.c"

int main(int argc,char **argv)
{
   if(argc!=4)return 2;
   setvbuf(stdout,NULL,_IONBF,0);spv_dir=argv[2];probe_api_version=VK_API_VERSION_1_3;init_vulkan(argv[1]);
#define LOAD_CORE_EXTRA(name) name=(PFN_##name)vkGetDeviceProcAddr(dev,#name);if(!name)return 2;
   EXTRA_FUNCS(LOAD_CORE_EXTRA)
#undef LOAD_CORE_EXTRA
   PFN_vkCreateComputePipelines create_compute=(PFN_vkCreateComputePipelines)vkGetDeviceProcAddr(dev,"vkCreateComputePipelines");
   PFN_vkCmdDispatch dispatch=(PFN_vkCmdDispatch)vkGetDeviceProcAddr(dev,"vkCmdDispatch");
   VkDescriptorSetLayoutBinding bindings[2]={
      {0,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL},
      {1,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL}};
#ifdef QBC_CORE_TEXTURE
   bindings[0].descriptorType=VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
#endif
   VkDescriptorSetLayoutCreateInfo dsl_info={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,.bindingCount=2,.pBindings=bindings};
   VkDescriptorSetLayout set_layout;VKC(vkCreateDescriptorSetLayout(dev,&dsl_info,NULL,&set_layout));
   VkPushConstantRange push_range={VK_SHADER_STAGE_COMPUTE_BIT,0,4};
   VkPipelineLayoutCreateInfo layout_info={.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,.setLayoutCount=1,.pSetLayouts=&set_layout,.pushConstantRangeCount=1,.pPushConstantRanges=&push_range};
   VkPipelineLayout layout;VKC(vkCreatePipelineLayout(dev,&layout_info,NULL,&layout));
   VkDescriptorPoolSize sizes[2]={{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,2},{VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,1}};
   VkDescriptorPoolCreateInfo pool_info={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,.maxSets=1,.poolSizeCount=2,.pPoolSizes=sizes};
   VkDescriptorPool pool;VKC(vkCreateDescriptorPool(dev,&pool_info,NULL,&pool));
   VkDescriptorSetAllocateInfo allocation={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,.descriptorPool=pool,.descriptorSetCount=1,.pSetLayouts=&set_layout};
   VkDescriptorSet set;VKC(vkAllocateDescriptorSets(dev,&allocation,&set));
   const uint32_t count=1024;
   Buf input=buf_new(count*16+512,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
   Buf output=buf_new(count*256+512,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
   VkDescriptorBufferInfo buffers[2]={{input.buf,256,count*16},{output.buf,256,count*256}};
   VkWriteDescriptorSet writes[2]={0};
   for(unsigned i=0;i<2;i++)writes[i]=(VkWriteDescriptorSet){.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=set,.dstBinding=i,.descriptorCount=1,.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,.pBufferInfo=&buffers[i]};
#ifdef QBC_CORE_TEXTURE
   Img texture=img_new(VK_FORMAT_R32G32B32A32_UINT,32,32,1,1,VK_SAMPLE_COUNT_1_BIT,U_TEX);
   VkImageViewCreateInfo image_view_info={.sType=VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,.image=texture.img,.viewType=VK_IMAGE_VIEW_TYPE_2D_ARRAY,
      .format=VK_FORMAT_R32G32B32A32_UINT,.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}};
   VkImageView image_view;VKC(vkCreateImageView(dev,&image_view_info,NULL,&image_view));
   VkDescriptorImageInfo image_descriptor={.imageView=image_view,.imageLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
   writes[0].descriptorType=VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;writes[0].pBufferInfo=NULL;writes[0].pImageInfo=&image_descriptor;
#endif
   vkUpdateDescriptorSets(dev,2,writes,0,NULL);
   VkShaderModule module=shader("quasar-bc-core.comp");
   unsigned errors=0;
   for(uint32_t codec=4;codec<=6;codec++){
      VkFormat format=codec==4?VK_FORMAT_BC6H_UFLOAT_BLOCK:codec==5?VK_FORMAT_BC6H_SFLOAT_BLOCK:VK_FORMAT_BC7_UNORM_BLOCK;
      rng_state=0x12345678;
      for(unsigned i=0;i<count;i++)make_block(input.map+256+i*16,format,i);
#ifdef QBC_CORE_TEXTURE
      VkCommandBuffer upload=cb_begin();
      barrier(upload,&texture,codec==4?VK_IMAGE_LAYOUT_UNDEFINED:VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
      VkBufferImageCopy copy={.bufferOffset=256,.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={32,32,1}};
      vkCmdCopyBufferToImage(upload,input.buf,texture.img,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);
      barrier(upload,&texture,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);finish(upload);
#endif
      memset(output.map,0xa5,output.size);
      VkSpecializationMapEntry map={0,0,4};VkSpecializationInfo specialization={1,&map,4,&codec};
      VkComputePipelineCreateInfo create={.sType=VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
         .stage={.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_COMPUTE_BIT,.module=module,.pName="main",.pSpecializationInfo=&specialization},.layout=layout};
      VkPipeline pipeline;VKC(create_compute(dev,VK_NULL_HANDLE,1,&create,NULL,&pipeline));
      VkCommandBuffer cb=cb_begin();vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_COMPUTE,pipeline);
      vkCmdBindDescriptorSets(cb,VK_PIPELINE_BIND_POINT_COMPUTE,layout,0,1,&set,0,NULL);
      vkCmdPushConstants(cb,layout,VK_SHADER_STAGE_COMPUTE_BIT,0,4,&count);dispatch(cb,32,1,1);finish(cb);
      uint32_t *values=(uint32_t *)(output.map+256);unsigned wrong=0;
      for(unsigned block=0;block<count;block++){
         uint16_t half[64];uint8_t unorm[64];
         if(codec<6)decompress_rgb_fp16_block(4,4,input.map+256+block*16,half,32,codec==5);
         else decompress_rgba_unorm_block(4,4,input.map+256+block*16,unorm,16);
         for(unsigned i=0;i<64;i++){
            uint32_t expected=codec==6?unorm[i]:(i%4==3?0x3c00:half[i]);
            if(values[block*64+i]!=expected){
               if(wrong<8){uint32_t words[4];memcpy(words,input.map+256+block*16,16);printf("core_mismatch codec=%u block=%u component=%u actual=%x expected=%x words=%08x,%08x,%08x,%08x\n",codec,block,i,values[block*64+i],expected,words[0],words[1],words[2],words[3]);}
               wrong++;
            }
         }
      }
      for(unsigned i=0;i<256;i++)wrong+=output.map[i]!=0xa5||output.map[256+count*256+i]!=0xa5;
      char path[512];snprintf(path,sizeof(path),"%s/core-%u-input.bin",argv[3],codec);FILE *file=fopen(path,"wb");if(!file)return 2;fwrite(input.map+256,1,count*16,file);fclose(file);
      snprintf(path,sizeof(path),"%s/core-%u-output.bin",argv[3],codec);file=fopen(path,"wb");if(!file)return 2;fwrite(output.map+256,1,count*256,file);fclose(file);
      printf("bc_core=%s codec=%u blocks=%u wrong=%u\n",wrong?"FAIL":"PASS",codec,count,wrong);errors+=wrong;
      vkDestroyPipeline(dev,pipeline,NULL);
   }
   return errors?1:0;
}
