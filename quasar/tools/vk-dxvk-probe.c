/* Reuse Level 1 memory/render helpers while keeping its baseline unchanged. */
#define main quasar_level1_main
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#pragma clang diagnostic ignored "-Wunused-but-set-variable"
#include "vk-scenes.c"
#pragma clang diagnostic pop
#undef main

static PFN_vkGetPhysicalDeviceFeatures2 get_features2;
static PFN_vkEnumerateDeviceExtensionProperties enum_extensions;
static PFN_vkCreateComputePipelines create_compute;
static PFN_vkCmdDispatch dispatch;
static PFN_vkCmdBindTransformFeedbackBuffersEXT bind_xfb;
static PFN_vkCmdBeginTransformFeedbackEXT begin_xfb;
static PFN_vkCmdEndTransformFeedbackEXT end_xfb;
static PFN_vkCreateQueryPool create_queries;
static PFN_vkCmdResetQueryPool reset_queries;
static PFN_vkCmdBeginQueryIndexedEXT begin_query;
static PFN_vkCmdEndQueryIndexedEXT end_query;
static PFN_vkGetQueryPoolResults get_queries;
static VkPhysicalDeviceRobustness2FeaturesEXT robust;
static VkPhysicalDeviceTransformFeedbackFeaturesEXT xfb;
static VkExtensionProperties exts[512];
static uint32_t nexts;

static bool ext_has(const char *name)
{
    for(uint32_t i=0;i<nexts;i++)if(!strcmp(exts[i].extensionName,name))return true;
    return false;
}

