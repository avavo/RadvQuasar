#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#define QUASAR_IMAGE_MEMORY_NO_MAIN
#include "vk-image-memory-probe.c"
#pragma clang diagnostic pop

static VKAPI_ATTR VkBool32 VKAPI_CALL
debug_message(VkDebugUtilsMessageSeverityFlagBitsEXT severity, VkDebugUtilsMessageTypeFlagsEXT type,
              const VkDebugUtilsMessengerCallbackDataEXT *message, void *data)
{
   (void)severity;(void)type;(void)data;
   printf("driver_debug=%s\n",message->pMessage);
   return VK_FALSE;
}

static VKAPI_ATTR VkBool32 VKAPI_CALL
debug_report(VkDebugReportFlagsEXT flags, VkDebugReportObjectTypeEXT type, uint64_t object,
              size_t location, int32_t code, const char *layer, const char *message, void *data)
{
   (void)flags;(void)type;(void)object;(void)location;(void)code;(void)layer;(void)data;
   printf("driver_report=%s\n",message);
   return VK_FALSE;
}

static VkPipeline
raster_pipeline(VkRenderPass rp, unsigned variant, bool reference, bool swizzle)
{
   bool geometry = variant >= 2;
   const char *vertex = geometry ? "raster-base.vert" : reference ? "raster-reference.vert" :
      variant == 0 ? "raster-index.vert" : "raster-mask.vert";
   const char *gs = reference ? "raster-reference.geom" : variant == 2 ? "raster-pass.geom" :
      variant == 3 ? "raster-pass-mask.geom" : "raster-mask.geom";
   VkPipelineShaderStageCreateInfo stages[3] = {
      {.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_VERTEX_BIT,.module=shader(vertex),.pName="main"},
      {.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=geometry ? VK_SHADER_STAGE_GEOMETRY_BIT : VK_SHADER_STAGE_FRAGMENT_BIT,
       .module=shader(geometry ? gs : "raster-color.frag"),.pName="main"},
   };
   if (geometry)
      stages[2]=(VkPipelineShaderStageCreateInfo){.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
         .stage=VK_SHADER_STAGE_FRAGMENT_BIT,.module=shader("raster-color.frag"),.pName="main"};
   VkPipelineVertexInputStateCreateInfo vi={.sType=VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
   VkPipelineInputAssemblyStateCreateInfo ia={.sType=VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
      .topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
   VkViewport viewports[2]={{0,0,32,64,0,1},{32,0,32,64,0,1}};
   VkRect2D scissors[2]={{{0,0},{32,64}},{{32,0},{32,64}}};
   VkViewportSwizzleNV rows[2]={
      {VK_VIEWPORT_COORDINATE_SWIZZLE_POSITIVE_X_NV,VK_VIEWPORT_COORDINATE_SWIZZLE_POSITIVE_Y_NV,
       VK_VIEWPORT_COORDINATE_SWIZZLE_POSITIVE_Z_NV,VK_VIEWPORT_COORDINATE_SWIZZLE_POSITIVE_W_NV},
      {VK_VIEWPORT_COORDINATE_SWIZZLE_POSITIVE_Y_NV,VK_VIEWPORT_COORDINATE_SWIZZLE_NEGATIVE_X_NV,
       VK_VIEWPORT_COORDINATE_SWIZZLE_POSITIVE_Z_NV,VK_VIEWPORT_COORDINATE_SWIZZLE_POSITIVE_W_NV}};
   VkPipelineViewportSwizzleStateCreateInfoNV sw={.sType=VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_SWIZZLE_STATE_CREATE_INFO_NV,
      .viewportCount=2,.pViewportSwizzles=rows};
   VkPipelineViewportStateCreateInfo vp={.sType=VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
      .pNext=swizzle&&!reference ? &sw : NULL,.viewportCount=2,.pViewports=viewports,.scissorCount=2,.pScissors=scissors};
   VkPipelineRasterizationStateCreateInfo rs={.sType=VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
      .polygonMode=VK_POLYGON_MODE_FILL,.cullMode=VK_CULL_MODE_NONE,.frontFace=VK_FRONT_FACE_COUNTER_CLOCKWISE,.lineWidth=1};
   VkPipelineMultisampleStateCreateInfo ms={.sType=VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
      .rasterizationSamples=VK_SAMPLE_COUNT_1_BIT};
   VkPipelineColorBlendAttachmentState attachment={.colorWriteMask=15};
   VkPipelineColorBlendStateCreateInfo blend={.sType=VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
      .attachmentCount=1,.pAttachments=&attachment};
   VkGraphicsPipelineCreateInfo info={.sType=VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
      .stageCount=geometry?3:2,.pStages=stages,.pVertexInputState=&vi,.pInputAssemblyState=&ia,.pViewportState=&vp,
      .pRasterizationState=&rs,.pMultisampleState=&ms,.pColorBlendState=&blend,.layout=playout,.renderPass=rp};
   VkPipeline pipeline;
   VKC(vkCreateGraphicsPipelines(dev,VK_NULL_HANDLE,1,&info,NULL,&pipeline));
   return pipeline;
}

static void
render(unsigned variant, unsigned viewport, bool swizzle, bool reference, Buf *readback)
{
   Target target=target_begin(VK_FORMAT_R8G8B8A8_UNORM,64,64);
   VkPipeline pipeline=raster_pipeline(target.rp,variant,reference,swizzle);
   vkCmdBindPipeline(target.cb,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline);
   float constants[16]={1,0,0,1};
   constants[12]=0.5f;constants[13]=viewport;constants[14]=swizzle;constants[15]=1;
   vkCmdPushConstants(target.cb,playout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_GEOMETRY_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,
      0,sizeof(constants),constants);
   vkCmdDraw(target.cb,3,1,0,0);
   vkCmdEndRenderPass(target.cb);finish(target.cb);
   read_image(&target.rt,readback,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
   vkDestroyPipeline(dev,pipeline,NULL);vkDestroyFramebuffer(dev,target.fb,NULL);
   vkDestroyRenderPass(dev,target.rp,NULL);drop_image(&target.rt);
}

int main(int argc,char **argv)
{
   if(argc!=4&&argc!=5)return 2;
   if(argc==5&&strcmp(argv[4],"vs-only"))return 2;
   setvbuf(stdout,NULL,_IONBF,0);spv_dir=argv[2];
   const char *extensions[]={VK_NV_GEOMETRY_SHADER_PASSTHROUGH_EXTENSION_NAME,
      VK_NV_VIEWPORT_ARRAY_2_EXTENSION_NAME,VK_NV_VIEWPORT_SWIZZLE_EXTENSION_NAME};
   VkPhysicalDeviceVulkan12Features features={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
      .shaderOutputViewportIndex=VK_TRUE};
   feats.geometryShader=VK_TRUE;feats.multiViewport=VK_TRUE;
   probe_api_version=VK_API_VERSION_1_3;probe_device_extensions=extensions;
   probe_device_extension_count=ARRAY_LEN(extensions);probe_device_features=&features;
   const char *instance_extensions[]={VK_EXT_DEBUG_UTILS_EXTENSION_NAME,VK_EXT_DEBUG_REPORT_EXTENSION_NAME};
   probe_instance_extensions=instance_extensions;probe_instance_extension_count=2;
   init_vulkan(argv[1]);
   PFN_vkCreateDebugUtilsMessengerEXT create_debug=(PFN_vkCreateDebugUtilsMessengerEXT)gipa(inst,"vkCreateDebugUtilsMessengerEXT");
   VkDebugUtilsMessengerCreateInfoEXT debug_info={.sType=VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,
      .messageSeverity=VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT|VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT,
      .messageType=VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT|VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT,
      .pfnUserCallback=debug_message};
   VkDebugUtilsMessengerEXT messenger;VKC(create_debug(inst,&debug_info,NULL,&messenger));
   PFN_vkCreateDebugReportCallbackEXT create_report=(PFN_vkCreateDebugReportCallbackEXT)gipa(inst,"vkCreateDebugReportCallbackEXT");
   VkDebugReportCallbackCreateInfoEXT report_info={.sType=VK_STRUCTURE_TYPE_DEBUG_REPORT_CALLBACK_CREATE_INFO_EXT,
      .flags=VK_DEBUG_REPORT_ERROR_BIT_EXT|VK_DEBUG_REPORT_WARNING_BIT_EXT,.pfnCallback=debug_report};
   VkDebugReportCallbackEXT report;VKC(create_report(inst,&report_info,NULL,&report));
#define LOAD_EXTRA(n) n=(PFN_##n)vkGetDeviceProcAddr(dev,#n);if(!n)return 2;
   EXTRA_FUNCS(LOAD_EXTRA)
#undef LOAD_EXTRA
   PFN_vkDestroyPipelineLayout destroy_layout=(PFN_vkDestroyPipelineLayout)vkGetDeviceProcAddr(dev,"vkDestroyPipelineLayout");
   destroy_layout(dev,playout,NULL);
   VkPushConstantRange range={VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_GEOMETRY_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,64};
   VkPipelineLayoutCreateInfo layout={.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
      .pushConstantRangeCount=1,.pPushConstantRanges=&range};
   VKC(vkCreatePipelineLayout(dev,&layout,NULL,&playout));
   Buf expected=buf_new(64*64*4+512,0),actual=buf_new(64*64*4+512,0);
   unsigned cases=0,errors=0;
   for(unsigned variant=0;variant<(argc==5?2u:5u);variant++)for(unsigned viewport=0;viewport<2;viewport++)for(unsigned swizzle=0;swizzle<2;swizzle++){
      render(variant,viewport,swizzle,true,&expected);render(variant,viewport,swizzle,false,&actual);
      unsigned wrong=0,coverage=0;uint32_t hash=2166136261u;
      for(unsigned i=0;i<64*64*4;i++){
         wrong+=expected.map[256+i]!=actual.map[256+i];hash=(hash^actual.map[256+i])*16777619u;
      }
      for(unsigned i=0;i<64*64;i++)coverage+=expected.map[256+i*4]==255;
      wrong+=coverage<40||coverage>800;
      for(unsigned i=0;i<256;i++)wrong+=actual.map[i]!=0xa5||actual.map[256+64*64*4+i]!=0xa5||
         expected.map[i]!=0xa5||expected.map[256+64*64*4+i]!=0xa5;
      char path[512];snprintf(path,sizeof(path),"%s/case-%u-%u-%u.rgba",argv[3],variant,viewport,swizzle);
      FILE *file=fopen(path,"wb");if(!file||fwrite(actual.map+256,1,64*64*4,file)!=64*64*4)return 2;fclose(file);
      snprintf(path,sizeof(path),"%s/reference-%u-%u-%u.rgba",argv[3],variant,viewport,swizzle);
      file=fopen(path,"wb");if(!file||fwrite(expected.map+256,1,64*64*4,file)!=64*64*4)return 2;fclose(file);
      printf("owned_raster_case variant=%u viewport=%u swizzle=%u coverage=%u hash=%08x wrong=%u\n",
         variant,viewport,swizzle,coverage,hash,wrong);
      cases++;errors+=wrong;
   }
   drop_buffer(&actual);drop_buffer(&expected);destroy_layout(dev,playout,NULL);vkDestroyDevice(dev,NULL);
   printf("owned_raster=%s cases=%u errors=%u\n",errors?"FAIL":"PASS",cases,errors);
   return errors?1:0;
}
