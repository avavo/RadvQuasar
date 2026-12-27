#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#define QUASAR_RGB8_NO_MAIN
#include "vk-rgb8-probe.c"
#pragma clang diagnostic pop

static VkPipeline mesh_pipeline(VkRenderPass rp,bool task,bool stress,bool tiles,bool multi)
{
   VkPipelineShaderStageCreateInfo stages[3]={
      {.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_TASK_BIT_EXT,
       .module=task?shader(multi?"compat10.task":stress?"compat7.task":"compat6.task"):VK_NULL_HANDLE,.pName="main"},
      {.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_MESH_BIT_EXT,
       .module=shader(multi?"compat10.mesh":tiles?(task?"compat9-task.mesh":"compat9.mesh"):stress?(task?"compat7.mesh":"compat8.mesh"):task?"compat6-task.mesh":"compat6.mesh"),.pName="main"},
      {.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_FRAGMENT_BIT,
       .module=shader(multi?"compat10.frag":tiles?"compat9.frag":stress?"compat7.frag":"compat6-mesh.frag"),.pName="main"},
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

static int stress_cases(PFN_vkCmdDrawMeshTasksEXT direct, PFN_vkCmdDrawMeshTasksIndirectEXT indirect,
                        PFN_vkCmdDrawMeshTasksIndirectCountEXT counted, bool task)
{
   Img color=img_new(VK_FORMAT_R8G8B8A8_UNORM,64,64,1,1,VK_SAMPLE_COUNT_1_BIT,U_RT);
   VkRenderPass rp=rp_new(&(RpDesc){.ncolor=1,.color={color.fmt}});
   VkFramebuffer fb=fb_new(rp,1,&color.view,64,64);VkPipeline pipeline=mesh_pipeline(rp,task,true,false,false);
   const VkDrawMeshTasksIndirectCommandEXT grids[]={{64,64,1},{16,16,16},{4096,1,1},
                                                    {8192,1,1},{32,32,8}};
   Buf draws=buf_new(sizeof(grids),VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT);
   memcpy(draws.map,grids,sizeof(grids));
   uint32_t one=1;Buf count=buf_data(VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT,&one,sizeof(one));
   Buf rb=buf_new(64*64*4+96,0); unsigned failures=0;
   for(unsigned g=0;g<ARRAY_LEN(grids);g++) for(unsigned mode=0;mode<3;mode++) {
      memset(rb.map,0xa5,(size_t)rb.size);VkCommandBuffer cb=cb_begin();
      rp_begin(cb,rp,fb,64,64,1,&(VkClearValue){.color={{0,0,0,1}}});rect(cb,0,0,64,64);
      vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline);
      if(mode==0)direct(cb,grids[g].groupCountX,grids[g].groupCountY,grids[g].groupCountZ);
      else if(mode==1)indirect(cb,draws.buf,g*sizeof(grids[0]),1,sizeof(grids[0]));
      else counted(cb,draws.buf,g*sizeof(grids[0]),count.buf,0,1,sizeof(grids[0]));
      vkCmdEndRenderPass(cb);
      VkBufferImageCopy region={.bufferOffset=48,.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={64,64,1}};
      vkCmdCopyImageToBuffer(cb,color.img,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,rb.buf,1,&region);mem_barrier(cb);finish(cb);
      unsigned bad=0,first=4096,last=0,white=0;
      for(unsigned i=0;i<64*64*4;i++)bad+=rb.map[48+i]!=255;
      for(unsigned i=0;i<4096;i++) if(rb.map[48+i*4]==255){if(first==4096)first=i;last=i;white++;}
      printf("mesh_task_stress mode=%u grid=%ux%ux%u mismatched_channels=%u white=%u first=%u last=%u\n",mode,
             grids[g].groupCountX,grids[g].groupCountY,grids[g].groupCountZ,bad,white,first,last);failures+=bad!=0;
   }
   release_buf(&draws);release_buf(&count);release_buf(&rb);release_img(&color);
   vkDestroyPipeline(dev,pipeline,NULL);vkDestroyFramebuffer(dev,fb,NULL);vkDestroyRenderPass(dev,rp,NULL);
   printf("mesh_task_stress=%s failures=%u\n",failures?"FAIL":"PASS",failures);return failures?1:0;
}

static int tile_cases(PFN_vkCmdDrawMeshTasksIndirectEXT indirect,
                      PFN_vkCmdDrawMeshTasksIndirectCountEXT counted, bool task)
{
   Img color=img_new(VK_FORMAT_R8G8B8A8_UNORM,48,16,1,1,VK_SAMPLE_COUNT_1_BIT,U_RT);
   VkRenderPass rp=rp_new(&(RpDesc){.ncolor=1,.color={color.fmt}});
   VkFramebuffer fb=fb_new(rp,1,&color.view,48,16);
   VkPipeline pipeline=mesh_pipeline(rp,task,false,true,false);
   VkDrawMeshTasksIndirectCommandEXT cmds[3]={{1,1,1},{0,1,1},{1,1,1}};
   Buf draws=buf_data(VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT,cmds,sizeof(cmds));
   uint32_t count_value=3;
   Buf count=buf_data(VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT,&count_value,4);
   Buf rb=buf_new(48*16*4+96,0);
   unsigned failures=0;
   for(unsigned mode=0;mode<3;++mode) {
      count_value=mode==2?2:3; memcpy(count.map,&count_value,4);
      memset(rb.map,0xa5,(size_t)rb.size);
      VkCommandBuffer cb=cb_begin();
      rp_begin(cb,rp,fb,48,16,1,&(VkClearValue){.color={{0,0,0,1}}});rect(cb,0,0,48,16);
      vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline);
      if(mode==0)indirect(cb,draws.buf,0,3,sizeof(cmds[0]));
      else counted(cb,draws.buf,0,count.buf,0,3,sizeof(cmds[0]));
      vkCmdEndRenderPass(cb);
      VkBufferImageCopy region={.bufferOffset=48,.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={48,16,1}};
      vkCmdCopyImageToBuffer(cb,color.img,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,rb.buf,1,&region);
      mem_barrier(cb);finish(cb);
      unsigned bad=0;
      for(unsigned y=0;y<16;y++)for(unsigned x=0;x<48;x++)for(unsigned c=0;c<4;c++) {
         unsigned expected=c==3?255:(x<16&&c==0)||(x>=32&&mode!=2&&c==2)?255:0;
         bad+=rb.map[48+(y*48+x)*4+c]!=expected;
      }
      printf("mesh_tiles task=%u mode=%u mismatches=%u\n",task,mode,bad);failures+=bad!=0;
   }
   release_buf(&draws);release_buf(&count);release_buf(&rb);release_img(&color);
   vkDestroyPipeline(dev,pipeline,NULL);vkDestroyFramebuffer(dev,fb,NULL);vkDestroyRenderPass(dev,rp,NULL);
   printf("mesh_tiles=%s failures=%u\n",failures?"FAIL":"PASS",failures);
   return failures?1:0;
}

