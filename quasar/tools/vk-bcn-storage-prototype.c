#define QUASAR_BCN_PATTERN_NO_MAIN
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#include "vk-bcn-pattern-probe.c"
#pragma clang diagnostic pop
#include "util/format_rgb9e5.h"
#include "vk-bcn-memory-watch.inc"

static PFN_vkCreateComputePipelines proto_create_compute;
static PFN_vkCmdDispatch proto_dispatch;
static PFN_vkCmdResetQueryPool proto_reset_query;
static PFN_vkCmdWriteTimestamp proto_stamp;
static PFN_vkGetQueryPoolResults proto_results;
static VkQueryPool proto_queries;

static double clock_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec*1000.0+t.tv_nsec/1000000.0;
}

static void put_bits(uint8_t *data, unsigned *cursor, unsigned value, unsigned count)
{
    for (unsigned i=0;i<count;i++,(*cursor)++)
        data[*cursor/8] |= ((value>>i)&1u)<<(*cursor%8);
}

static void fixture(uint8_t *data, VkFormat format, unsigned block, bool smooth)
{
    make_block(data,format,block);
    if (format == VK_FORMAT_BC6H_UFLOAT_BLOCK || format == VK_FORMAT_BC6H_SFLOAT_BLOCK) {
        const unsigned legal[] = {0,1,2,6,10,14,18,22,26,30,3,7,11,15};
        unsigned mode=legal[block%ARRAY_LEN(legal)], mask=mode<2?3:31;
        data[0]=(data[0]&~mask)|mode;
    } else if (smooth && format == VK_FORMAT_BC5_UNORM_BLOCK) {
        for (unsigned c=0;c<2;c++) {
            data[c*8]=144+(block%5); data[c*8+1]=112+(block%5);
            uint64_t selectors=0;
            for (unsigned i=0;i<16;i++) selectors|=(uint64_t)(2+(c?i/4:i%4))<<(3*i);
            for (unsigned i=0;i<6;i++) data[c*8+2+i]=selectors>>(8*i);
        }
    } else if (smooth && format == VK_FORMAT_BC7_UNORM_BLOCK) {
        memset(data,0,16); unsigned cursor=0;
        put_bits(data,&cursor,64,7);
        const unsigned endpoints[8]={48,96,64,112,80,128,0,254};
        for (unsigned i=0;i<8;i++) put_bits(data,&cursor,endpoints[i]/2,7);
        put_bits(data,&cursor,0,2);
        for (unsigned i=0;i<16;i++) put_bits(data,&cursor,(i%4+i/4)*2,i?4:3);
    }
}

static VkDeviceSize image_requirement(VkFormat format, unsigned width, unsigned height)
{
    VkImageCreateInfo ci={.sType=VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,.imageType=VK_IMAGE_TYPE_2D,
        .format=format,.extent={width,height,1},.mipLevels=1,.arrayLayers=1,.samples=VK_SAMPLE_COUNT_1_BIT,
        .tiling=VK_IMAGE_TILING_OPTIMAL,.usage=U_TEX|VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
        .sharingMode=VK_SHARING_MODE_EXCLUSIVE,.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED};
    VkImage image; VKC(vkCreateImage(dev,&ci,NULL,&image));
    VkMemoryRequirements req; vkGetImageMemoryRequirements(dev,image,&req);
    vkDestroyImage(dev,image,NULL); return req.size;
}

static VkDeviceSize buffer_requirement(VkDeviceSize bytes)
{
    VkBufferCreateInfo ci={.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,.size=bytes,
        .usage=VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        .sharingMode=VK_SHARING_MODE_EXCLUSIVE};
    VkBuffer buffer; VKC(vkCreateBuffer(dev,&ci,NULL,&buffer));
    VkMemoryRequirements req; vkGetBufferMemoryRequirements(dev,buffer,&req);
    vkDestroyBuffer(dev,buffer,NULL); return req.size;
}

static double query_ms(void)
{
    uint64_t ticks[2];
    VKC(proto_results(dev,proto_queries,0,2,sizeof(ticks),ticks,sizeof(uint64_t),VK_QUERY_RESULT_64_BIT|VK_QUERY_RESULT_WAIT_BIT));
    return (ticks[1]-ticks[0])*(double)props.limits.timestampPeriod/1000000.0;
}

static void copy_output(VkCommandBuffer cb, Buf *source, Img *target, unsigned pitch)
{
    VkBufferImageCopy copy={.bufferOffset=256,.bufferRowLength=pitch,
        .imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={target->w,target->h,1}};
    vkCmdCopyBufferToImage(cb,source->buf,target->img,VK_IMAGE_LAYOUT_GENERAL,1,&copy);
}

