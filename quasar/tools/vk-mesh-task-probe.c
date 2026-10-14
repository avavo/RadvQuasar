#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#define QUASAR_RGB8_NO_MAIN
#include "vk-rgb8-probe.c"
#pragma clang diagnostic pop

static VkPipeline mesh_pipeline(VkRenderPass rp,bool task)
{
   VkPipelineShaderStageCreateInfo stages[3]={
      {.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_TASK_BIT_EXT,
       .module=task?shader("compat6.task"):VK_NULL_HANDLE,.pName="main"},
      {.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_MESH_BIT_EXT,
       .module=shader(task?"compat6-task.mesh":"compat6.mesh"),.pName="main"},
      {.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_FRAGMENT_BIT,
       .module=shader("compat6-mesh.frag"),.pName="main"},
   };
   VkPipelineViewportStateCreateInfo vp={.sType=VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
      .viewportCount=1,.scissorCount=1};
   VkPipelineRasterizationStateCreateInfo rs={.sType=VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
      .polygonMode=VK_POLYGON_MODE_FILL,.cullMode=VK_CULL_MODE_NONE,.frontFace=VK_FRONT_FACE_COUNTER_CLOCKWISE,.lineWidth=1};
   VkPipelineMultisampleStateCreateInfo ms={.sType=VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
      .rasterizationSamples=VK_SAMPLE_COUNT_1_BIT};
   VkPipelineColorBlendAttachmentState blend={.colorWriteMask=15};
   VkPipelineColorBlendStateCreateInfo bs={.sType=VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
      .attachmentCount=1,.pAttachments=&blend};
   const VkDynamicState dynamics[]={VK_DYNAMIC_STATE_VIEWPORT,VK_DYNAMIC_STATE_SCISSOR};
   VkPipelineDynamicStateCreateInfo ds={.sType=VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
      .dynamicStateCount=ARRAY_LEN(dynamics),.pDynamicStates=dynamics};
   VkGraphicsPipelineCreateInfo ci={.sType=VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
      .stageCount=task?3:2,.pStages=stages+(task?0:1),.pViewportState=&vp,.pRasterizationState=&rs,
      .pMultisampleState=&ms,.pColorBlendState=&bs,.pDynamicState=&ds,.layout=playout,.renderPass=rp};
   VkPipeline pipeline;VKC(vkCreateGraphicsPipelines(dev,VK_NULL_HANDLE,1,&ci,NULL,&pipeline));return pipeline;
}

