#define QUASAR_BCN_STORAGE_NO_MAIN
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#include "vk-bcn-storage-prototype.c"
#pragma clang diagnostic pop
static VkDeviceSize allocation_bytes(Img *image)
{
    VkMemoryRequirements req;
    vkGetImageMemoryRequirements(dev,image->img,&req);
    return req.size;
}

static void direct_capabilities(void)
{
    VkPhysicalDeviceFeatures have;vkGetPhysicalDeviceFeatures(phys,&have);
    if (!have.shaderStorageImageExtendedFormats) {printf("split_test=SKIP extended_storage_formats=0\n");exit(3);}
    feats.shaderStorageImageExtendedFormats=VK_TRUE;
    VkFormat formats[3]={VK_FORMAT_R16_SFLOAT,VK_FORMAT_R16G16_SFLOAT,VK_FORMAT_R16G16B16A16_SFLOAT};
    VkFormatFeatureFlags need=VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT|VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT|VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT;
    for (unsigned i=0;i<3;i++) if ((fmt_features(formats[i],false)&need)!=need) {
        printf("split_test=SKIP unsupported_format=%u\n",formats[i]);exit(3);
    }
}

static VkImageView level_view(Img *image, unsigned level)
{
    VkImageViewCreateInfo ci={.sType=VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,.image=image->img,
        .viewType=VK_IMAGE_VIEW_TYPE_2D_ARRAY,.format=image->fmt,
        .subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,level,1,0,image->layers}};
    VkImageView view;VKC(vkCreateImageView(dev,&ci,NULL,&view));return view;
}

static void sampled_set(VkDescriptorSet set, VkSampler sampler, Img *first, Img *second)
{
    VkDescriptorImageInfo infos[2]={{sampler,first->view,VK_IMAGE_LAYOUT_GENERAL},
                                  {sampler,second->view,VK_IMAGE_LAYOUT_GENERAL}};
    VkWriteDescriptorSet writes[2];
    for (unsigned i=0;i<2;i++) writes[i]=(VkWriteDescriptorSet){.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .dstSet=set,.dstBinding=i,.descriptorCount=1,.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .pImageInfo=&infos[i]};
    vkUpdateDescriptorSets(dev,2,writes,0,NULL);
}