static void write_file(const char *prefix, const char *suffix, const void *data, size_t bytes)
{
    if (!prefix) return;
    char path[1024];
    if (snprintf(path,sizeof(path),"%s.%s",prefix,suffix)>=(int)sizeof(path)) exit(2);
    FILE *f=fopen(path,"wb");
    if (!f || fwrite(data,1,bytes,f)!=bytes || fclose(f)) exit(2);
}

#ifndef QUASAR_BCN_STORAGE_NO_MAIN
static const char *extra_shader_name(const char *mode)
{
    if (mode[0]=='-') mode++;
    if (!strcmp(mode,"2")) return "proto-bc7-astc-extra-2.comp";
    if (!strcmp(mode,"6")) return "proto-bc7-astc-extra-6.comp";
    if (!strcmp(mode,"late32")) return "proto-bc7-astc-late32.comp";
    if (!strcmp(mode,"late64")) return "proto-bc7-astc-late64.comp";
    if (!strcmp(mode,"late128")) return "proto-bc7-astc-late128.comp";
    return "proto-bc7-astc-extra-selected.comp";
}
int main(int argc, char **argv)
{
    if (argc!=7) return 2;
    setvbuf(stdout,NULL,_IONBF,0);
    const char *name=argv[3], *dump=getenv("PROTO_DUMP");
    unsigned w=strtoul(argv[4],NULL,10),h=strtoul(argv[5],NULL,10);
    if (!w||!h||w>4096||h>4096) return 2;
    bool bc5=!strncmp(name,"bc5-",4),bc7=!strncmp(name,"bc7",3),hdr=!strncmp(name,"bc6",3);
    bool signed_hdr=!strncmp(name,"bc6s",4),astc=strstr(name,"astc")!=NULL;
    bool srgb=!strncmp(name,"bc7s",4),split=strstr(name,"split")!=NULL;
    bool rgb9=strstr(name,"rgb9")!=NULL,only=strstr(name,"only")!=NULL;
    bool cooperative=(bc5||bc7)&&astc&&getenv("PROTO_COOPERATIVE");
    bool parallel=cooperative&&bc7&&getenv("PROTO_PARALLEL");
    bool parallel_linear=parallel&&!strcmp(getenv("PROTO_PARALLEL"),"2");
    bool raw_compare=astc&&getenv("PROTO_RAW_COMPARE");
    bool deferred=bc7&&cooperative&&(getenv("PROTO_DEFERRED")||getenv("PROTO_COMPARE_DEFERRED"));
    if (raw_compare&&dump) return 2;
    if ((!bc5&&!bc7&&!hdr)||(hdr&&astc)||(!hdr&&(split||rgb9||only))) return 2;
    VkFormat source_format=bc5?VK_FORMAT_BC5_UNORM_BLOCK:bc7?VK_FORMAT_BC7_UNORM_BLOCK:
        signed_hdr?VK_FORMAT_BC6H_SFLOAT_BLOCK:VK_FORMAT_BC6H_UFLOAT_BLOCK;
    VkFormat target_format=astc?(srgb?VK_FORMAT_ASTC_4x4_SRGB_BLOCK:VK_FORMAT_ASTC_4x4_UNORM_BLOCK):
        rgb9?VK_FORMAT_E5B9G9R9_UFLOAT_PACK32:split?VK_FORMAT_R16G16_SFLOAT:
        hdr?VK_FORMAT_R16G16B16A16_SFLOAT:bc5?VK_FORMAT_R8G8_UNORM:
        srgb?VK_FORMAT_R8G8B8A8_SRGB:VK_FORMAT_R8G8B8A8_UNORM;
    unsigned bytes=astc?16:hdr?(split||rgb9?4:8):bc5?2:4;
    unsigned cols=(w+3)/4,rows=(h+3)/4,pitch=cols*4,padded_h=rows*4;
    size_t input_bytes=(size_t)cols*rows*16;
    size_t output_bytes=astc?input_bytes:(size_t)pitch*padded_h*bytes;
    if (raw_compare) output_bytes=(size_t)pitch*padded_h*(bc5?2:4);
    size_t second_bytes=split?(size_t)pitch*padded_h*2:deferred?(size_t)cols*rows*4:4;
    probe_astc_ldr=astc; spv_dir=argv[2]; init_vulkan(argv[1]);
#define PROTO_LOAD(type,name_,entry) type name_=(type)vkGetDeviceProcAddr(dev,entry); if (!name_) return 2
#define EXTRA_PROTO(n) n=(PFN_##n)vkGetDeviceProcAddr(dev,#n); if (!n) return 2;
    EXTRA_FUNCS(EXTRA_PROTO)
    proto_create_compute=(PFN_vkCreateComputePipelines)vkGetDeviceProcAddr(dev,"vkCreateComputePipelines");
    proto_dispatch=(PFN_vkCmdDispatch)vkGetDeviceProcAddr(dev,"vkCmdDispatch");
    proto_reset_query=(PFN_vkCmdResetQueryPool)vkGetDeviceProcAddr(dev,"vkCmdResetQueryPool");
    proto_stamp=(PFN_vkCmdWriteTimestamp)vkGetDeviceProcAddr(dev,"vkCmdWriteTimestamp");
    proto_results=(PFN_vkGetQueryPoolResults)vkGetDeviceProcAddr(dev,"vkGetQueryPoolResults");
    PROTO_LOAD(PFN_vkCreateQueryPool,create_queries,"vkCreateQueryPool");
    if (!proto_create_compute||!proto_dispatch||!proto_reset_query||!proto_stamp||!proto_results) return 2;
    VkFormatFeatureFlags required=VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT|VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;
    if ((fmt_features(target_format,false)&required)!=required ||
        (split && (fmt_features(VK_FORMAT_R16_SFLOAT,false)&required)!=required)) {
        printf("storage_prototype=SKIP unsupported_format=%u\n",target_format); return 3;
    }
    uint64_t baseline_gpu=process_gpu_bytes();pthread_t watcher;
    if (pthread_create(&watcher,NULL,memory_watch,NULL)) return 2;
    VkDeviceSize retained=only?0:buffer_requirement(16*1024*1024);
    VkDeviceSize target_req=image_requirement(target_format,4096,4096)+
        (split?image_requirement(VK_FORMAT_R16_SFLOAT,4096,4096):0);
    VkDeviceSize temporary=buffer_requirement(astc?16*1024*1024:(VkDeviceSize)4096*4096*bytes)+
        (split?buffer_requirement(32*1024*1024):0)+(deferred?buffer_requirement(4*1024*1024):0);
    printf("storage_memory case=%s size=4096x4096 steady_bytes=%llu target_bytes=%llu retained_original_bytes=%llu conversion_resource_peak_bytes=%llu resident_ram_measured=0 integrated_driver=0\n",
        name,(unsigned long long)(retained+target_req),(unsigned long long)target_req,
        (unsigned long long)retained,(unsigned long long)(target_req+temporary+buffer_requirement(16*1024*1024)));
    Buf input=buf_new(input_bytes+512,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    Buf output=buf_new(output_bytes+512,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    Buf second=buf_new(second_bytes+512,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    memset(input.map,0xa5,input.size); memset(output.map,0xa5,output.size); memset(second.map,0xa5,second.size);
    float *reference=calloc((size_t)w*h*4,sizeof(float)); if (!reference) return 2;
    rng_state=0x12345678;
    if (getenv("PROTO_SEED")) rng_state^=(uint32_t)strtoul(getenv("PROTO_SEED"),NULL,0);
    for (unsigned by=0;by<rows;by++) for (unsigned bx=0;bx<cols;bx++) {
        uint8_t *block=input.map+256+((size_t)by*cols+bx)*16;
        unsigned fixture_index=by*cols+bx;
        if (bc7&&!strncmp(argv[6],"mode",4)) {
            if (strlen(argv[6])!=5||argv[6][4]<'0'||argv[6][4]>'7') return 2;
            fixture_index=fixture_index*8u+(unsigned)(argv[6][4]-'0');
        }
        fixture(block,source_format,fixture_index,!strcmp(argv[6],"smooth"));
        float decoded[64];
        if (hdr) decompress_rgb_float(4,4,block,16,decoded,64,signed_hdr);
        else {
            uint8_t rgba[64]; decode_block(block,source_format,rgba);
            for (unsigned i=0;i<64;i++) decoded[i]=rgba[i]/255.0f;
            if (srgb) for (unsigned p=0;p<16;p++) for (unsigned c=0;c<3;c++) {
                float v=decoded[p*4+c]; decoded[p*4+c]=v<=0.04045f?v/12.92f:powf((v+0.055f)/1.055f,2.4f);
            }
        }
        for (unsigned y=0;y<4&&by*4+y<h;y++) for (unsigned x=0;x<4&&bx*4+x<w;x++) {
            float *pixel=reference+((size_t)(by*4+y)*w+bx*4+x)*4;
            memcpy(pixel,decoded+(y*4+x)*4,16); if (hdr) pixel[3]=1;
        }
    }
    write_file(dump,"reference.f32",reference,(size_t)w*h*16);
    write_file(dump,"source.bcn",input.map+256,input_bytes);
    float *carrier_reference=NULL;
    if (rgb9) {
        carrier_reference=calloc((size_t)w*h*4,sizeof(float));if (!carrier_reference) return 2;
        for (unsigned i=0;i<w*h;i++) {
            rgb9e5_to_float3(float3_to_rgb9e5(reference+i*4),carrier_reference+i*4);
            carrier_reference[i*4+3]=1;
        }
        write_file(dump,"carrier-reference.f32",carrier_reference,(size_t)w*h*16);
    }
    VkDescriptorSetLayoutBinding bindings[3];
    for (unsigned i=0;i<3;i++) bindings[i]=(VkDescriptorSetLayoutBinding){i,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL};
    VkDescriptorSetLayoutCreateInfo dci={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,.bindingCount=3,.pBindings=bindings};
    VkDescriptorSetLayout compute_dsl; VKC(vkCreateDescriptorSetLayout(dev,&dci,NULL,&compute_dsl));
    VkPushConstantRange range={VK_SHADER_STAGE_COMPUTE_BIT,0,16};
    VkPipelineLayoutCreateInfo lci={.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,.setLayoutCount=1,.pSetLayouts=&compute_dsl,.pushConstantRangeCount=1,.pPushConstantRanges=&range};
    VkPipelineLayout compute_layout; VKC(vkCreatePipelineLayout(dev,&lci,NULL,&compute_layout));
    VkDescriptorPoolSize pool_size={VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,3};
    VkDescriptorPoolCreateInfo pci={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,.maxSets=1,.poolSizeCount=1,.pPoolSizes=&pool_size};
    VkDescriptorPool pool; VKC(vkCreateDescriptorPool(dev,&pci,NULL,&pool));
    VkDescriptorSetAllocateInfo ai={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,.descriptorPool=pool,.descriptorSetCount=1,.pSetLayouts=&compute_dsl};
    VkDescriptorSet set; VKC(vkAllocateDescriptorSets(dev,&ai,&set));
    VkDescriptorBufferInfo infos[3]={{input.buf,256,input_bytes},{output.buf,256,output_bytes},{second.buf,256,second_bytes}};
    VkWriteDescriptorSet writes[3];
    for (unsigned i=0;i<3;i++) writes[i]=(VkWriteDescriptorSet){.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=set,.dstBinding=i,.descriptorCount=1,.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,.pBufferInfo=&infos[i]};
    vkUpdateDescriptorSets(dev,3,writes,0,NULL);
    char compute_name[64];
    snprintf(compute_name,sizeof(compute_name),"proto-%s-%s.comp",hdr?(signed_hdr?"bc6s":"bc6u"):bc5?"bc5":"bc7",astc?"astc":rgb9?"rgb9":split?"split":hdr?"f16":"raw");
    if (astc&&getenv("PROTO_CANDIDATE")) snprintf(compute_name,sizeof(compute_name),"proto-%s-astc-candidate.comp",bc5?"bc5":"bc7");
    if (cooperative) snprintf(compute_name,sizeof(compute_name),"proto-%s-astc-cooperative.comp",bc5?"bc5":"bc7");
    bool round2=bc7&&astc&&getenv("PROTO_ROUND2");
    if (round2) snprintf(compute_name,sizeof(compute_name),"proto-bc7-astc-round2.comp");
    if (bc5&&astc&&getenv("PROTO_PALETTE")) snprintf(compute_name,sizeof(compute_name),"proto-bc5-astc-palette.comp");
    if (bc5&&astc&&getenv("PROTO_FAST8")) snprintf(compute_name,sizeof(compute_name),"proto-bc5-astc-fast8.comp");
    VkComputePipelineCreateInfo cci={.sType=VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,.stage={.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_COMPUTE_BIT,.module=shader(compute_name),.pName="main"},.layout=compute_layout,.basePipelineIndex=-1};
    VkPipeline compute_pipeline; double start=clock_ms();
    VKC(proto_create_compute(dev,VK_NULL_HANDLE,1,&cci,NULL,&compute_pipeline));
    VkPipeline compare_pipeline=VK_NULL_HANDLE;
    bool compare=(bc5||bc7)&&astc&&(getenv("PROTO_COMPARE")||raw_compare);
    if (raw_compare) {
        cci.stage.module=shader(bc5?"proto-bc5-raw.comp":"proto-bc7-raw.comp");
        VKC(proto_create_compute(dev,VK_NULL_HANDLE,1,&cci,NULL,&compare_pipeline));
    } else if (compare&&bc5) {
        cci.stage.module=shader(getenv("PROTO_COMPARE_FAST8")?"proto-bc5-astc-fast8.comp":"proto-bc5-astc-palette.comp");
        VKC(proto_create_compute(dev,VK_NULL_HANDLE,1,&cci,NULL,&compare_pipeline));
    }
    VkPipeline multipart_pipeline=VK_NULL_HANDLE;
    VkPipeline single5_pipeline=VK_NULL_HANDLE;
    VkPipeline deferred_pipeline=VK_NULL_HANDLE;
    if (cooperative&&bc7) {
        cci.stage.module=shader(deferred?"proto-bc7-astc-score.comp":getenv("PROTO_EXTRA")?extra_shader_name(getenv("PROTO_EXTRA")):getenv("PROTO_WEIGHT_DIRECT")?"proto-bc7-astc-weight-direct.comp":parallel?(parallel_linear?"proto-bc7-astc-part-linear.comp":round2?"proto-bc7-astc-part-quality.comp":"proto-bc7-astc-part-parallel.comp"):round2?"proto-bc7-astc-multipart-round2.comp":"proto-bc7-astc-multipart.comp");
        VKC(proto_create_compute(dev,VK_NULL_HANDLE,1,&cci,NULL,&multipart_pipeline));
        if (deferred) {
            cci.stage.module=shader("proto-bc7-astc-deferred.comp");
            VKC(proto_create_compute(dev,VK_NULL_HANDLE,1,&cci,NULL,&deferred_pipeline));
        }
        if (getenv("PROTO_SINGLE5")||getenv("PROTO_COMPARE_SINGLE5")) {
            cci.stage.module=shader("proto-bc7-astc-single5.comp");
            VKC(proto_create_compute(dev,VK_NULL_HANDLE,1,&cci,NULL,&single5_pipeline));
        }
        if (compare&&!raw_compare) {
            if (getenv("PROTO_COMPARE_SINGLE5")||getenv("PROTO_COMPARE_DEFERRED")) compare_pipeline=multipart_pipeline;
            else {
                cci.stage.module=shader(getenv("PROTO_COMPARE_EXTRA")?extra_shader_name(getenv("PROTO_COMPARE_EXTRA")):getenv("PROTO_COMPARE_WEIGHT_DIRECT")?"proto-bc7-astc-weight-direct.comp":getenv("PROTO_COMPARE_PARALLEL")?(!strcmp(getenv("PROTO_COMPARE_PARALLEL"),"2")?"proto-bc7-astc-part-linear.comp":!strcmp(getenv("PROTO_COMPARE_PARALLEL"),"3")?"proto-bc7-astc-part-quality.comp":"proto-bc7-astc-part-parallel.comp"):"proto-bc7-astc-multipart-round2.comp");
                VKC(proto_create_compute(dev,VK_NULL_HANDLE,1,&cci,NULL,&compare_pipeline));
            }
        }
    }
    double compile_ms=clock_ms()-start;
    VkQueryPoolCreateInfo qi={.sType=VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,.queryType=VK_QUERY_TYPE_TIMESTAMP,.queryCount=2};
    VKC(create_queries(dev,&qi,NULL,&proto_queries));
    Img texture=img_new(target_format,w,h,1,1,VK_SAMPLE_COUNT_1_BIT,U_TEX|VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
    Img raw_texture={0};if (raw_compare) raw_texture=img_new(bc5?VK_FORMAT_R8G8_UNORM:srgb?VK_FORMAT_R8G8B8A8_SRGB:VK_FORMAT_R8G8B8A8_UNORM,w,h,1,1,VK_SAMPLE_COUNT_1_BIT,U_TEX|VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
    Img blue={0}; if (split) blue=img_new(VK_FORMAT_R16_SFLOAT,w,h,1,1,VK_SAMPLE_COUNT_1_BIT,U_TEX|VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
    VkCommandBuffer cb=cb_begin();
    barrier(cb,&texture,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_GENERAL);
    if (raw_compare) barrier(cb,&raw_texture,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_GENERAL);
    if (split) barrier(cb,&blue,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_GENERAL);
    finish(cb);
    uint32_t push_data[4]={w,h,pitch,cols}; double gpu_ms=0;
    double first_gpu_ms[2]={0,0};
    for (unsigned phase=0;phase<2;phase++) {
      for (unsigned sample=0;sample<(compare?(phase?6u:2u):1u);sample++) {
        unsigned variant=compare?(phase?(sample/2u+sample%2u)%2u:sample%2u):0u;
        bool expanded=raw_compare&&variant;
        unsigned warm_repeats=getenv("PROTO_REPEATS")?(unsigned)strtoul(getenv("PROTO_REPEATS"),NULL,10):8;
        if (!warm_repeats||warm_repeats>256) return 2;
        unsigned repeats=phase?warm_repeats:1;
        double profile_ms=fmax(first_gpu_ms[0],first_gpu_ms[1]);
        unsigned batch_limit=phase&&profile_ms>0?(unsigned)fmax(1.0,floor(250.0/profile_ms)):1;
        if (batch_limit>repeats) batch_limit=repeats;
        double total_gpu_ms=0;unsigned submissions=0;
        for (unsigned completed=0;completed<repeats;) {
        unsigned batch_repeats=repeats-completed;if (batch_repeats>batch_limit) batch_repeats=batch_limit;
        cb=cb_begin(); proto_reset_query(cb,proto_queries,0,2);
        vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_COMPUTE,expanded||(variant&&bc5)?compare_pipeline:compute_pipeline);
        vkCmdBindDescriptorSets(cb,VK_PIPELINE_BIND_POINT_COMPUTE,compute_layout,0,1,&set,0,NULL);
        vkCmdPushConstants(cb,compute_layout,VK_SHADER_STAGE_COMPUTE_BIT,0,16,push_data);
        proto_stamp(cb,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,proto_queries,0);
        for (unsigned i=0;i<batch_repeats;i++) {
            mem_barrier(cb);
            if (cooperative&&!expanded) {
                vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_COMPUTE,compute_pipeline);
                unsigned group_blocks=bc5?32:4;
                proto_dispatch(cb,(cols*rows+group_blocks-1)/group_blocks,1,1);mem_barrier(cb);
                if (bc7) {
                    if (single5_pipeline&&(!getenv("PROTO_COMPARE_SINGLE5")||variant)) {
                        vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_COMPUTE,single5_pipeline);proto_dispatch(cb,(cols+7)/8,(rows+7)/8,1);mem_barrier(cb);
                    }
                    vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_COMPUTE,compare&&variant?compare_pipeline:multipart_pipeline);
                }
            }
            bool parallel_dispatch=bc7&&!expanded&&(parallel||(compare&&variant&&getenv("PROTO_COMPARE_PARALLEL")));
            if (parallel_dispatch) proto_dispatch(cb,(cols*rows+3)/4,1,1);
            else if (expanded||!(cooperative&&bc5)) proto_dispatch(cb,(cols+7)/8,(rows+7)/8,1);
            mem_barrier(cb);
            if (deferred_pipeline&&(!getenv("PROTO_COMPARE_DEFERRED")||variant)) {
                vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_COMPUTE,deferred_pipeline);proto_dispatch(cb,(cols+7)/8,(rows+7)/8,1);mem_barrier(cb);
            }
            copy_output(cb,&output,expanded?&raw_texture:&texture,expanded?pitch:astc?0:pitch);
            if (split) copy_output(cb,&second,&blue,pitch);
        }
        proto_stamp(cb,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,proto_queries,1);
        VkMemoryBarrier host={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_SHADER_WRITE_BIT,.dstAccessMask=VK_ACCESS_HOST_READ_BIT};
        vkCmdPipelineBarrier(cb,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,1,&host,0,NULL,0,NULL);
        finish(cb);total_gpu_ms+=query_ms();completed+=batch_repeats;submissions++;
        }
        gpu_ms=total_gpu_ms/repeats;if (!phase) first_gpu_ms[variant]=gpu_ms;
        printf("storage_conversion case=%s phase=%s size=%ux%u repeats=%u gpu_ms_per_upload=%.6f pipeline_create_ms=%.6f includes_buffer_to_image=1 variant=%s sample=%u batch_limit=%u submissions=%u target_batch_gpu_ms=250\n",name,phase?"warm":"first",w,h,repeats,gpu_ms,compile_ms,raw_compare?(expanded?"expanded":"astc"):compare?(variant?(bc5?(getenv("PROTO_COMPARE_FAST8")?"fast8":"palette"):"round2"):"baseline"):"single",sample,batch_limit,submissions);
      }
    }
    atomic_store(&memory_stop,true);if (pthread_join(watcher,NULL)) return 2;
    printf("storage_measured_memory baseline_gpu_bytes=%llu sampled_gpu_peak_bytes=%llu peak_delta_bytes=%llu samples=%llu interval_us=5000 includes_pipeline_and_context=1\n",
        (unsigned long long)baseline_gpu,(unsigned long long)sampled_gpu_peak,
        (unsigned long long)(sampled_gpu_peak>baseline_gpu?sampled_gpu_peak-baseline_gpu:0),
        (unsigned long long)memory_samples);
    unsigned guards=0;
    Buf *guarded[3]={&input,&output,&second}; size_t lengths[3]={input_bytes,output_bytes,second_bytes};
    for (unsigned j=0;j<3;j++) for (unsigned i=0;i<256;i++) guards+=guarded[j]->map[i]!=0xa5||guarded[j]->map[256+lengths[j]+i]!=0xa5;
    if (astc && dump) {
        uint8_t header[16]={0x13,0xab,0xa1,0x5c,4,4,1,0,0,0,0,0,0,1,0,0};
        for (unsigned i=0;i<3;i++) {header[7+i]=w>>(8*i);header[10+i]=h>>(8*i);}
        uint8_t *file=malloc(16+output_bytes); if (!file) return 2;
        memcpy(file,header,16);memcpy(file+16,output.map+256,output_bytes);
        write_file(dump,"astc",file,16+output_bytes);free(file);
    }
    drop_buffer(&output); drop_buffer(&second);
    if (only) drop_buffer(&input);
    cb=cb_begin();barrier(cb,&texture,VK_IMAGE_LAYOUT_GENERAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    if (split) barrier(cb,&blue,VK_IMAGE_LAYOUT_GENERAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    finish(cb);
    VkDescriptorSetLayoutBinding sampled[2];
    for (unsigned i=0;i<2;i++) sampled[i]=(VkDescriptorSetLayoutBinding){i,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,NULL};
    dci.bindingCount=2;dci.pBindings=sampled;VKC(vkCreateDescriptorSetLayout(dev,&dci,NULL,&dsl));
    range=(VkPushConstantRange){VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,64};
    lci.pSetLayouts=&dsl;lci.pPushConstantRanges=&range;VKC(vkCreatePipelineLayout(dev,&lci,NULL,&playout));
    uint32_t sample_mode=split?1:bc5&&astc?2:0;
    VkSpecializationMapEntry entry={0,0,4}; VkSpecializationInfo spec={1,&entry,4,&sample_mode};probe_fs_spec=&spec;
    for (unsigned filtered=0;filtered<2;filtered++) {
        VkSampler sampler=smp_simple(filtered?VK_FILTER_LINEAR:VK_FILTER_NEAREST);
        Target target=target_begin(VK_FORMAT_R32G32B32A32_SFLOAT,w,h);
        PipeDesc pd=pipe_defaults(target.rp,"fstri.vert","bcn-storage-sample.frag",1);
        VkPipeline graphics=pipe_new(&pd);
        VkDescriptorSetAllocateInfo sai={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,.descriptorPool=dpool,.descriptorSetCount=1,.pSetLayouts=&dsl};
        VkDescriptorSet sample_set;VKC(vkAllocateDescriptorSets(dev,&sai,&sample_set));
        VkDescriptorImageInfo image_infos[2]={{sampler,texture.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},{sampler,split?blue.view:texture.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}};
        VkWriteDescriptorSet image_writes[2];
        for (unsigned i=0;i<2;i++) image_writes[i]=(VkWriteDescriptorSet){.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=sample_set,.dstBinding=i,.descriptorCount=1,.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,.pImageInfo=&image_infos[i]};
        vkUpdateDescriptorSets(dev,2,image_writes,0,NULL);
        vkCmdBindPipeline(target.cb,VK_PIPELINE_BIND_POINT_GRAPHICS,graphics);ds_bind(target.cb,sample_set);
        float pc[16]={0,0,1.0f/w,1.0f/h,filtered?0.25f:0,filtered?0.25f:0};push(target.cb,pc);
        vkCmdDraw(target.cb,3,1,0,0);vkCmdEndRenderPass(target.cb);finish(target.cb);
        Buf readback=buf_new((size_t)w*h*16+512,0);read_image(&target.rt,&readback,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        write_file(dump,filtered?"linear.f32":"nearest.f32",readback.map+256,(size_t)w*h*16);
        double maximum=0,absolute=0,squared=0,carrier_maximum=0;unsigned wrong=0,nonfinite=0,negative_lost=0,positive_zeroed=0,hdr_samples=0;
        unsigned expected_nonfinite=0,unexpected_nonfinite=0,special_mismatch=0,finite_samples=0;
        float *actual=(float *)(readback.map+256);
        for (unsigned y=0;y<h;y++) for (unsigned x=0;x<w;x++) for (unsigned c=0;c<(hdr?3u:4u);c++) {
            double expected=0;
            for (unsigned dy=0;dy<(filtered?2u:1u);dy++) for (unsigned dx=0;dx<(filtered?2u:1u);dx++) {
                unsigned sx=x+dx<w?x+dx:w-1,sy=y+dy<h?y+dy:h-1;
                expected+=reference[((size_t)sy*w+sx)*4+c]*(filtered?(dx?0.25:0.75)*(dy?0.25:0.75):1);
            }
            float value=actual[((size_t)y*w+x)*4+c];
            nonfinite+=!isfinite(value);expected_nonfinite+=!isfinite(expected);
            if (!isfinite(expected)||!isfinite(value)) {
                bool match=(isnan(expected)&&isnan(value))||value==expected;
                special_mismatch+=!match;wrong+=!match;
                unexpected_nonfinite+=!isfinite(value)&&isfinite(expected);
                continue;
            }
            double delta=fabs(value-expected);finite_samples++;
            if (carrier_reference && !filtered) {
                double carrier_delta=fabs(value-carrier_reference[((size_t)y*w+x)*4+c]);
                if (carrier_delta>carrier_maximum) carrier_maximum=carrier_delta;
            }
            if (delta>maximum) maximum=delta;absolute+=delta;squared+=delta*delta;
            wrong+=delta>(hdr?fmax(0.000001,fabs(expected)*0.000001):1.0/255+0.000001);
            negative_lost+=expected<0&&value>=0;positive_zeroed+=expected>0&&value==0;hdr_samples+=expected>1;
        }
        for (unsigned i=0;i<256;i++) guards+=readback.map[i]!=0xa5||readback.map[256+(size_t)w*h*16+i]!=0xa5;
        double count=finite_samples?finite_samples:1;
        printf("storage_quality case=%s filter=%s size=%ux%u max_abs=%.9g mae=%.9g rmse=%.9g wrong_components=%u nonfinite=%u expected_nonfinite=%u unexpected_nonfinite=%u special_value_mismatch=%u negative_lost=%u positive_zeroed=%u hdr_reference_components=%u carrier_reference_max_abs=%.9g guard_violations=%u strict_pass=%u\n",name,filtered?"linear":"nearest",w,h,maximum,absolute/count,sqrt(squared/count),wrong,nonfinite,expected_nonfinite,unexpected_nonfinite,special_mismatch,negative_lost,positive_zeroed,hdr_samples,carrier_maximum,guards,!wrong&&!unexpected_nonfinite&&!guards);
        cb=cb_begin();proto_reset_query(cb,proto_queries,0,2);finish(cb);
        Target timing=target_begin(VK_FORMAT_R32G32B32A32_SFLOAT,w,h);
        vkCmdBindPipeline(timing.cb,VK_PIPELINE_BIND_POINT_GRAPHICS,graphics);ds_bind(timing.cb,sample_set);push(timing.cb,pc);
        proto_stamp(timing.cb,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,proto_queries,0);
        for (unsigned i=0;i<16;i++) vkCmdDraw(timing.cb,3,1,0,0);
        vkCmdEndRenderPass(timing.cb);proto_stamp(timing.cb,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,proto_queries,1);finish(timing.cb);
        printf("storage_sampling case=%s filter=%s size=%ux%u repeats=16 gpu_ms_per_draw=%.6f\n",name,filtered?"linear":"nearest",w,h,query_ms()/16);
        vkDestroyFramebuffer(dev,timing.fb,NULL);vkDestroyRenderPass(dev,timing.rp,NULL);drop_image(&timing.rt);
        drop_buffer(&readback);vkDestroyFramebuffer(dev,target.fb,NULL);vkDestroyRenderPass(dev,target.rp,NULL);drop_image(&target.rt);
        vkDestroyPipeline(dev,graphics,NULL);vkDestroySampler(dev,sampler,NULL);
        if (unexpected_nonfinite) return 1;
    }
    if (!only) drop_buffer(&input);
    if (split) drop_image(&blue);
    drop_image(&texture);free(reference);free(carrier_reference);
    printf("storage_prototype=%s case=%s integrated_driver=0 gpu_tested=1 game_tested=0 guard_violations=%u\n",guards?"FAIL":"DONE",name,guards);
    return guards?1:0;
}
#endif