int main(int argc,char **argv)
{
   if(argc!=4)return 2;setvbuf(stdout,NULL,_IONBF,0);spv_dir=argv[2];
   const bool task=!strcmp(argv[3],"task");
   const char *extensions[]={VK_EXT_MESH_SHADER_EXTENSION_NAME};
   VkPhysicalDeviceVulkan12Features v12={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,.drawIndirectCount=VK_TRUE};
   VkPhysicalDeviceVulkan11Features v11={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES,
      .pNext=&v12,.shaderDrawParameters=VK_TRUE};
   VkPhysicalDeviceMeshShaderFeaturesEXT features={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MESH_SHADER_FEATURES_EXT,
      .pNext=&v11,.taskShader=task,.meshShader=VK_TRUE};
   feats.multiDrawIndirect=VK_TRUE;
   probe_api_version=VK_API_VERSION_1_3;probe_device_extensions=extensions;probe_device_extension_count=1;
   probe_device_features=&features;init_vulkan(argv[1]);
#define LOAD_EXTRA(n) n=(PFN_##n)vkGetDeviceProcAddr(dev,#n);if(!n)return 2;
   EXTRA_FUNCS(LOAD_EXTRA)
#undef LOAD_EXTRA
   PFN_vkCmdDrawMeshTasksEXT direct=(PFN_vkCmdDrawMeshTasksEXT)vkGetDeviceProcAddr(dev,"vkCmdDrawMeshTasksEXT");
   PFN_vkCmdDrawMeshTasksIndirectEXT indirect=(PFN_vkCmdDrawMeshTasksIndirectEXT)vkGetDeviceProcAddr(dev,"vkCmdDrawMeshTasksIndirectEXT");
   PFN_vkCmdDrawMeshTasksIndirectCountEXT counted=(PFN_vkCmdDrawMeshTasksIndirectCountEXT)vkGetDeviceProcAddr(dev,"vkCmdDrawMeshTasksIndirectCountEXT");
   PFN_vkCmdUpdateBuffer update=(PFN_vkCmdUpdateBuffer)vkGetDeviceProcAddr(dev,"vkCmdUpdateBuffer");
   if(!direct||!indirect||!counted||!update)return 2;
   Img color=img_new(VK_FORMAT_R8G8B8A8_UNORM,32,32,1,1,VK_SAMPLE_COUNT_1_BIT,U_RT);
   VkRenderPass rp=rp_new(&(RpDesc){.ncolor=1,.color={color.fmt}});
   VkFramebuffer fb=fb_new(rp,1,&color.view,32,32);VkPipeline pipeline=mesh_pipeline(rp,task);
   VkDrawMeshTasksIndirectCommandEXT commands[3]={{1,1,1},{1,1,1},{1,1,1}};
   Buf draws=buf_data(VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT,commands,sizeof(commands));
   Buf counter=buf_new(4,VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT),rb=buf_new(32*32*4+96,0);
   unsigned wrong=0,cases=0;
   for(unsigned mode=0;mode<5;++mode)for(unsigned round=0;round<9;++round){
      uint32_t count=round%3==0?0:round%3==1?1:3;
      memcpy(counter.map,&count,4);memset(rb.map,0xa5,(size_t)rb.size);
      VkCommandBuffer cb=cb_begin();
      if(mode==4){
         uint32_t sentinel=0;memcpy(counter.map,&sentinel,4);update(cb,counter.buf,0,4,&count);
         VkMemoryBarrier barrier={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,
            .dstAccessMask=VK_ACCESS_INDIRECT_COMMAND_READ_BIT};
         vkCmdPipelineBarrier(cb,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_DRAW_INDIRECT_BIT,0,1,&barrier,0,NULL,0,NULL);
      }
      rp_begin(cb,rp,fb,32,32,1,&(VkClearValue){.color={{0,0,0,1}}});rect(cb,0,0,32,32);
      vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline);
      if(mode==0)direct(cb,count,1,1);
      else if(mode==1){if(count)indirect(cb,draws.buf,0,1,sizeof(commands[0]));else indirect(cb,draws.buf,0,0,sizeof(commands[0]));}
      else if(mode==2)indirect(cb,draws.buf,0,count,sizeof(commands[0]));
      else counted(cb,draws.buf,0,counter.buf,0,3,sizeof(commands[0]));
      vkCmdEndRenderPass(cb);
      VkBufferImageCopy region={.bufferOffset=48,.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={32,32,1}};
      vkCmdCopyImageToBuffer(cb,color.img,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,rb.buf,1,&region);mem_barrier(cb);finish(cb);
      unsigned id=mode==0||mode==1?0:count?count-1:0;
      unsigned grid_x=mode==0?count:1;
      uint8_t expected[4]={count?(uint8_t)(id==0?64:id==1?128:191):0,
         count?(uint8_t)(grid_x==1?64:grid_x==3?191:128):0,count?64:0,255};
      unsigned bad=0;for(unsigned pixel=0;pixel<32*32;++pixel)for(unsigned c=0;c<4;++c)
         bad+=rb.map[48+pixel*4+c]!=expected[c];
      for(unsigned j=0;j<48;++j)bad+=rb.map[j]!=0xa5||rb.map[48+32*32*4+j]!=0xa5;
      printf("mesh_task_case=%u mode=%u count=%u task=%u mismatches=%u\n",cases,mode,count,task,bad);
      wrong+=bad;++cases;if(bad)goto done;
   }
done:
   printf("mesh_task_probe=%s cases=%u task=%u errors=%u\n",wrong?"FAIL":"PASS",cases,task,wrong);
   release_buf(&draws);release_buf(&counter);release_buf(&rb);release_img(&color);
   vkDestroyPipeline(dev,pipeline,NULL);vkDestroyFramebuffer(dev,fb,NULL);vkDestroyRenderPass(dev,rp,NULL);
   return wrong?1:0;
}