static int init_probe(const char *driver, bool feedback, bool indexed)
{
    bool system=!strcmp(driver,"system");
    void *lib=dlopen(system?"libvulkan.so":driver,RTLD_NOW|RTLD_LOCAL);
    if(!lib){printf("FAIL dlopen %s\n",dlerror());return 1;}
    gipa=(PFN_vkGetInstanceProcAddr)dlsym(lib,system?"vkGetInstanceProcAddr":"vk_icdGetInstanceProcAddr");
    if(!gipa)return 1;
    p_vkCreateInstance=(PFN_vkCreateInstance)gipa(NULL,"vkCreateInstance");
    VkApplicationInfo app={.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO,.pApplicationName="quasar-p72-dxvk",.apiVersion=VK_API_VERSION_1_1};
    VkInstanceCreateInfo ici={.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,.pApplicationInfo=&app};
    VKC(p_vkCreateInstance(&ici,NULL,&inst));
#define ILOAD(n) n=(PFN_##n)gipa(inst,#n); if(!n){printf("FAIL missing %s\n",#n);return 1;}
    INST_FUNCS(ILOAD)
#undef ILOAD
    get_features2=(PFN_vkGetPhysicalDeviceFeatures2)gipa(inst,"vkGetPhysicalDeviceFeatures2");
    enum_extensions=(PFN_vkEnumerateDeviceExtensionProperties)gipa(inst,"vkEnumerateDeviceExtensionProperties");
    uint32_t n=1;
    VkResult er=vkEnumeratePhysicalDevices(inst,&n,&phys);
    if((er!=VK_SUCCESS && er!=VK_INCOMPLETE)||!n)return 1;
    vkGetPhysicalDeviceProperties(phys,&props);
    vkGetPhysicalDeviceMemoryProperties(phys,&memprops);
    nexts=ARRAY_LEN(exts);
    VKC(enum_extensions(phys,NULL,&nexts,exts));
    const char *extension=feedback?"VK_EXT_transform_feedback":"VK_EXT_robustness2";
    if(!ext_has(extension)){printf("SKIP extension=%s\n",extension);return 3;}
    robust=(VkPhysicalDeviceRobustness2FeaturesEXT){.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ROBUSTNESS_2_FEATURES_EXT};
    xfb=(VkPhysicalDeviceTransformFeedbackFeaturesEXT){.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TRANSFORM_FEEDBACK_FEATURES_EXT};
    VkPhysicalDeviceFeatures2 f={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,.pNext=feedback?(void*)&xfb:(void*)&robust};
    get_features2(phys,&f);
    if(feedback && !xfb.transformFeedback){printf("SKIP transformFeedback=0\n");return 3;}
    if(!feedback && (!robust.robustBufferAccess2 || !robust.robustImageAccess2 || !robust.nullDescriptor)){printf("SKIP robustness2=%u/%u/%u\n",robust.robustBufferAccess2,robust.robustImageAccess2,robust.nullDescriptor);return 3;}
    feats=(VkPhysicalDeviceFeatures){.robustBufferAccess=f.features.robustBufferAccess,.shaderStorageBufferArrayDynamicIndexing=f.features.shaderStorageBufferArrayDynamicIndexing};
    xfb.geometryStreams=VK_FALSE;
    VkQueueFamilyProperties qf[16];
    uint32_t nq=ARRAY_LEN(qf);
    vkGetPhysicalDeviceQueueFamilyProperties(phys,&nq,qf);
    qfam=~0u;
    for(uint32_t i=0;i<nq;i++)if((qf[i].queueFlags&(VK_QUEUE_GRAPHICS_BIT|VK_QUEUE_COMPUTE_BIT))==(VK_QUEUE_GRAPHICS_BIT|VK_QUEUE_COMPUTE_BIT)){qfam=i;break;}
    if(qfam==~0u)return 3;
    float priority=1;
    VkDeviceQueueCreateInfo qi={.sType=VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,.queueFamilyIndex=qfam,.queueCount=1,.pQueuePriorities=&priority};
    const char *enabled[3]={extension};
    uint32_t enabled_count=1;
    VkPhysicalDeviceDescriptorIndexingFeatures indexing={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_INDEXING_FEATURES};
    if(indexed){
        if(!ext_has("VK_EXT_descriptor_indexing"))return 3;
        VkPhysicalDeviceFeatures2 fi={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,.pNext=&indexing};get_features2(phys,&fi);
        if(!indexing.shaderStorageBufferArrayNonUniformIndexing)return 3;
        indexing=(VkPhysicalDeviceDescriptorIndexingFeatures){.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_INDEXING_FEATURES,.shaderStorageBufferArrayNonUniformIndexing=VK_TRUE};
        robust.pNext=&indexing;
        enabled[enabled_count++]="VK_EXT_descriptor_indexing";
    }
    VkPhysicalDeviceSubgroupSizeControlFeatures subgroup={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_SIZE_CONTROL_FEATURES};
    if(!feedback && getenv("QUASAR_PROBE_WAVE64")){
        if(!ext_has("VK_EXT_subgroup_size_control"))return 3;
        VkPhysicalDeviceFeatures2 sf={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,.pNext=&subgroup};get_features2(phys,&sf);
        if(!subgroup.subgroupSizeControl)return 3;
        subgroup.pNext=robust.pNext;robust.pNext=&subgroup;
        enabled[enabled_count++]="VK_EXT_subgroup_size_control";
    }
    VkDeviceCreateInfo di={.sType=VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,.pNext=feedback?(void*)&xfb:(void*)&robust,.queueCreateInfoCount=1,.pQueueCreateInfos=&qi,.enabledExtensionCount=enabled_count,.ppEnabledExtensionNames=enabled,.pEnabledFeatures=&feats};
    VKC(vkCreateDevice(phys,&di,NULL,&dev));
#define DLOAD(n) n=(PFN_##n)vkGetDeviceProcAddr(dev,#n); if(!n){printf("FAIL missing %s\n",#n);return 1;}
    DEV_FUNCS(DLOAD)
#undef DLOAD
    vkGetDeviceQueue(dev,qfam,0,&queue);
    VkCommandPoolCreateInfo pool={.sType=VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,.queueFamilyIndex=qfam};
    VKC(vkCreateCommandPool(dev,&pool,NULL,&cpool));
#define EXTRA(v,n) v=(PFN_##n)vkGetDeviceProcAddr(dev,#n)
    EXTRA(create_compute,vkCreateComputePipelines);EXTRA(dispatch,vkCmdDispatch);
    EXTRA(bind_xfb,vkCmdBindTransformFeedbackBuffersEXT);EXTRA(begin_xfb,vkCmdBeginTransformFeedbackEXT);EXTRA(end_xfb,vkCmdEndTransformFeedbackEXT);
    EXTRA(create_queries,vkCreateQueryPool);EXTRA(reset_queries,vkCmdResetQueryPool);
    EXTRA(begin_query,vkCmdBeginQueryIndexedEXT);EXTRA(end_query,vkCmdEndQueryIndexedEXT);EXTRA(get_queries,vkGetQueryPoolResults);
#undef EXTRA
    printf("DEVICE name=%s api=%u.%u.%u extension=%s\n",props.deviceName,VK_VERSION_MAJOR(props.apiVersion),VK_VERSION_MINOR(props.apiVersion),VK_VERSION_PATCH(props.apiVersion),extension);
    return 0;
}

