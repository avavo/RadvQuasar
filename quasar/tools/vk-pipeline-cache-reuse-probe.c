#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#define QUASAR_IMAGE_MEMORY_NO_MAIN
#include "vk-image-memory-probe.c"
#pragma clang diagnostic pop

static VkPipelineCache application_cache;
static PFN_vkCreateGraphicsPipelines real_create;
static bool require_hit, negative_control;
static unsigned pipeline_calls, pipeline_hits;

static VKAPI_ATTR VkResult VKAPI_CALL
cached_create(VkDevice device, VkPipelineCache ignored, uint32_t count,
              const VkGraphicsPipelineCreateInfo *input,
              const VkAllocationCallbacks *allocator, VkPipeline *pipelines)
{
    (void)ignored;
    if (count != 1 || input->stageCount > 3) exit(2);
    VkPipelineCreationFeedback feedback = {0}, stages[3] = {{0}};
    VkPipelineCreationFeedbackCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_CREATION_FEEDBACK_CREATE_INFO,
        .pNext = input->pNext, .pPipelineCreationFeedback = &feedback,
        .pipelineStageCreationFeedbackCount = input->stageCount,
        .pPipelineStageCreationFeedbacks = stages};
    VkGraphicsPipelineCreateInfo create = *input;
    create.pNext = &info;
    if (require_hit || negative_control)
        create.flags |= VK_PIPELINE_CREATE_FAIL_ON_PIPELINE_COMPILE_REQUIRED_BIT;
    VkResult result = real_create(device, application_cache, count, &create, allocator, pipelines);
    pipeline_calls++;
    bool valid = feedback.flags & VK_PIPELINE_CREATION_FEEDBACK_VALID_BIT;
    bool hit = feedback.flags & VK_PIPELINE_CREATION_FEEDBACK_APPLICATION_PIPELINE_CACHE_HIT_BIT;
    printf("cache_pipeline call=%u result=%d valid=%u application_hit=%u duration_ns=%llu flags=0x%x\n",
           pipeline_calls, result, valid, hit, (unsigned long long)feedback.duration, feedback.flags);
    if (negative_control) {
        bool pass = result == VK_PIPELINE_COMPILE_REQUIRED;
        printf("cache_empty_control=%s compile_required=%u gpu_draw_submitted=0\n", pass ? "PASS" : "FAIL", pass);
        exit(pass ? 0 : 1);
    }
    if (result != VK_SUCCESS || !valid || (require_hit && !hit)) {
        printf("cache_reuse_probe=FAIL feedback_or_compilation=1\n");
        exit(1);
    }
    pipeline_hits += hit;
    return result;
}