static int multi_cases(PFN_vkCmdDrawMeshTasksEXT direct, PFN_vkCmdDrawMeshTasksIndirectEXT indirect,
                       PFN_vkCmdDrawMeshTasksIndirectCountEXT counted)
{
   Img color=img_new(VK_FORMAT_R8G8B8A8_UNORM,64,64,1,1,VK_SAMPLE_COUNT_1_BIT,U_RT);
   VkRenderPass rp=rp_new(&(RpDesc){.ncolor=1,.color={color.fmt}});
   VkFramebuffer fb=fb_new(rp,1,&color.view,64,64);
   VkPipeline pipeline=mesh_pipeline(rp,true,false,false,true);
   VkDrawMeshTasksIndirectCommandEXT cmd={2,1,1};
   Buf draws=buf_data(VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT,&cmd,sizeof(cmd));
   uint32_t one=1;Buf count=buf_data(VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT,&one,4),rb=buf_new(64*64*4+96,0);
   unsigned failures=0;
   for(unsigned mode=0;mode<3;++mode) {
      memset(rb.map,0xa5,(size_t)rb.size);VkCommandBuffer cb=cb_begin();
      rp_begin(cb,rp,fb,64,64,1,&(VkClearValue){.color={{0,0,0,1}}});rect(cb,0,0,64,64);
      vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline);
      if(mode==0)direct(cb,2,1,1);
      else if(mode==1)indirect(cb,draws.buf,0,1,sizeof(cmd));
      else counted(cb,draws.buf,0,count.buf,0,1,sizeof(cmd));
      vkCmdEndRenderPass(cb);
      VkBufferImageCopy region={.bufferOffset=48,.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={64,64,1}};
      vkCmdCopyImageToBuffer(cb,color.img,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,rb.buf,1,&region);
      mem_barrier(cb);finish(cb);unsigned bad=0;
      for(unsigned y=0;y<64;y++)for(unsigned x=0;x<64;x++)for(unsigned c=0;c<4;c++) {
         unsigned expected=c==3?255:c==0?((y/16)*4+x/16+1)*15:0;
         bad+=rb.map[48+(y*64+x)*4+c]!=expected;
      }
      printf("mesh_multi mode=%u mismatches=%u\n",mode,bad);failures+=bad!=0;
   }
   release_buf(&draws);release_buf(&count);release_buf(&rb);release_img(&color);
   vkDestroyPipeline(dev,pipeline,NULL);vkDestroyFramebuffer(dev,fb,NULL);vkDestroyRenderPass(dev,rp,NULL);
   printf("mesh_multi=%s failures=%u\n",failures?"FAIL":"PASS",failures);return failures?1:0;
}