int main(int argc, char **argv)
{
    if (argc!=8) return 2;
    setvbuf(stdout,NULL,_IONBF,0);
    unsigned w=strtoul(argv[4],NULL,10),h=strtoul(argv[5],NULL,10),layers=2,levels=1;
    bool split=!strcmp(argv[3],"split"),signed_hdr=!strcmp(argv[6],"signed");
    bool memory_only=!strcmp(argv[7],"memory");
    bool timing_only=!strcmp(argv[7],"performance");
    const char *rgtc=getenv("ROUND2_RGTC"),*kernel=getenv("ROUND2_KERNEL");
    bool one=rgtc&&!strncmp(rgtc,"bc4",3),rgtc_signed=rgtc&&strstr(rgtc,"sn");
    unsigned lanes=kernel?(unsigned)strtoul(kernel,NULL,10):(rgtc?4:1);
    if (lanes!=1&&lanes!=4&&lanes!=8&&lanes!=16) return 2;
    if (rgtc&&split) return 2;
    if (memory_only) layers=1;
    if ((!split&&strcmp(argv[3],"f16"))||!w||!h||w>4096||h>4096) return 2;
    for (unsigned dim=w>h?w:h;dim>1;dim>>=1) levels++;
    if (levels>13) return 2;
    spv_dir=argv[2];probe_check_device_capabilities=direct_capabilities;init_vulkan(argv[1]);
#define LOAD_EXTRA(n) n=(PFN_##n)vkGetDeviceProcAddr(dev,#n);if (!n) return 2;
    EXTRA_FUNCS(LOAD_EXTRA)
    proto_create_compute=(PFN_vkCreateComputePipelines)vkGetDeviceProcAddr(dev,"vkCreateComputePipelines");
    proto_dispatch=(PFN_vkCmdDispatch)vkGetDeviceProcAddr(dev,"vkCmdDispatch");
    proto_reset_query=(PFN_vkCmdResetQueryPool)vkGetDeviceProcAddr(dev,"vkCmdResetQueryPool");
    proto_stamp=(PFN_vkCmdWriteTimestamp)vkGetDeviceProcAddr(dev,"vkCmdWriteTimestamp");
    proto_results=(PFN_vkGetQueryPoolResults)vkGetDeviceProcAddr(dev,"vkGetQueryPoolResults");
    PFN_vkCreateQueryPool create_queries=(PFN_vkCreateQueryPool)vkGetDeviceProcAddr(dev,"vkCreateQueryPool");
    if (!proto_create_compute||!proto_dispatch||!proto_reset_query||!proto_stamp||!proto_results||!create_queries) return 2;
    snapshot("device_ready");
    uint64_t baseline_gpu=process_gpu_bytes();pthread_t watcher;
    if (pthread_create(&watcher,NULL,memory_watch,NULL)) return 2;
    VkFormat format=rgtc?(one?(rgtc_signed?VK_FORMAT_R8_SNORM:VK_FORMAT_R8_UNORM):(rgtc_signed?VK_FORMAT_R8G8_SNORM:VK_FORMAT_R8G8_UNORM)):
        split?VK_FORMAT_R16G16_SFLOAT:VK_FORMAT_R16G16B16A16_SFLOAT;
    unsigned block_bytes=one?8:16;
    Img target=img_new(format,w,h,levels,layers,VK_SAMPLE_COUNT_1_BIT,U_TEX|VK_IMAGE_USAGE_STORAGE_BIT);
    Img blue={0};if (split) blue=img_new(VK_FORMAT_R16_SFLOAT,w,h,levels,layers,VK_SAMPLE_COUNT_1_BIT,U_TEX|VK_IMAGE_USAGE_STORAGE_BIT);
    VkDeviceSize converted=allocation_bytes(&target)+(split?allocation_bytes(&blue):0),source_bytes=0;
    Img source[13];VkImageView destinations[13],blue_views[13];VkDeviceSize offsets[13],upload_bytes=0;
    for (unsigned level=0;level<levels;level++) {
        unsigned lw=w>>level,lh=h>>level;if (!lw) lw=1;if (!lh) lh=1;
        unsigned bw=(lw+3)/4,bh=(lh+3)/4;
        source[level]=img_new(one?VK_FORMAT_R32G32_UINT:VK_FORMAT_R32G32B32A32_UINT,bw,bh,1,layers,VK_SAMPLE_COUNT_1_BIT,U_TEX);
        source_bytes+=allocation_bytes(&source[level]);
        destinations[level]=level_view(&target,level);
        if (split) blue_views[level]=level_view(&blue,level);
        offsets[level]=upload_bytes;upload_bytes+=(VkDeviceSize)bw*bh*block_bytes*layers;
    }
    Buf upload=buf_new(upload_bytes+512,0);memset(upload.map,0xa5,upload.size);
    VkMemoryRequirements upload_req;vkGetBufferMemoryRequirements(dev,upload.buf,&upload_req);
    rng_state=0x12345678;
    VkFormat original=rgtc?(one?(rgtc_signed?VK_FORMAT_BC4_SNORM_BLOCK:VK_FORMAT_BC4_UNORM_BLOCK):(rgtc_signed?VK_FORMAT_BC5_SNORM_BLOCK:VK_FORMAT_BC5_UNORM_BLOCK)):
        signed_hdr?VK_FORMAT_BC6H_SFLOAT_BLOCK:VK_FORMAT_BC6H_UFLOAT_BLOCK;
    for (unsigned level=0;level<levels;level++) {
        unsigned count=source[level].w*source[level].h*layers;
        for (unsigned block=0;block<count;block++) fixture(upload.map+256+offsets[level]+block*block_bytes,
            original,block+level*7919,false);
    }
    printf("split_memory layout=%s size=%ux%u layers=%u levels=%u converted_bytes=%llu original_bytes=%llu upload_bytes=%llu resource_peak_bytes=%llu steady_bytes=%llu output_staging_bytes=0 resident_ram_measured=0\n",
        argv[3],w,h,layers,levels,(unsigned long long)converted,(unsigned long long)source_bytes,
        (unsigned long long)upload_req.size,(unsigned long long)(converted+source_bytes+upload_req.size),
        (unsigned long long)(converted+source_bytes));
    snapshot("source_and_target_and_upload");
    VkCommandBuffer cb=cb_begin();barrier(cb,&target,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_GENERAL);
    if (split) barrier(cb,&blue,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_GENERAL);
    for (unsigned level=0;level<levels;level++) {
        barrier(cb,&source[level],VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_GENERAL);
        VkBufferImageCopy copy={.bufferOffset=256+offsets[level],
            .imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,layers},
            .imageExtent={source[level].w,source[level].h,1}};
        vkCmdCopyBufferToImage(cb,upload.buf,source[level].img,VK_IMAGE_LAYOUT_GENERAL,1,&copy);
    }
    mem_barrier(cb);finish(cb);drop_buffer(&upload);snapshot("upload_released");
    VkDescriptorSetLayoutBinding bindings[3];
    for (unsigned i=0;i<3;i++) bindings[i]=(VkDescriptorSetLayoutBinding){i,i?VK_DESCRIPTOR_TYPE_STORAGE_IMAGE:VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL};
    VkDescriptorSetLayoutCreateInfo dci={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount=split?3:2,.pBindings=bindings};
    VkDescriptorSetLayout compute_dsl;VKC(vkCreateDescriptorSetLayout(dev,&dci,NULL,&compute_dsl));
    VkPushConstantRange range={VK_SHADER_STAGE_COMPUTE_BIT,0,48};
    VkPipelineLayoutCreateInfo lci={.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount=1,.pSetLayouts=&compute_dsl,.pushConstantRangeCount=1,.pPushConstantRanges=&range};
    VkPipelineLayout compute_layout;VKC(vkCreatePipelineLayout(dev,&lci,NULL,&compute_layout));
    VkDescriptorPoolSize sizes[2]={{VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,levels},{VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,levels*2}};
    VkDescriptorPoolCreateInfo pci={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets=levels,.poolSizeCount=2,.pPoolSizes=sizes};
    VkDescriptorPool pool;VKC(vkCreateDescriptorPool(dev,&pci,NULL,&pool));
    VkDescriptorSet sets[13];
    for (unsigned level=0;level<levels;level++) {
        VkDescriptorSetAllocateInfo ai={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
            .descriptorPool=pool,.descriptorSetCount=1,.pSetLayouts=&compute_dsl};
        VKC(vkAllocateDescriptorSets(dev,&ai,&sets[level]));
        VkDescriptorImageInfo infos[3]={{VK_NULL_HANDLE,source[level].view,VK_IMAGE_LAYOUT_GENERAL},
            {VK_NULL_HANDLE,destinations[level],VK_IMAGE_LAYOUT_GENERAL},
            {VK_NULL_HANDLE,split?blue_views[level]:destinations[level],VK_IMAGE_LAYOUT_GENERAL}};
        VkWriteDescriptorSet writes[3];
        for (unsigned i=0;i<dci.bindingCount;i++) writes[i]=(VkWriteDescriptorSet){.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstSet=sets[level],.dstBinding=i,.descriptorCount=1,.descriptorType=bindings[i].descriptorType,.pImageInfo=&infos[i]};
        vkUpdateDescriptorSets(dev,dci.bindingCount,writes,0,NULL);
    }
    unsigned codec=signed_hdr?5:4;VkSpecializationMapEntry map={0,0,4};VkSpecializationInfo spec={1,&map,4,&codec};
    char compute_name[80];
    if (rgtc) snprintf(compute_name,sizeof(compute_name),"direct-%s-lanes%u.comp",rgtc,lanes);
    else if (kernel) snprintf(compute_name,sizeof(compute_name),"direct-%s-lanes%u.comp",split?"split":"f16",lanes);
    else snprintf(compute_name,sizeof(compute_name),"direct-%s.comp",split?"split":"f16");
    VkComputePipelineCreateInfo cci={.sType=VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage={.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_COMPUTE_BIT,
                .module=shader(compute_name),.pName="main",.pSpecializationInfo=&spec},
        .layout=compute_layout,.basePipelineIndex=-1};
    VkPipeline compute;double started=clock_ms();VKC(proto_create_compute(dev,VK_NULL_HANDLE,1,&cci,NULL,&compute));
    VkPipeline compare_compute=VK_NULL_HANDLE;bool compare=getenv("ROUND2_COMPARE")!=NULL;
    if (compare) {
        if (rgtc||lanes!=1) return 2;
        cci.stage.module=shader(split?"direct-split-lanes4.comp":"direct-f16-lanes4.comp");
        VKC(proto_create_compute(dev,VK_NULL_HANDLE,1,&cci,NULL,&compare_compute));
    }
    printf("split_pipeline layout=%s sign=%s compile_ms=%.6f real_driver_decoder=1 transparent_driver_integration=0\n",argv[3],argv[6],clock_ms()-started);
    VkQueryPoolCreateInfo qi={.sType=VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,.queryType=VK_QUERY_TYPE_TIMESTAMP,.queryCount=2};
    VKC(create_queries(dev,&qi,NULL,&proto_queries));
    for (unsigned phase=0;phase<2;phase++) {
      for (unsigned sample=0;sample<(compare?(phase?6u:2u):1u);sample++) {
        unsigned variant=compare?(phase?(sample/2u+sample%2u)%2u:sample%2u):0u;
        unsigned kernel_lanes=variant?4:lanes;
        unsigned warm_repeats=getenv("ROUND2_REPEATS")?(unsigned)strtoul(getenv("ROUND2_REPEATS"),NULL,10):8;
        if (!warm_repeats||warm_repeats>256) return 2;
        unsigned repeats=phase?warm_repeats:1;
        cb=cb_begin();proto_reset_query(cb,proto_queries,0,2);
        vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_COMPUTE,variant?compare_compute:compute);
        proto_stamp(cb,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,proto_queries,0);
        for (unsigned repeat=0;repeat<repeats;repeat++) for (unsigned level=0;level<levels;level++) {
            unsigned lw=w>>level,lh=h>>level;if (!lw) lw=1;if (!lh) lh=1;
            uint32_t pc[12]={0,0,0,codec,1,lw,lh};
            vkCmdBindDescriptorSets(cb,VK_PIPELINE_BIND_POINT_COMPUTE,compute_layout,0,1,&sets[level],0,NULL);
            vkCmdPushConstants(cb,compute_layout,VK_SHADER_STAGE_COMPUTE_BIT,0,48,pc);
            unsigned columns=(rgtc?kernel_lanes<=4:kernel_lanes==4)?4:2;
            unsigned tile_x=kernel_lanes==1&&!rgtc?32:columns*4,tile_y=kernel_lanes==1&&!rgtc?32:(64/kernel_lanes/columns)*4;
            mem_barrier(cb);proto_dispatch(cb,(lw+tile_x-1)/tile_x,(lh+tile_y-1)/tile_y,layers);
        }
        mem_barrier(cb);proto_stamp(cb,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,proto_queries,1);finish(cb);
        printf("split_conversion layout=%s phase=%s gpu_ms_per_chain=%.6f repeats=%u includes_output_copy=0 variant=%s sample=%u\n",argv[3],phase?"warm":"first",query_ms()/repeats,repeats,compare?(variant?"lanes4":"baseline"):"single",sample);
      }
    }
    snapshot("conversion_complete");
    atomic_store(&memory_stop,true);if (pthread_join(watcher,NULL)) return 2;
    printf("split_measured_memory baseline_gpu_bytes=%llu sampled_gpu_peak_bytes=%llu peak_delta_bytes=%llu samples=%llu interval_us=5000 includes_pipeline_and_context=1\n",
        (unsigned long long)baseline_gpu,(unsigned long long)sampled_gpu_peak,
        (unsigned long long)(sampled_gpu_peak>baseline_gpu?sampled_gpu_peak-baseline_gpu:0),
        (unsigned long long)memory_samples);
    if (memory_only) {printf("split_test=DONE sampling_tested=0\n");return 0;}
    VkDescriptorSetLayoutBinding sampled[2];
    for (unsigned i=0;i<2;i++) sampled[i]=(VkDescriptorSetLayoutBinding){i,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,NULL};
    dci.bindingCount=2;dci.pBindings=sampled;VKC(vkCreateDescriptorSetLayout(dev,&dci,NULL,&dsl));
    range=(VkPushConstantRange){VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,64};
    lci.pSetLayouts=&dsl;lci.pPushConstantRanges=&range;VKC(vkCreatePipelineLayout(dev,&lci,NULL,&playout));
    VkDescriptorSetAllocateInfo sai={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool=dpool,.descriptorSetCount=1,.pSetLayouts=&dsl};
    VkDescriptorSet sample_set;VKC(vkAllocateDescriptorSets(dev,&sai,&sample_set));
    VkSpecializationMapEntry entries[3]={{0,0,4},{1,4,4},{2,8,4}};unsigned values[3]={split,0,0};
    VkSpecializationInfo fs_spec={3,entries,sizeof(values),values};probe_fs_spec=&fs_spec;
    unsigned outw=w>128?128:w,outh=h>128?128:h,guards=0;
    if (timing_only) {outw=w;outh=h;}
    const char *dump=getenv("PROTO_DUMP");
    FILE *capture=NULL;
    if (dump) {
        char filename[1024];if (snprintf(filename,sizeof(filename),"%s.samples",dump)>=(int)sizeof(filename)) return 2;
        capture=fopen(filename,"wb");if (!capture) return 2;
    }
    for (unsigned operation=0;operation<5;operation++) for (unsigned component=0;component<(operation==4?4u:1u);component++) {
        values[1]=operation;values[2]=component;
        Target placeholder=target_begin(VK_FORMAT_R32G32B32A32_SFLOAT,outw,outh);
        vkCmdEndRenderPass(placeholder.cb);finish(placeholder.cb);
        PipeDesc pd=pipe_defaults(placeholder.rp,"fstri.vert","bcn-split-mips.frag",1);VkPipeline graphics=pipe_new(&pd);
        for (unsigned filtered=0;filtered<2;filtered++) {
            VkSampler sampler=smp_new((SmpDesc){.filter=filtered?VK_FILTER_LINEAR:VK_FILTER_NEAREST,
                .mip=filtered?VK_SAMPLER_MIPMAP_MODE_LINEAR:VK_SAMPLER_MIPMAP_MODE_NEAREST,
                .addr=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,.maxlod=(float)(levels-1)});
            sampled_set(sample_set,sampler,&target,split?&blue:&target);
            if (!timing_only) for (unsigned level=0;level<levels;level++) for (unsigned layer=0;layer<layers;layer++) {
                float lod=(float)level+(filtered&&level+1<levels?0.5f:0.0f),scale=exp2f(lod);
                float pc[16]={0,0,1.0f/outw,1.0f/outh,0.25f,0.25f,lod,(float)layer,scale/w,0,0,scale/h};
                if (operation==1||operation==4) {pc[2]=scale/w;pc[3]=scale/h;}
                Target frame=target_begin(VK_FORMAT_R32G32B32A32_SFLOAT,outw,outh);
                vkCmdBindPipeline(frame.cb,VK_PIPELINE_BIND_POINT_GRAPHICS,graphics);ds_bind(frame.cb,sample_set);push(frame.cb,pc);
                vkCmdDraw(frame.cb,3,1,0,0);vkCmdEndRenderPass(frame.cb);finish(frame.cb);
                Buf readback=buf_new((size_t)outw*outh*16+512,0);read_image(&frame.rt,&readback,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
                for (unsigned i=0;i<256;i++) guards+=readback.map[i]!=0xa5||readback.map[256+(size_t)outw*outh*16+i]!=0xa5;
                if (capture) {
                    uint32_t header[8]={operation,component,filtered,level,layer,outw,outh,outw*outh*16};
                    if (fwrite(header,1,sizeof(header),capture)!=sizeof(header)||
                        fwrite(readback.map+256,1,header[7],capture)!=header[7]) return 2;
                }
                drop_buffer(&readback);vkDestroyFramebuffer(dev,frame.fb,NULL);vkDestroyRenderPass(dev,frame.rp,NULL);drop_image(&frame.rt);
            }
            cb=cb_begin();proto_reset_query(cb,proto_queries,0,2);finish(cb);
            Target timing=target_begin(VK_FORMAT_R32G32B32A32_SFLOAT,outw,outh);
            vkCmdBindPipeline(timing.cb,VK_PIPELINE_BIND_POINT_GRAPHICS,graphics);ds_bind(timing.cb,sample_set);
            float pc[16]={0,0,1.0f/outw,1.0f/outh,0.25f,0.25f,0.5f,1.0f,1.0f/w,0,0,1.0f/h};push(timing.cb,pc);
            proto_stamp(timing.cb,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,proto_queries,0);
            for (unsigned i=0;i<32;i++) vkCmdDraw(timing.cb,3,1,0,0);
            vkCmdEndRenderPass(timing.cb);proto_stamp(timing.cb,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,proto_queries,1);finish(timing.cb);
            printf("split_sampling layout=%s operation=%u component=%u filter=%u gpu_ms_per_draw=%.6f captures=%u\n",argv[3],operation,component,filtered,query_ms()/32,levels*layers);
            vkDestroyFramebuffer(dev,timing.fb,NULL);vkDestroyRenderPass(dev,timing.rp,NULL);drop_image(&timing.rt);vkDestroySampler(dev,sampler,NULL);
        }
        vkDestroyPipeline(dev,graphics,NULL);vkDestroyFramebuffer(dev,placeholder.fb,NULL);vkDestroyRenderPass(dev,placeholder.rp,NULL);drop_image(&placeholder.rt);
    }
    if (capture&&fclose(capture)) return 2;
    printf("split_test=%s guard_violations=%u real_driver_decoder=1 transparent_driver_integration=0 games_tested=0\n",guards?"FAIL":"DONE",guards);
    return guards?1:0;
}