static VkPipeline
geometry_pipeline(VkRenderPass pass, bool reference)
{
    VkPipelineShaderStageCreateInfo stages[3] = {
        {.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage=VK_SHADER_STAGE_VERTEX_BIT,
         .module=shader("raster-base.vert"), .pName="main"},
        {.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage=VK_SHADER_STAGE_GEOMETRY_BIT,
         .module=shader(reference ? "raster-reference.geom" : "raster-pass.geom"), .pName="main"},
        {.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage=VK_SHADER_STAGE_FRAGMENT_BIT,
         .module=shader("raster-color.frag"), .pName="main"}};
    VkPipelineVertexInputStateCreateInfo vi={.sType=VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo ia={.sType=VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
        .topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
    VkViewport viewport={0,0,32,64,0,1};
    VkRect2D scissor={{0,0},{32,64}};
    VkPipelineViewportStateCreateInfo vp={.sType=VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
        .viewportCount=1,.pViewports=&viewport,.scissorCount=1,.pScissors=&scissor};
    VkPipelineRasterizationStateCreateInfo rs={.sType=VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
        .polygonMode=VK_POLYGON_MODE_FILL,.cullMode=VK_CULL_MODE_NONE,
        .frontFace=VK_FRONT_FACE_COUNTER_CLOCKWISE,.lineWidth=1};
    VkPipelineMultisampleStateCreateInfo ms={.sType=VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
        .rasterizationSamples=VK_SAMPLE_COUNT_1_BIT};
    VkPipelineColorBlendAttachmentState attachment={.colorWriteMask=15};
    VkPipelineColorBlendStateCreateInfo blend={.sType=VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
        .attachmentCount=1,.pAttachments=&attachment};
    VkGraphicsPipelineCreateInfo create={.sType=VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .stageCount=3,.pStages=stages,.pVertexInputState=&vi,.pInputAssemblyState=&ia,.pViewportState=&vp,
        .pRasterizationState=&rs,.pMultisampleState=&ms,.pColorBlendState=&blend,.layout=playout,.renderPass=pass};
    VkPipeline pipeline;
    VKC(vkCreateGraphicsPipelines(dev,VK_NULL_HANDLE,1,&create,NULL,&pipeline));
    return pipeline;
}

static void
geometry_draw(bool reference, Buf *readback)
{
    Target target=target_begin(VK_FORMAT_R8G8B8A8_UNORM,64,64);
    VkPipeline pipeline=geometry_pipeline(target.rp,reference);
    vkCmdBindPipeline(target.cb,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline);
    float constants[16]={1,0,0,1};
    constants[12]=0.5f;constants[15]=1;
    vkCmdPushConstants(target.cb,playout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_GEOMETRY_BIT|
        VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(constants),constants);
    vkCmdDraw(target.cb,3,1,0,0);
    vkCmdEndRenderPass(target.cb);finish(target.cb);
    read_image(&target.rt,readback,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    vkDestroyPipeline(dev,pipeline,NULL);vkDestroyFramebuffer(dev,target.fb,NULL);
    vkDestroyRenderPass(dev,target.rp,NULL);drop_image(&target.rt);
}

int main(int argc, char **argv)
{
    if (argc != 5 || (strcmp(argv[3], "write") && strcmp(argv[3], "read") && strcmp(argv[3], "empty"))) return 2;
    setvbuf(stdout,NULL,_IONBF,0);
    spv_dir=argv[2];require_hit=!strcmp(argv[3],"read");negative_control=!strcmp(argv[3],"empty");
    const char *extensions[]={VK_NV_GEOMETRY_SHADER_PASSTHROUGH_EXTENSION_NAME};
    VkPhysicalDeviceVulkan13Features features={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
        .pipelineCreationCacheControl=VK_TRUE};
    feats.geometryShader=VK_TRUE;feats.multiViewport=VK_TRUE;probe_api_version=VK_API_VERSION_1_3;
    probe_device_extensions=extensions;probe_device_extension_count=ARRAY_LEN(extensions);
    probe_device_features=&features;
    init_vulkan(argv[1]);
#define LOAD_EXTRA(n) n=(PFN_##n)vkGetDeviceProcAddr(dev,#n);if(!n)return 2;
    EXTRA_FUNCS(LOAD_EXTRA)
#undef LOAD_EXTRA
    PFN_vkCreatePipelineCache create_cache=(PFN_vkCreatePipelineCache)vkGetDeviceProcAddr(dev,"vkCreatePipelineCache");
    PFN_vkGetPipelineCacheData cache_data=(PFN_vkGetPipelineCacheData)vkGetDeviceProcAddr(dev,"vkGetPipelineCacheData");
    PFN_vkDestroyPipelineCache destroy_cache=(PFN_vkDestroyPipelineCache)vkGetDeviceProcAddr(dev,"vkDestroyPipelineCache");
    PFN_vkDestroyPipelineLayout destroy_layout=(PFN_vkDestroyPipelineLayout)vkGetDeviceProcAddr(dev,"vkDestroyPipelineLayout");
    if(!create_cache||!cache_data||!destroy_cache||!destroy_layout)return 2;
    void *blob=NULL;size_t size=0;
    if(require_hit){
        FILE *file=fopen(argv[4],"rb");if(!file||fseek(file,0,SEEK_END))return 2;
        long bytes=ftell(file);if(bytes<(long)sizeof(VkPipelineCacheHeaderVersionOne)||bytes>32*1024*1024)return 2;
        size=(size_t)bytes;rewind(file);blob=malloc(size);
        if(!blob||fread(blob,1,size,file)!=size||fclose(file))return 2;
        VkPipelineCacheHeaderVersionOne header;memcpy(&header,blob,sizeof(header));
        if(header.headerSize<sizeof(header)||header.headerSize>size||header.headerVersion!=VK_PIPELINE_CACHE_HEADER_VERSION_ONE||
           header.vendorID!=props.vendorID||header.deviceID!=props.deviceID||
           memcmp(header.pipelineCacheUUID,props.pipelineCacheUUID,VK_UUID_SIZE)){
            printf("cache_reuse_probe=FAIL header_mismatch=1\n");return 1;
        }
        printf("cache_header=PASS bytes=%zu vendor=0x%x device=0x%x\n",size,header.vendorID,header.deviceID);
    }
    VkPipelineCacheCreateInfo cache_info={.sType=VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO,
        .initialDataSize=size,.pInitialData=blob};
    VKC(create_cache(dev,&cache_info,NULL,&application_cache));free(blob);
    real_create=vkCreateGraphicsPipelines;vkCreateGraphicsPipelines=cached_create;
    destroy_layout(dev,playout,NULL);
    VkPushConstantRange range={VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_GEOMETRY_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,64};
    VkPipelineLayoutCreateInfo layout={.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .pushConstantRangeCount=1,.pPushConstantRanges=&range};
    VKC(vkCreatePipelineLayout(dev,&layout,NULL,&playout));
    Buf expected=buf_new(64*64*4+512,0),actual=buf_new(64*64*4+512,0);
    geometry_draw(true,&expected);geometry_draw(false,&actual);
    unsigned wrong=0,guards=0,coverage=0;uint32_t hash=2166136261u;
    for(unsigned i=0;i<64*64*4;i++){
        wrong+=expected.map[256+i]!=actual.map[256+i];hash=(hash^actual.map[256+i])*16777619u;
    }
    for(unsigned i=0;i<64*64;i++)coverage+=expected.map[256+i*4]==255;
    wrong+=coverage<40||coverage>800;
    for(unsigned i=0;i<256;i++)guards+=actual.map[i]!=0xa5||actual.map[256+64*64*4+i]!=0xa5||
        expected.map[i]!=0xa5||expected.map[256+64*64*4+i]!=0xa5;
    if(!require_hit){
        VKC(cache_data(dev,application_cache,&size,NULL));
        if(size<=sizeof(VkPipelineCacheHeaderVersionOne)||size>32*1024*1024)return 1;
        blob=malloc(size);if(!blob)return 2;
        VKC(cache_data(dev,application_cache,&size,blob));
        FILE *file=fopen(argv[4],"wb");
        if(!file||fwrite(blob,1,size,file)!=size||fclose(file))return 2;
        free(blob);printf("cache_saved bytes=%zu\n",size);
    }
    bool pass=!wrong&&!guards&&pipeline_calls==2&&(!require_hit||pipeline_hits==2);
    printf("cache_reuse_probe=%s mode=%s pipelines=%u application_hits=%u fail_on_compile=%u coverage=%u hash=%08x wrong=%u guard_violations=%u game_tested=0\n",
        pass?"PASS":"FAIL",argv[3],pipeline_calls,pipeline_hits,require_hit,coverage,hash,wrong,guards);
    drop_buffer(&actual);drop_buffer(&expected);destroy_cache(dev,application_cache,NULL);
    destroy_layout(dev,playout,NULL);vkDestroyDevice(dev,NULL);
    return pass?0:1;
}
