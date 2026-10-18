#define QUASAR_BCN_STORAGE_NO_MAIN
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#include "vk-bcn-storage-prototype.c"
#pragma clang diagnostic pop

static void capabilities(void)
{
    VkPhysicalDeviceFeatures have;vkGetPhysicalDeviceFeatures(phys,&have);
    if (!have.shaderStorageImageExtendedFormats) exit(3);
    feats.shaderStorageImageExtendedFormats=VK_TRUE;
}
static VkImageView array_view(Img *image)
{
    VkImageViewCreateInfo ci={.sType=VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,.image=image->img,
        .viewType=VK_IMAGE_VIEW_TYPE_2D_ARRAY,.format=image->fmt,
        .subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,image->layers}};
    VkImageView view;VKC(vkCreateImageView(dev,&ci,NULL,&view));return view;
}
static void read_pixels(Img *image,Buf *readback)
{
    VkCommandBuffer cb=cb_begin();mem_barrier(cb);
    VkBufferImageCopy copy={.bufferOffset=256,.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,image->layers},.imageExtent={image->w,image->h,1}};
    vkCmdCopyImageToBuffer(cb,image->img,VK_IMAGE_LAYOUT_GENERAL,readback->buf,1,&copy);mem_barrier(cb);finish(cb);
}
int main(int argc,char **argv)
{
    if (argc!=7) return 2;
    setvbuf(stdout,NULL,_IONBF,0);
    unsigned w=strtoul(argv[3],NULL,10),h=strtoul(argv[4],NULL,10),layers=!strcmp(argv[6],"random")?2:1;
    bool signed_bc=!strcmp(argv[5],"signed"),exhaustive=!strcmp(argv[6],"exhaustive");
    if (!w||!h||w>4096||h>4096||(exhaustive&&(w!=1024||h!=1024))) return 2;
    spv_dir=argv[2];probe_check_device_capabilities=capabilities;init_vulkan(argv[1]);
#define BC4_LOAD(n) n=(PFN_##n)vkGetDeviceProcAddr(dev,#n);if (!n) return 2;
    EXTRA_FUNCS(BC4_LOAD)
    uint64_t baseline_gpu=process_gpu_bytes();pthread_t watcher;
    if (pthread_create(&watcher,NULL,memory_watch,NULL)) return 2;
    proto_create_compute=(PFN_vkCreateComputePipelines)vkGetDeviceProcAddr(dev,"vkCreateComputePipelines");
    proto_dispatch=(PFN_vkCmdDispatch)vkGetDeviceProcAddr(dev,"vkCmdDispatch");
    proto_reset_query=(PFN_vkCmdResetQueryPool)vkGetDeviceProcAddr(dev,"vkCmdResetQueryPool");
    proto_stamp=(PFN_vkCmdWriteTimestamp)vkGetDeviceProcAddr(dev,"vkCmdWriteTimestamp");
    proto_results=(PFN_vkGetQueryPoolResults)vkGetDeviceProcAddr(dev,"vkGetQueryPoolResults");
    PFN_vkCreateQueryPool create_queries=(PFN_vkCreateQueryPool)vkGetDeviceProcAddr(dev,"vkCreateQueryPool");
    if (!proto_create_compute||!proto_dispatch||!proto_reset_query||!proto_stamp||!proto_results||!create_queries) return 2;
    unsigned bw=(w+3)/4,bh=(h+3)/4;size_t count=(size_t)bw*bh*layers,bytes=(size_t)w*h*layers;
    Buf upload=buf_new(count*8+512,0);memset(upload.map,0xa5,upload.size);rng_state=0x5aef6817;
    for (size_t i=0;i<count;i++) {
        uint8_t *block=upload.map+256+i*8;
        if (exhaustive) {
            memset(block,0,8);block[0]=i&255;block[1]=(i>>8)&255;
            for (unsigned p=0;p<16;p++) {unsigned selector=p%8,bit=16+3*p;for (unsigned b=0;b<3;b++) block[(bit+b)/8]|=((selector>>b)&1)<<((bit+b)%8);}
        } else make_block(block,signed_bc?VK_FORMAT_BC4_SNORM_BLOCK:VK_FORMAT_BC4_UNORM_BLOCK,(unsigned)i);
    }
    Img source=img_new(VK_FORMAT_R32G32_UINT,bw,bh,1,layers,VK_SAMPLE_COUNT_1_BIT,U_TEX);
    Img target=img_new(signed_bc?VK_FORMAT_R8_SNORM:VK_FORMAT_R8_UNORM,w,h,1,layers,VK_SAMPLE_COUNT_1_BIT,U_TEX|VK_IMAGE_USAGE_STORAGE_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
    VkImageView views[2]={array_view(&source),array_view(&target)};
    Buf readback=buf_new(bytes+512,0);memset(readback.map,0xa5,readback.size);
    VkCommandBuffer cb=cb_begin();barrier(cb,&source,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_GENERAL);barrier(cb,&target,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_GENERAL);
    VkBufferImageCopy copy={.bufferOffset=256,.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,layers},.imageExtent={bw,bh,1}};
    vkCmdCopyBufferToImage(cb,upload.buf,source.img,VK_IMAGE_LAYOUT_GENERAL,1,&copy);mem_barrier(cb);finish(cb);
    VkDescriptorSetLayoutBinding bindings[2]={{0,VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL},{1,VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL}};
    VkDescriptorSetLayoutCreateInfo dci={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,.bindingCount=2,.pBindings=bindings};
    VkDescriptorSetLayout dslocal;VKC(vkCreateDescriptorSetLayout(dev,&dci,NULL,&dslocal));
    VkPushConstantRange range={VK_SHADER_STAGE_COMPUTE_BIT,0,48};VkPipelineLayoutCreateInfo lci={.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,.setLayoutCount=1,.pSetLayouts=&dslocal,.pushConstantRangeCount=1,.pPushConstantRanges=&range};
    VkPipelineLayout layout;VKC(vkCreatePipelineLayout(dev,&lci,NULL,&layout));
    VkDescriptorPoolSize sizes[2]={{VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,1},{VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,1}};
    VkDescriptorPoolCreateInfo pci={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,.maxSets=1,.poolSizeCount=2,.pPoolSizes=sizes};VkDescriptorPool pool;VKC(vkCreateDescriptorPool(dev,&pci,NULL,&pool));
    VkDescriptorSetAllocateInfo ai={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,.descriptorPool=pool,.descriptorSetCount=1,.pSetLayouts=&dslocal};VkDescriptorSet set;VKC(vkAllocateDescriptorSets(dev,&ai,&set));
    VkDescriptorImageInfo infos[2]={{VK_NULL_HANDLE,views[0],VK_IMAGE_LAYOUT_GENERAL},{VK_NULL_HANDLE,views[1],VK_IMAGE_LAYOUT_GENERAL}};
    VkWriteDescriptorSet writes[2];for (unsigned i=0;i<2;i++) writes[i]=(VkWriteDescriptorSet){.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=set,.dstBinding=i,.descriptorCount=1,.descriptorType=bindings[i].descriptorType,.pImageInfo=&infos[i]};vkUpdateDescriptorSets(dev,2,writes,0,NULL);
    const unsigned methods[4]={0,4,3,5};
    unsigned method_count=getenv("BC4_PAIR")?2:4;
    unsigned batches=getenv("BC4_PAIR")?7:4;
    VkPipeline kernels[4];for (unsigned k=0;k<method_count;k++) {
        unsigned method=methods[k];
        char name[80];snprintf(name,sizeof(name),"bc4-%s-method%u.comp",signed_bc?"signed":"unsigned",method);
        VkComputePipelineCreateInfo ci={.sType=VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,.stage={.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_COMPUTE_BIT,.module=shader(name),.pName="main"},.layout=layout,.basePipelineIndex=-1};
        VKC(proto_create_compute(dev,VK_NULL_HANDLE,1,&ci,NULL,&kernels[k]));
    }
    VkQueryPoolCreateInfo qi={.sType=VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,.queryType=VK_QUERY_TYPE_TIMESTAMP,.queryCount=2};VKC(create_queries(dev,&qi,NULL,&proto_queries));
    uint8_t *baseline=malloc(bytes);if (!baseline) return 2;
    uint32_t pc[12]={0,0,0,signed_bc?1:0,1,w,h};unsigned wrong=0,guards=0;
    if (getenv("BC4_PAIR")) {
        cb=cb_begin();vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_COMPUTE,kernels[0]);vkCmdBindDescriptorSets(cb,VK_PIPELINE_BIND_POINT_COMPUTE,layout,0,1,&set,0,NULL);vkCmdPushConstants(cb,layout,VK_SHADER_STAGE_COMPUTE_BIT,0,48,pc);
        for (unsigned i=0;i<512;i++) {mem_barrier(cb);proto_dispatch(cb,(w+15)/16,(h+15)/16,layers);}
        finish(cb);
    }
    for (unsigned batch=0;batch<batches;batch++) for (unsigned order=0;order<method_count;order++) {
        unsigned k=batch%2?method_count-1-order:order,method=methods[k],repeats=batch?256:1;
        cb=cb_begin();proto_reset_query(cb,proto_queries,0,2);vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_COMPUTE,kernels[k]);vkCmdBindDescriptorSets(cb,VK_PIPELINE_BIND_POINT_COMPUTE,layout,0,1,&set,0,NULL);vkCmdPushConstants(cb,layout,VK_SHADER_STAGE_COMPUTE_BIT,0,48,pc);proto_stamp(cb,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,proto_queries,0);
        for (unsigned i=0;i<repeats;i++) {mem_barrier(cb);proto_dispatch(cb,(w+15)/16,(h+15)/16,layers);}
        mem_barrier(cb);proto_stamp(cb,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,proto_queries,1);finish(cb);
        printf("bc4_kernel method=%u phase=%s batch=%u size=%ux%u layers=%u sign=%s gpu_ms=%.6f repeats=%u\n",method,batch?"warm":"first",batch,w,h,layers,argv[5],query_ms()/repeats,repeats);
        if (!batch) {
            read_pixels(&target,&readback);
            if (!method) memcpy(baseline,readback.map+256,bytes);
            else {unsigned difference=0;for (size_t i=0;i<bytes;i++) difference+=baseline[i]!=readback.map[256+i];wrong+=difference;printf("bc4_equivalence method=%u bytes=%zu differences=%u exhaustive_endpoints=%u\n",method,bytes,difference,exhaustive?65536:0);}
        }
    }
    for (unsigned i=0;i<256;i++) guards+=readback.map[i]!=0xa5||readback.map[256+bytes+i]!=0xa5;
    atomic_store(&memory_stop,true);if (pthread_join(watcher,NULL)) return 2;
    printf("bc4_memory baseline_gpu_bytes=%llu sampled_gpu_peak_bytes=%llu samples=%llu interval_us=5000 output_staging_bytes=0 readback_bytes=%zu\n",(unsigned long long)baseline_gpu,(unsigned long long)sampled_gpu_peak,(unsigned long long)memory_samples,bytes+512);
    printf("bc4_probe=%s wrong=%u guard_violations=%u gpu_tested=1 games_tested=0\n",wrong||guards?"FAIL":"PASS",wrong,guards);
    return wrong||guards?1:0;
}