int main(int argc,char **argv)
{
   if(argc!=4)return 2;setvbuf(stdout,NULL,_IONBF,0);spv_dir=argv[2];
   const bool stress=!strcmp(argv[3],"stress")||!strcmp(argv[3],"stress-mesh");
   const bool multi=!strcmp(argv[3],"multi");
   const bool tiles=!strcmp(argv[3],"tiles")||!strcmp(argv[3],"tiles-task");
   const bool task=multi||!strcmp(argv[3],"stress")||!strcmp(argv[3],"task")||!strcmp(argv[3],"tiles-task");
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
   if(stress)return stress_cases(direct,indirect,counted,task);
   if(tiles)return tile_cases(indirect,counted,task);
   if(multi)return multi_cases(direct,indirect,counted);
   Img color=img_new(VK_FORMAT_R8G8B8A8_UNORM,32,32,1,1,VK_SAMPLE_COUNT_1_BIT,U_RT);
   VkRenderPass rp=rp_new(&(RpDesc){.ncolor=1,.color={color.fmt}});
   VkFramebuffer fb=fb_new(rp,1,&color.view,32,32);VkPipeline pipeline=mesh_pipeline(rp,task,false,false,false);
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
      printf("mesh_task_case=%u mode=%u count=%u task=%u mismatches=%u first_rgba=%u,%u,%u,%u expected=%u,%u,%u,%u\n",
             cases,mode,count,task,bad,rb.map[48],rb.map[49],rb.map[50],rb.map[51],
             expected[0],expected[1],expected[2],expected[3]);
      wrong+=bad;++cases;if(bad)goto done;
   }
done:
   printf("mesh_task_probe=%s cases=%u task=%u errors=%u\n",wrong?"FAIL":"PASS",cases,task,wrong);
   release_buf(&draws);release_buf(&counter);release_buf(&rb);release_img(&color);
   vkDestroyPipeline(dev,pipeline,NULL);vkDestroyFramebuffer(dev,fb,NULL);vkDestroyRenderPass(dev,rp,NULL);
   return wrong?1:0;
}
