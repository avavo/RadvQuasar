#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#define QUASAR_IMAGE_MEMORY_NO_MAIN
#include "vk-image-memory-probe.c"
#pragma clang diagnostic pop

static PFN_vkCmdSetRasterizationStreamEXT set_stream;
static PFN_vkCmdSetExtraPrimitiveOverestimationSizeEXT set_extra;
static PFN_vkCmdExecuteCommands execute_commands;

static VkPipeline optional_pipeline(VkRenderPass rp,unsigned flags,VkConservativeRasterizationModeEXT mode)
{
   VkPipelineShaderStageCreateInfo stages[]={
      {.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_VERTEX_BIT,.module=shader("fstri.vert"),.pName="main"},
      {.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_GEOMETRY_BIT,.module=shader("optional-stream0.geom"),.pName="main"},
      {.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_FRAGMENT_BIT,.module=shader("perf-solid.frag"),.pName="main"}};
   VkPipelineVertexInputStateCreateInfo vi={.sType=VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
   VkPipelineInputAssemblyStateCreateInfo ia={.sType=VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
   VkPipelineViewportStateCreateInfo vp={.sType=VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,.viewportCount=1,.scissorCount=1};
   VkPipelineRasterizationConservativeStateCreateInfoEXT cr={.sType=VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_CONSERVATIVE_STATE_CREATE_INFO_EXT,
      .conservativeRasterizationMode=mode,.extraPrimitiveOverestimationSize=0};
   VkPipelineRasterizationStateStreamCreateInfoEXT stream={.sType=VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_STREAM_CREATE_INFO_EXT,
      .pNext=&cr,.rasterizationStream=0};
   VkPipelineRasterizationStateCreateInfo rs={.sType=VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
      .pNext=&stream,.polygonMode=VK_POLYGON_MODE_FILL,.cullMode=VK_CULL_MODE_NONE,.frontFace=VK_FRONT_FACE_COUNTER_CLOCKWISE,.lineWidth=1};
   VkPipelineMultisampleStateCreateInfo ms={.sType=VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,.rasterizationSamples=VK_SAMPLE_COUNT_1_BIT};
   VkPipelineColorBlendAttachmentState blend={.colorWriteMask=15};
   VkPipelineColorBlendStateCreateInfo bs={.sType=VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,.attachmentCount=1,.pAttachments=&blend};
   VkDynamicState dynamics[4]={VK_DYNAMIC_STATE_VIEWPORT,VK_DYNAMIC_STATE_SCISSOR};unsigned n=2;
   if(flags&1)dynamics[n++]=VK_DYNAMIC_STATE_RASTERIZATION_STREAM_EXT;
   if(flags&2)dynamics[n++]=VK_DYNAMIC_STATE_EXTRA_PRIMITIVE_OVERESTIMATION_SIZE_EXT;
   VkPipelineDynamicStateCreateInfo ds={.sType=VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,.dynamicStateCount=n,.pDynamicStates=dynamics};
   VkGraphicsPipelineCreateInfo ci={.sType=VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,.stageCount=ARRAY_LEN(stages),.pStages=stages,
      .pVertexInputState=&vi,.pInputAssemblyState=&ia,.pViewportState=&vp,.pRasterizationState=&rs,.pMultisampleState=&ms,
      .pColorBlendState=&bs,.pDynamicState=&ds,.layout=playout,.renderPass=rp};
   VkPipeline pipeline;VKC(vkCreateGraphicsPipelines(dev,VK_NULL_HANDLE,1,&ci,NULL,&pipeline));return pipeline;
}

static void draw(VkCommandBuffer cb,VkPipeline pipeline,unsigned flags)
{
   if(flags&1)set_stream(cb,0);
   if(flags&2)set_extra(cb,0);
   vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline);rect(cb,0,0,64,64);
   push_color(cb,1,0,0,1,0.5f);vkCmdDraw(cb,3,1,0,0);
}

int main(int argc,char **argv)
{
   if(argc!=3&&argc!=4)return 2;setvbuf(stdout,NULL,_IONBF,0);spv_dir=argv[2];
   bool baseline=argc==4&&!strcmp(argv[3],"baseline");
   const char *exts[]={VK_EXT_TRANSFORM_FEEDBACK_EXTENSION_NAME,VK_EXT_CONSERVATIVE_RASTERIZATION_EXTENSION_NAME,VK_EXT_EXTENDED_DYNAMIC_STATE_3_EXTENSION_NAME};
   VkPhysicalDeviceTransformFeedbackFeaturesEXT tf={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TRANSFORM_FEEDBACK_FEATURES_EXT,.transformFeedback=VK_TRUE,.geometryStreams=VK_TRUE};
   VkPhysicalDeviceExtendedDynamicState3FeaturesEXT eds={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTENDED_DYNAMIC_STATE_3_FEATURES_EXT,
      .pNext=&tf,.extendedDynamicState3RasterizationStream=!baseline,.extendedDynamicState3ExtraPrimitiveOverestimationSize=!baseline};
   feats.geometryShader=VK_TRUE;probe_api_version=VK_API_VERSION_1_3;probe_device_extensions=exts;
   probe_device_extension_count=ARRAY_LEN(exts);probe_device_features=&eds;init_vulkan(argv[1]);
#define LOAD_EXTRA(n) n=(PFN_##n)vkGetDeviceProcAddr(dev,#n);if(!n)return 2;
   EXTRA_FUNCS(LOAD_EXTRA)
#undef LOAD_EXTRA
   set_stream=(PFN_vkCmdSetRasterizationStreamEXT)vkGetDeviceProcAddr(dev,"vkCmdSetRasterizationStreamEXT");
   set_extra=(PFN_vkCmdSetExtraPrimitiveOverestimationSizeEXT)vkGetDeviceProcAddr(dev,"vkCmdSetExtraPrimitiveOverestimationSizeEXT");
   execute_commands=(PFN_vkCmdExecuteCommands)vkGetDeviceProcAddr(dev,"vkCmdExecuteCommands");
   if(!baseline&&(!set_stream||!set_extra||!execute_commands))return 2;
   PFN_vkGetPhysicalDeviceProperties2 gp=(PFN_vkGetPhysicalDeviceProperties2)gipa(inst,"vkGetPhysicalDeviceProperties2");
   VkPhysicalDeviceTransformFeedbackPropertiesEXT tp={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TRANSFORM_FEEDBACK_PROPERTIES_EXT};
   VkPhysicalDeviceConservativeRasterizationPropertiesEXT cp={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_CONSERVATIVE_RASTERIZATION_PROPERTIES_EXT,.pNext=&tp};
   VkPhysicalDeviceProperties2 properties={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,.pNext=&cp};gp(phys,&properties);
   printf("optional_limits rasterization_stream_select=%u max_extra=%.9g extra_granularity=%.9g\n",tp.transformFeedbackRasterizationStreamSelect,cp.maxExtraPrimitiveOverestimationSize,cp.extraPrimitiveOverestimationSizeGranularity);
   if(tp.transformFeedbackRasterizationStreamSelect||cp.maxExtraPrimitiveOverestimationSize!=0)return 2;
   Img color=img_new(VK_FORMAT_R8G8B8A8_UNORM,64,64,1,1,VK_SAMPLE_COUNT_1_BIT,U_RT);
   VkRenderPass rp=rp_new(&(RpDesc){.ncolor=1,.color={color.fmt}});VkFramebuffer fb=fb_new(rp,1,&color.view,64,64);
   Buf rb=buf_new(64*64*4+96,0);uint8_t reference[64*64*4];unsigned wrong=0,cases=0,coverage[3]={0};
   for(unsigned mode=0;mode<3;++mode)for(unsigned secondary=0;secondary<(baseline?1u:2u);++secondary)
   for(unsigned flags=0;flags<(baseline?1u:4u);++flags){
      VkPipeline pipeline=optional_pipeline(rp,flags,(VkConservativeRasterizationModeEXT)mode);
      memset(rb.map,0xa5,(size_t)rb.size);VkCommandBuffer cb=cb_begin(),child=VK_NULL_HANDLE;
      VkClearValue clear={.color={{0,0,0,1}}};
      if(!secondary){rp_begin(cb,rp,fb,64,64,1,&clear);draw(cb,pipeline,flags);}
      else{
         VkCommandBufferAllocateInfo ai={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,.commandPool=cpool,.level=VK_COMMAND_BUFFER_LEVEL_SECONDARY,.commandBufferCount=1};
         VKC(vkAllocateCommandBuffers(dev,&ai,&child));
         VkCommandBufferInheritanceInfo inherit={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_INHERITANCE_INFO,.renderPass=rp,.framebuffer=fb};
         VkCommandBufferBeginInfo bi={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,.flags=VK_COMMAND_BUFFER_USAGE_RENDER_PASS_CONTINUE_BIT,.pInheritanceInfo=&inherit};
         VKC(vkBeginCommandBuffer(child,&bi));draw(child,pipeline,flags);VKC(vkEndCommandBuffer(child));
         VkRenderPassBeginInfo begin={.sType=VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,.renderPass=rp,.framebuffer=fb,.renderArea={{0,0},{64,64}},.clearValueCount=1,.pClearValues=&clear};
         vkCmdBeginRenderPass(cb,&begin,VK_SUBPASS_CONTENTS_SECONDARY_COMMAND_BUFFERS);execute_commands(cb,1,&child);
      }
      vkCmdEndRenderPass(cb);
      VkBufferImageCopy region={.bufferOffset=48,.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={64,64,1}};
      vkCmdCopyImageToBuffer(cb,color.img,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,rb.buf,1,&region);mem_barrier(cb);finish(cb);
      unsigned bad=0;uint32_t hash=2166136261u;
      for(unsigned i=0;i<sizeof(reference);++i){uint8_t v=rb.map[48+i];hash=(hash^v)*16777619u;
         if(!flags&&!secondary)reference[i]=v;else bad+=reference[i]!=v;}
      if(!flags&&!secondary){for(unsigned i=0;i<64*64;++i)coverage[mode]+=rb.map[48+4*i]==255;
         bad+=coverage[mode]<100||coverage[mode]>2000;}
      for(unsigned i=0;i<48;++i)bad+=rb.map[i]!=0xa5||rb.map[48+sizeof(reference)+i]!=0xa5;
      wrong+=bad;++cases;printf("optional_raster_case mode=%u flags=%u secondary=%u coverage=%u hash=%08x wrong=%u\n",mode,flags,secondary,coverage[mode],hash,bad);
      if(child)vkFreeCommandBuffers(dev,cpool,1,&child);vkDestroyPipeline(dev,pipeline,NULL);if(bad)goto done;
   }
   wrong+=coverage[1]<coverage[0]||coverage[2]>coverage[0];
done:
   drop_buffer(&rb);drop_image(&color);vkDestroyFramebuffer(dev,fb,NULL);vkDestroyRenderPass(dev,rp,NULL);vkDestroyDevice(dev,NULL);
   printf("optional_raster_probe=%s baseline=%u cases=%u errors=%u\n",wrong?"FAIL":"PASS",baseline,cases,wrong);return wrong?1:0;
}
