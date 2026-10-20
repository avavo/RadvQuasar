/* SPDX-License-Identifier: MIT */
#define QUASAR_IMAGE_MEMORY_NO_MAIN
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#include "vk-image-memory-probe.c"
#pragma clang diagnostic pop
static uint8_t *load(const char *path,size_t *bytes)
{
   FILE *f=fopen(path,"rb");if(!f)exit(2);
   if(fseek(f,0,SEEK_END)||ftell(f)<=0)exit(2);
   *bytes=(size_t)ftell(f);rewind(f);uint8_t *data=malloc(*bytes);
   if(!data||fread(data,1,*bytes,f)!=*bytes)exit(2);fclose(f);return data;
}
int main(int argc,char **argv)
{
   if(argc!=6)return 2;
   size_t bytes,reference_bytes;
   uint8_t *data=load(argv[3],&bytes),*expected=load(argv[4],&reference_bytes);
   if(bytes!=reference_bytes||bytes%32||bytes>16*1024*1024)return 2;
   uint32_t count=(uint32_t)(bytes/32);
   spv_dir=argv[2];init_vulkan(argv[1]);
#define LOAD_EXTRA(n) n=(PFN_##n)vkGetDeviceProcAddr(dev,#n);if(!n)return 2;
   EXTRA_FUNCS(LOAD_EXTRA)
#undef LOAD_EXTRA
   PFN_vkCreateComputePipelines create=(PFN_vkCreateComputePipelines)vkGetDeviceProcAddr(dev,"vkCreateComputePipelines");
   PFN_vkCmdDispatch dispatch=(PFN_vkCmdDispatch)vkGetDeviceProcAddr(dev,"vkCmdDispatch");
   if(!create||!dispatch)return 2;
   Buf input=buf_new(bytes+512,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
   Buf output=buf_new(bytes+512,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
   memset(input.map,0xa5,input.size);memset(output.map,0xa5,output.size);memcpy(input.map+256,data,bytes);
   VkDescriptorSetLayoutBinding bindings[2];
   for(unsigned i=0;i<2;i++)bindings[i]=(VkDescriptorSetLayoutBinding){i,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL};
   VkDescriptorSetLayoutCreateInfo di={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,.bindingCount=2,.pBindings=bindings};
   VkDescriptorSetLayout layout;VKC(vkCreateDescriptorSetLayout(dev,&di,NULL,&layout));
   VkPushConstantRange range={VK_SHADER_STAGE_COMPUTE_BIT,0,4};
   VkPipelineLayoutCreateInfo li={.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,.setLayoutCount=1,.pSetLayouts=&layout,.pushConstantRangeCount=1,.pPushConstantRanges=&range};
   VkPipelineLayout pipeline_layout;VKC(vkCreatePipelineLayout(dev,&li,NULL,&pipeline_layout));
   VkDescriptorPoolSize pool_size={VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,2};
   VkDescriptorPoolCreateInfo pi={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,.maxSets=1,.poolSizeCount=1,.pPoolSizes=&pool_size};
   VkDescriptorPool pool;VKC(vkCreateDescriptorPool(dev,&pi,NULL,&pool));
   VkDescriptorSetAllocateInfo ai={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,.descriptorPool=pool,.descriptorSetCount=1,.pSetLayouts=&layout};
   VkDescriptorSet set;VKC(vkAllocateDescriptorSets(dev,&ai,&set));
   VkDescriptorBufferInfo info[2]={{input.buf,256,bytes},{output.buf,256,bytes}};
   VkWriteDescriptorSet writes[2];
   for(unsigned i=0;i<2;i++)writes[i]=(VkWriteDescriptorSet){.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=set,.dstBinding=i,.descriptorCount=1,.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,.pBufferInfo=&info[i]};
   vkUpdateDescriptorSets(dev,2,writes,0,NULL);
   VkComputePipelineCreateInfo ci={.sType=VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
      .stage={.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_COMPUTE_BIT,.module=shader("encoder"),.pName="main"},.layout=pipeline_layout};
   VkPipeline pipeline;VKC(create(dev,VK_NULL_HANDLE,1,&ci,NULL,&pipeline));
   VkCommandBuffer cb=cb_begin();
   VkMemoryBarrier before={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_HOST_WRITE_BIT,.dstAccessMask=VK_ACCESS_SHADER_READ_BIT};
   vkCmdPipelineBarrier(cb,VK_PIPELINE_STAGE_HOST_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,0,1,&before,0,NULL,0,NULL);
   vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_COMPUTE,pipeline);
   vkCmdBindDescriptorSets(cb,VK_PIPELINE_BIND_POINT_COMPUTE,pipeline_layout,0,1,&set,0,NULL);
   vkCmdPushConstants(cb,pipeline_layout,VK_SHADER_STAGE_COMPUTE_BIT,0,4,&count);
   dispatch(cb,(count+63)/64,1,1);
   VkMemoryBarrier after={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_SHADER_WRITE_BIT,.dstAccessMask=VK_ACCESS_HOST_READ_BIT};
   vkCmdPipelineBarrier(cb,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,1,&after,0,NULL,0,NULL);
   finish(cb);
   size_t wrong=0,guards=0;
   for(size_t i=0;i<bytes;i++)wrong+=output.map[256+i]!=expected[i];
   for(size_t i=0;i<256;i++)guards+=output.map[i]!=0xa5||output.map[256+bytes+i]!=0xa5;
   FILE *dump=fopen(argv[5],"wb");if(!dump||fwrite(output.map+256,1,bytes,dump)!=bytes)return 2;fclose(dump);
   printf("bc6_astc_hdr_compute=%s cases=%u wrong_bytes=%zu guard_violations=%zu encoder_gpu_tested=1 hdr_sampling_tested=0 integrated_driver=0\n",wrong||guards?"FAIL":"PASS",count,wrong,guards);
   return wrong||guards?1:0;
}