static VkShaderModule probe_shader(const char *name)
{
    char path[1024];
    if(snprintf(path,sizeof(path),"%s/%s",spv_dir,name)>=(int)sizeof(path))exit(2);
    FILE *f=fopen(path,"rb");
    if(!f){printf("FAIL open %s\n",path);exit(2);}
    fseek(f,0,SEEK_END);long size=ftell(f);rewind(f);
    if(size<=0 || (size&3))exit(2);
    uint32_t *words=malloc((size_t)size);
    if(!words || fread(words,1,(size_t)size,f)!=(size_t)size)exit(2);
    fclose(f);
    VkShaderModuleCreateInfo ci={.sType=VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,.codeSize=(size_t)size,.pCode=words};
    VkShaderModule module;VKC(vkCreateShaderModule(dev,&ci,NULL,&module));free(words);return module;
}

static unsigned guards(const Buf *b, size_t offset, size_t used)
{
    unsigned wrong=0;
    for(size_t i=0;i<b->size;i++)if((i<offset || i>=offset+used) && b->map[i]!=0xa5)wrong++;
    return wrong;
}

static int feedback_test(bool resume)
{
    if(!bind_xfb || !begin_xfb || !end_xfb || !create_queries || !begin_query || !get_queries)return 1;
    enum {G=256};uint32_t count=resume?12:8;
    Buf out=buf_new(G+count*16+G,VK_BUFFER_USAGE_TRANSFORM_FEEDBACK_BUFFER_BIT_EXT);
    Buf counter=buf_new(64,VK_BUFFER_USAGE_TRANSFORM_FEEDBACK_COUNTER_BUFFER_BIT_EXT);
    memset(out.map,0xa5,(size_t)out.size);
    VkSubpassDescription sub={.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS};
    VkRenderPassCreateInfo rpci={.sType=VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,.subpassCount=1,.pSubpasses=&sub};
    VkRenderPass rp;VKC(vkCreateRenderPass(dev,&rpci,NULL,&rp));
    VkFramebufferCreateInfo fbci={.sType=VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,.renderPass=rp,.width=1,.height=1,.layers=1};
    VkFramebuffer fb;VKC(vkCreateFramebuffer(dev,&fbci,NULL,&fb));
    VkPipelineLayoutCreateInfo lci={.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    VkPipelineLayout layout;VKC(vkCreatePipelineLayout(dev,&lci,NULL,&layout));
    VkPipelineShaderStageCreateInfo vs={.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_VERTEX_BIT,.module=probe_shader("xfb.vert.spv"),.pName="main"};
    VkPipelineVertexInputStateCreateInfo vi={.sType=VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo ia={.sType=VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,.topology=VK_PRIMITIVE_TOPOLOGY_POINT_LIST};
    VkPipelineRasterizationStateCreateInfo rs={.sType=VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,.rasterizerDiscardEnable=VK_TRUE,.polygonMode=VK_POLYGON_MODE_FILL,.lineWidth=1};
    VkGraphicsPipelineCreateInfo pci={.sType=VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,.stageCount=1,.pStages=&vs,.pVertexInputState=&vi,.pInputAssemblyState=&ia,.pRasterizationState=&rs,.layout=layout,.renderPass=rp};
    VkPipeline pipeline;VKC(vkCreateGraphicsPipelines(dev,VK_NULL_HANDLE,1,&pci,NULL,&pipeline));
    printf("PHASE xfb pipeline_ready\n");
    VkQueryPoolCreateInfo qci={.sType=VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,.queryType=VK_QUERY_TYPE_TRANSFORM_FEEDBACK_STREAM_EXT,.queryCount=1};
    VkQueryPool queries;VKC(create_queries(dev,&qci,NULL,&queries));
    VkCommandBuffer cb=cb_begin();reset_queries(cb,queries,0,1);
    VkRenderPassBeginInfo ri={.sType=VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,.renderPass=rp,.framebuffer=fb,.renderArea={{0,0},{1,1}}};
    vkCmdBeginRenderPass(cb,&ri,VK_SUBPASS_CONTENTS_INLINE);
    vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline);
    VkDeviceSize offset=G,size=count*16,zero=0;
    bind_xfb(cb,0,1,&out.buf,&offset,&size);
    begin_query(cb,queries,0,0,0);begin_xfb(cb,0,0,NULL,NULL);
    vkCmdDraw(cb,8,1,0,0);
    end_xfb(cb,0,1,&counter.buf,&zero);
    end_query(cb,queries,0,0);vkCmdEndRenderPass(cb);
    if(resume){
        VkMemoryBarrier mb={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_TRANSFORM_FEEDBACK_COUNTER_WRITE_BIT_EXT,.dstAccessMask=VK_ACCESS_TRANSFORM_FEEDBACK_COUNTER_READ_BIT_EXT};
        vkCmdPipelineBarrier(cb,VK_PIPELINE_STAGE_TRANSFORM_FEEDBACK_BIT_EXT,VK_PIPELINE_STAGE_DRAW_INDIRECT_BIT,0,1,&mb,0,NULL,0,NULL);
        vkCmdBeginRenderPass(cb,&ri,VK_SUBPASS_CONTENTS_INLINE);
        begin_xfb(cb,0,1,&counter.buf,&zero);vkCmdDraw(cb,4,1,8,0);end_xfb(cb,0,1,&counter.buf,&zero);
        vkCmdEndRenderPass(cb);
    }
    VkMemoryBarrier mb={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_TRANSFORM_FEEDBACK_WRITE_BIT_EXT|VK_ACCESS_TRANSFORM_FEEDBACK_COUNTER_WRITE_BIT_EXT,.dstAccessMask=VK_ACCESS_HOST_READ_BIT};
    vkCmdPipelineBarrier(cb,VK_PIPELINE_STAGE_TRANSFORM_FEEDBACK_BIT_EXT,VK_PIPELINE_STAGE_HOST_BIT,0,1,&mb,0,NULL,0,NULL);
    printf("PHASE xfb submit_begin\n");
    cb_submit(cb);
    printf("PHASE xfb submit_complete\n");
    uint64_t result[2]={0,0};
    VkResult query_status=get_queries(dev,queries,0,1,sizeof(result),result,sizeof(result),VK_QUERY_RESULT_64_BIT);
    printf("PHASE xfb query_result=%d (after queue idle)\n",query_status);
    unsigned wrong=0;
    for(uint32_t i=0;i<count;i++){
        const float want[4]={(float)i+.25f,.5f,.75f,1};float got[4];memcpy(got,out.map+G+16*i,16);
        for(unsigned j=0;j<4;j++)if(got[j]!=want[j])wrong++;
        if(i<4)printf("XFB vertex=%u values=%.9g,%.9g,%.9g,%.9g\n",i,got[0],got[1],got[2],got[3]);
    }
    uint32_t bytes;memcpy(&bytes,counter.map,4);
    unsigned guard=guards(&out,G,count*16);
    if(bytes!=count*16 || result[0]!=8 || result[1]!=8 || query_status!=VK_SUCCESS)wrong++;
    printf("RESULT xfb%s wrong=%u guard_violations=%u bytes=%u query=%llu/%llu expected_query=8/8\n",resume?"_resume":"",wrong,guard,bytes,(unsigned long long)result[0],(unsigned long long)result[1]);
    return wrong||guard?1:0;
}

static int robust_test(unsigned mode, bool null_image)
{
    enum {G=256,N=32};
    Buf input=buf_new(G+16+G,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    Buf output=buf_new(G+N*4+G,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    memset(input.map,0xa5,(size_t)input.size);memset(output.map,0xa5,(size_t)output.size);
    uint32_t *idata=(uint32_t*)(input.map+G),*odata=(uint32_t*)(output.map+G);
    for(unsigned i=0;i<4;i++)idata[i]=0x12340000+i;
    VkDescriptorSetLayoutBinding bindings[4]={
        {0,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL},
        {1,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL},
        {2,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL},
        {3,VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL}};
    VkDescriptorSetLayoutCreateInfo dlci={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,.bindingCount=4,.pBindings=bindings};
    VkDescriptorSetLayout layout;VKC(vkCreateDescriptorSetLayout(dev,&dlci,NULL,&layout));
    VkDescriptorPoolSize ps[3]={{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,2},{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1},{VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,1}};
    VkDescriptorPoolCreateInfo dpi={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,.maxSets=1,.poolSizeCount=3,.pPoolSizes=ps};
    VkDescriptorPool pool;VKC(vkCreateDescriptorPool(dev,&dpi,NULL,&pool));
    VkDescriptorSetAllocateInfo ai={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,.descriptorPool=pool,.descriptorSetCount=1,.pSetLayouts=&layout};
    VkDescriptorSet ds;VKC(vkAllocateDescriptorSets(dev,&ai,&ds));
    VkDescriptorBufferInfo bi[2]={{mode==1?VK_NULL_HANDLE:input.buf,mode==1?0:G,mode==1?VK_WHOLE_SIZE:16},{output.buf,G,N*4}};
    VkSampler sampler=smp_simple(VK_FILTER_NEAREST);
    Img image={0};
    bool image_mode=mode>=2;
    if(image_mode && !null_image){
        VkFormatProperties fmt;vkGetPhysicalDeviceFormatProperties(phys,VK_FORMAT_R32_UINT,&fmt);
        VkFormatFeatureFlags required=mode==2?VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT:VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT;
        if(!(fmt.optimalTilingFeatures&required)){printf("SKIP R32_UINT image feature\n");return 3;}
        image=img_new(VK_FORMAT_R32_UINT,2,1,1,1,VK_SAMPLE_COUNT_1_BIT,VK_IMAGE_USAGE_STORAGE_BIT|VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
        const uint32_t texels[2]={0x23450001,0x23450002};
        img_upload(&image,VK_IMAGE_ASPECT_COLOR_BIT,0,0,texels,VK_IMAGE_LAYOUT_GENERAL);
    }
    VkDescriptorImageInfo ii[2]={{sampler,image.view,VK_IMAGE_LAYOUT_GENERAL},{VK_NULL_HANDLE,image.view,VK_IMAGE_LAYOUT_GENERAL}};
    VkWriteDescriptorSet writes[4];
    for(unsigned i=0;i<4;i++)writes[i]=(VkWriteDescriptorSet){.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=ds,.dstBinding=i,.descriptorCount=1,.descriptorType=bindings[i].descriptorType,.pBufferInfo=i<2?&bi[i]:NULL,.pImageInfo=i>=2?&ii[i-2]:NULL};
    vkUpdateDescriptorSets(dev,4,writes,0,NULL);
    VkPushConstantRange range={VK_SHADER_STAGE_COMPUTE_BIT,0,4};
    VkPipelineLayoutCreateInfo plci={.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,.setLayoutCount=1,.pSetLayouts=&layout,.pushConstantRangeCount=1,.pPushConstantRanges=&range};
    VkPipelineLayout pl;VKC(vkCreatePipelineLayout(dev,&plci,NULL,&pl));
    char shader[64];
    if(getenv("QUASAR_PROBE_CONSTANT_MODE"))snprintf(shader,sizeof(shader),"robust-%u.comp.spv",mode);
    else snprintf(shader,sizeof(shader),"robust.comp.spv");
    VkComputePipelineCreateInfo pci={.sType=VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,.stage={.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_COMPUTE_BIT,.module=probe_shader(shader),.pName="main"},.layout=pl};
    VkPipelineShaderStageRequiredSubgroupSizeCreateInfo subgroup={.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_REQUIRED_SUBGROUP_SIZE_CREATE_INFO,.requiredSubgroupSize=64};
    if(getenv("QUASAR_PROBE_WAVE64"))pci.stage.pNext=&subgroup;
    VkPipeline pipeline;VKC(create_compute(dev,VK_NULL_HANDLE,1,&pci,NULL,&pipeline));
    VkCommandBuffer cb=cb_begin();
    vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_COMPUTE,pipeline);vkCmdBindDescriptorSets(cb,VK_PIPELINE_BIND_POINT_COMPUTE,pl,0,1,&ds,0,NULL);vkCmdPushConstants(cb,pl,VK_SHADER_STAGE_COMPUTE_BIT,0,4,&mode);dispatch(cb,N,1,1);
    VkMemoryBarrier mb={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_SHADER_WRITE_BIT,.dstAccessMask=VK_ACCESS_HOST_READ_BIT};
    vkCmdPipelineBarrier(cb,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,1,&mb,0,NULL,0,NULL);cb_submit(cb);
    unsigned wrong=0;
    for(unsigned i=0;i<N;i++){
        uint32_t want=mode==0 && i<4?0x12340000+i:(!null_image && mode>=2 && i>=1 && i<=2?0x23450000+i:0);
        if(odata[i]!=want)wrong++;
        if(i<8)printf("ROBUST index=%u got=0x%08x expected=0x%08x\n",i,odata[i],want);
    }
    if(mode==0)for(unsigned i=0;i<4;i++)if(idata[i]!=0x76543210+i)wrong++;
    unsigned guard=guards(&input,G,16)+guards(&output,G,N*4);
    if(mode==3 && !null_image){
        Buf readback=buf_new(G+8+G,0);
        memset(readback.map,0xa5,(size_t)readback.size);
        VkCommandBuffer copy_cb=cb_begin();
        barrier(copy_cb,&image,VK_IMAGE_LAYOUT_GENERAL,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        VkBufferImageCopy region={.bufferOffset=G,
            .imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={2,1,1}};
        vkCmdCopyImageToBuffer(copy_cb,image.img,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,readback.buf,1,&region);
        mem_barrier(copy_cb);
        cb_submit(copy_cb);
        uint32_t *texels=(uint32_t*)(readback.map+G);
        for(unsigned i=0;i<2;i++){
            uint32_t want=0x76543211u+i;
            if(texels[i]!=want)wrong++;
            printf("IMAGE_STORE texel=%u got=0x%08x expected=0x%08x\n",i,texels[i],want);
        }
        guard+=guards(&readback,G,8);
    }
    printf("RESULT robust mode=%u null_image=%u wrong=%u guard_violations=%u\n",mode,null_image,wrong,guard);
    return wrong||guard?1:0;
}

static int resources_test(void)
{
    enum {G=256,N=64};
    VkDeviceSize dynamic=G;
    if(dynamic<props.limits.minUniformBufferOffsetAlignment)dynamic=props.limits.minUniformBufferOffsetAlignment;
    if(dynamic<props.limits.minStorageBufferOffsetAlignment)dynamic=props.limits.minStorageBufferOffsetAlignment;
    Buf buffers[7];
    buffers[0]=buf_new(dynamic+16+G,VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
    buffers[1]=buf_new(dynamic+N*4+G,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    for(unsigned i=2;i<7;i++)buffers[i]=buf_new(G+N*4+G,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    for(unsigned i=0;i<7;i++)memset(buffers[i].map,0xa5,(size_t)buffers[i].size);
    uint32_t constants[4]={7,0,0,0};memcpy(buffers[0].map+dynamic,constants,16);
    for(unsigned i=0;i<N;i++){
        ((uint32_t*)(buffers[1].map+dynamic))[i]=0x2000+i;
        for(unsigned j=0;j<4;j++)((uint32_t*)(buffers[j+2].map+G))[i]=0x3000+0x100*j+i;
    }
    VkDescriptorSetLayoutBinding bindings[4]={{0,VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL},{1,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL},{2,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,4,VK_SHADER_STAGE_COMPUTE_BIT,NULL},{3,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL}};
    VkDescriptorSetLayoutCreateInfo dlci={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,.bindingCount=4,.pBindings=bindings};
    VkDescriptorSetLayout layout;VKC(vkCreateDescriptorSetLayout(dev,&dlci,NULL,&layout));
    VkDescriptorPoolSize sizes[3]={{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC,1},{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC,1},{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,5}};
    VkDescriptorPoolCreateInfo pi={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,.maxSets=1,.poolSizeCount=3,.pPoolSizes=sizes};
    VkDescriptorPool pool;VKC(vkCreateDescriptorPool(dev,&pi,NULL,&pool));
    VkDescriptorSetAllocateInfo ai={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,.descriptorPool=pool,.descriptorSetCount=1,.pSetLayouts=&layout};
    VkDescriptorSet set;VKC(vkAllocateDescriptorSets(dev,&ai,&set));
    VkDescriptorBufferInfo info[7];
    for(unsigned i=0;i<7;i++)info[i]=(VkDescriptorBufferInfo){buffers[i].buf,i<2?0:G,i==0?16:N*4};
    VkWriteDescriptorSet writes[4];
    const unsigned indices[4]={0,1,2,6};
    for(unsigned i=0;i<4;i++)writes[i]=(VkWriteDescriptorSet){.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=set,.dstBinding=i,.descriptorType=bindings[i].descriptorType,.descriptorCount=bindings[i].descriptorCount,.pBufferInfo=&info[indices[i]]};
    vkUpdateDescriptorSets(dev,4,writes,0,NULL);
    VkPipelineLayoutCreateInfo lci={.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,.setLayoutCount=1,.pSetLayouts=&layout};
    VkPipelineLayout pl;VKC(vkCreatePipelineLayout(dev,&lci,NULL,&pl));
    VkComputePipelineCreateInfo ci={.sType=VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,.stage={.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_COMPUTE_BIT,.module=probe_shader("resources.comp.spv"),.pName="main"},.layout=pl};
    VkPipeline pipeline;VKC(create_compute(dev,VK_NULL_HANDLE,1,&ci,NULL,&pipeline));
    VkCommandBuffer cb=cb_begin();vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_COMPUTE,pipeline);
    uint32_t offsets[2]={(uint32_t)dynamic,(uint32_t)dynamic};
    vkCmdBindDescriptorSets(cb,VK_PIPELINE_BIND_POINT_COMPUTE,pl,0,1,&set,2,offsets);
    Buf indirect=buf_new(16,VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT);
    const uint32_t groups[3]={1,1,1};vkCmdUpdateBuffer(cb,indirect.buf,0,sizeof(groups),groups);
    VkMemoryBarrier transfer={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,.dstAccessMask=VK_ACCESS_INDIRECT_COMMAND_READ_BIT};
    vkCmdPipelineBarrier(cb,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_DRAW_INDIRECT_BIT,0,1,&transfer,0,NULL,0,NULL);
    PFN_vkCmdDispatchIndirect indirect_dispatch=(PFN_vkCmdDispatchIndirect)vkGetDeviceProcAddr(dev,"vkCmdDispatchIndirect");
    if(!indirect_dispatch)return 1;
    indirect_dispatch(cb,indirect.buf,0);
    VkMemoryBarrier host={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_SHADER_WRITE_BIT,.dstAccessMask=VK_ACCESS_HOST_READ_BIT};
    vkCmdPipelineBarrier(cb,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,1,&host,0,NULL,0,NULL);cb_submit(cb);
    unsigned wrong=0,guard=0;
    for(unsigned i=0;i<N;i++)if(((uint32_t*)(buffers[6].map+G))[i]!=(uint32_t)(7+0x2000+0x3000+0x100*(i&3)+2*i))wrong++;
    for(unsigned i=0;i<7;i++)guard+=guards(&buffers[i],i<2?(size_t)dynamic:G,i==0?16:N*4);
    printf("RESULT descriptor_array_dynamic wrong=%u guard_violations=%u dynamic_offset=%llu nonuniform_slots=4 dispatch_indirect=1\n",wrong,guard,(unsigned long long)dynamic);
    return wrong||guard?1:0;
}

int main(int argc,char **argv)
{
    setvbuf(stdout,NULL,_IONBF,0);
    if(argc!=4){printf("usage: vk-dxvk-probe <icd.so|system> <spv_dir> <xfb|xfb_resume|robust_buffer|null_buffer|robust_texel|null_texel|robust_image|null_image|descriptor_array_dynamic>\n");return 2;}
    spv_dir=argv[2];bool feedback=!strncmp(argv[3],"xfb",3);
    bool indexed=!strcmp(argv[3],"descriptor_array_dynamic");
    int init=init_probe(argv[1],feedback,indexed);if(init)return init;
    int result;
    if(indexed)result=resources_test();
    else if(feedback)result=feedback_test(!strcmp(argv[3],"xfb_resume"));
    else if(!strcmp(argv[3],"robust_buffer"))result=robust_test(0,false);
    else if(!strcmp(argv[3],"null_buffer"))result=robust_test(1,false);
    else if(!strcmp(argv[3],"robust_texel"))result=robust_test(2,false);
    else if(!strcmp(argv[3],"null_texel"))result=robust_test(2,true);
    else if(!strcmp(argv[3],"robust_image"))result=robust_test(3,false);
    else if(!strcmp(argv[3],"null_image"))result=robust_test(3,true);
    else return 2;
    printf("dxvk_probe case=%s status=%s\n",argv[3],result==0?"PASS":result==3?"SKIP":"FAIL");
    return result;
}
