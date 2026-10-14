#define VK_USE_PLATFORM_ANDROID_KHR
#define main quasar_scenes_main
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#pragma clang diagnostic ignored "-Wunused-but-set-variable"
#include "vk-scenes.c"
#pragma clang diagnostic pop
#undef main
#include <android/hardware_buffer.h>
#include <math.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <poll.h>

#define VIDEO_FUNCS(X) X(vkCreateFence) X(vkWaitForFences) X(vkDestroyFence) X(vkFreeCommandBuffers) \
    X(vkDestroyImageView) X(vkDestroyImage) X(vkDestroyBuffer) X(vkUnmapMemory) X(vkFreeMemory) \
    X(vkDestroyPipeline) X(vkDestroyFramebuffer) X(vkDestroyRenderPass) X(vkDestroySampler) \
    X(vkResetDescriptorPool) X(vkDestroyPipelineLayout) X(vkDestroyDescriptorSetLayout) \
    X(vkCreateSamplerYcbcrConversion) X(vkDestroySamplerYcbcrConversion) X(vkCmdCopyBufferToImage2) \
    X(vkCmdCopyImageToBuffer2) X(vkCmdCopyImage2)
#define VIDEO_DECL(n) static PFN_##n n;
VIDEO_FUNCS(VIDEO_DECL)
static unsigned checked, errors, skipped;
static const char *result_dir;
static const uint8_t *rgba_reference;
static unsigned rgba_reference_width;
static bool rgba_reference_srgb;
static unsigned fixture_case,fixture_mip;

static void result(const char *name, unsigned wrong)
{
    ++checked; errors += !!wrong;
    printf("VIDEO test=%s result=%s wrong=%u\n", name, wrong ? "FAIL" : "PASS", wrong);
}

static void finish(VkCommandBuffer cb)
{
    VkFenceCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VkFence fence; VKC(vkCreateFence(dev, &ci, NULL, &fence)); VKC(vkEndCommandBuffer(cb));
    VkSubmitInfo si = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cb};
    VKC(vkQueueSubmit(queue, 1, &si, fence));
    VKC(vkWaitForFences(dev, 1, &fence, VK_TRUE, 10000000000ull));
    vkDestroyFence(dev, fence, NULL); vkFreeCommandBuffers(dev, cpool, 1, &cb);
}

static void release_buf(Buf *b)
{
    vkUnmapMemory(dev, b->mem); vkDestroyBuffer(dev, b->buf, NULL); vkFreeMemory(dev, b->mem, NULL);
}

static void release_img(Img *im)
{
    if (im->view) vkDestroyImageView(dev, im->view, NULL);
    vkDestroyImage(dev, im->img, NULL); vkFreeMemory(dev, im->mem, NULL);
}

typedef struct { VkFormat format; unsigned bits, planes; } VideoFormat;
static const VideoFormat formats[] = {
    {VK_FORMAT_R10X6_UNORM_PACK16, 10, 1}, {VK_FORMAT_R12X4_UNORM_PACK16, 12, 1},
    {VK_FORMAT_G8_B8R8_2PLANE_420_UNORM, 8, 2}, {VK_FORMAT_G8_B8_R8_3PLANE_420_UNORM, 8, 3},
    {VK_FORMAT_G10X6_B10X6R10X6_2PLANE_420_UNORM_3PACK16, 10, 2},
    {VK_FORMAT_G10X6_B10X6_R10X6_3PLANE_420_UNORM_3PACK16, 10, 3},
    {VK_FORMAT_G12X4_B12X4R12X4_2PLANE_420_UNORM_3PACK16, 12, 2},
    {VK_FORMAT_G12X4_B12X4_R12X4_3PLANE_420_UNORM_3PACK16, 12, 3},
};

static VkImageAspectFlags plane_aspect(const VideoFormat *f, unsigned plane)
{
    return f->planes == 1 ? VK_IMAGE_ASPECT_COLOR_BIT : VK_IMAGE_ASPECT_PLANE_0_BIT << plane;
}

static Img video_image(const VideoFormat *f, unsigned w, unsigned h, unsigned mips, unsigned layers)
{
    Img im = {.fmt=f->format, .w=w, .h=h, .d=1, .mips=mips, .layers=layers,
        .samples=VK_SAMPLE_COUNT_1_BIT, .aspect=VK_IMAGE_ASPECT_COLOR_BIT};
    VkImageCreateInfo ci = {.sType=VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType=VK_IMAGE_TYPE_2D,
        .format=f->format, .extent={w,h,1}, .mipLevels=mips, .arrayLayers=layers, .samples=im.samples,
        .tiling=VK_IMAGE_TILING_OPTIMAL, .usage=VK_IMAGE_USAGE_SAMPLED_BIT |
        VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT};
    VKC(vkCreateImage(dev,&ci,NULL,&im.img));
    VkMemoryRequirements req; vkGetImageMemoryRequirements(dev,im.img,&req);
    im.mem=mem_alloc(req,0,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    VKC(vkBindImageMemory(dev,im.img,im.mem,0));
    return im;
}

static unsigned sample_code(const VideoFormat *f, unsigned plane, unsigned component,
                            unsigned x, unsigned y, unsigned mip, unsigned layer, bool chroma_pattern)
{
    unsigned scale=1u << (f->bits-8), max=(1u<<f->bits)-1;
    if (f->planes==1) {
        unsigned values[]={0,1,15,63,255,max/2,max-1,max};
        return values[(x+y+mip+layer)%ARRAY_LEN(values)];
    }
    if (!plane) return (80+(x*3+y*2+mip+layer)%40)*scale;
    unsigned which=f->planes==2 ? component : plane-1;
    return ((which ? 140 : 100) + (chroma_pattern ? x*3+y*5 : 0))*scale;
}

static void store_code(uint8_t *dest, unsigned code, unsigned bits)
{
    if (bits==8) *dest=(uint8_t)code;
    else { uint16_t packed=code << (16-bits); memcpy(dest,&packed,2); }
}

static void transfer_round(const VideoFormat *f, Img *im, bool modern, bool pattern)
{
    VkBufferImageCopy regions[24]; VkBufferImageCopy2 regions2[24]; unsigned count=0;
    size_t total=48; unsigned bytes=f->bits==8 ? 1 : 2;
    for (unsigned mip=0;mip<im->mips;++mip) for(unsigned p=0;p<f->planes;++p) {
        unsigned w=mipdim(im->w,mip)/(p?2:1), h=mipdim(im->h,mip)/(p?2:1);
        unsigned channels=p && f->planes==2 ? 2 : 1;
        regions[count]=(VkBufferImageCopy){.bufferOffset=total,.bufferRowLength=w+4,.bufferImageHeight=h+3,
            .imageSubresource={plane_aspect(f,p),mip,0,im->layers},.imageExtent={w,h,1}};
        regions2[count]=(VkBufferImageCopy2){.sType=VK_STRUCTURE_TYPE_BUFFER_IMAGE_COPY_2,
            .bufferOffset=total,.bufferRowLength=w+4,.bufferImageHeight=h+3,
            .imageSubresource=regions[count].imageSubresource,.imageExtent={w,h,1}};
        total+=(size_t)(w+4)*(h+3)*channels*bytes*im->layers+48;
        total=(total+15)/16*16; ++count;
    }
    Buf upload=buf_new(total,0), rb=buf_new(total,0); uint8_t *expected=malloc(total);
    memset(upload.map,0xd3,total); memset(rb.map,0xa5,total); memset(expected,0xa5,total);
    for(unsigned i=0;i<count;++i) {
        VkBufferImageCopy *r=&regions[i]; unsigned p=f->planes==1?0:i%f->planes;
        unsigned channels=p && f->planes==2?2:1;
        for(unsigned layer=0;layer<im->layers;++layer) for(unsigned y=0;y<r->imageExtent.height;++y)
        for(unsigned x=0;x<r->imageExtent.width;++x) for(unsigned c=0;c<channels;++c) {
            size_t pos=r->bufferOffset+(((size_t)layer*r->bufferImageHeight+y)*r->bufferRowLength+x)*channels*bytes+c*bytes;
            unsigned code=sample_code(f,p,c,x,y,r->imageSubresource.mipLevel,layer,pattern);
            store_code(upload.map+pos,code,f->bits); store_code(expected+pos,code,f->bits);
        }
    }
    VkCommandBuffer cb=cb_begin();
    barrier(cb,im,modern?VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    if(modern) {
        VkCopyBufferToImageInfo2 ci={.sType=VK_STRUCTURE_TYPE_COPY_BUFFER_TO_IMAGE_INFO_2,.srcBuffer=upload.buf,
            .dstImage=im->img,.dstImageLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,.regionCount=count,.pRegions=regions2};
        vkCmdCopyBufferToImage2(cb,&ci);
    } else vkCmdCopyBufferToImage(cb,upload.buf,im->img,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,count,regions);
    barrier(cb,im,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    if(modern) {
        VkCopyImageToBufferInfo2 ci={.sType=VK_STRUCTURE_TYPE_COPY_IMAGE_TO_BUFFER_INFO_2,.srcImage=im->img,
            .srcImageLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,.dstBuffer=rb.buf,.regionCount=count,.pRegions=regions2};
        vkCmdCopyImageToBuffer2(cb,&ci);
    } else vkCmdCopyImageToBuffer(cb,im->img,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,rb.buf,count,regions);
    mem_barrier(cb); finish(cb); unsigned wrong=0;
    for(size_t i=0;i<total;++i) wrong+=rb.map[i]!=expected[i];
    char name[100];snprintf(name,sizeof(name),"plane-roundtrip-format%u-bits%u-m%u-a%u-api%u",f->format,f->bits,im->mips,im->layers,modern);
    result(name,wrong); free(expected);release_buf(&upload);release_buf(&rb);
}

static void expected_rgb(const VideoFormat *f, unsigned x, unsigned y, VkSamplerYcbcrModelConversion model,
                         VkSamplerYcbcrRange range, VkFilter filter, bool pattern, unsigned width, unsigned height, float rgb[4])
{
    if(rgba_reference) {
        for(unsigned c=0;c<4;++c) {
            float value=rgba_reference[(y*rgba_reference_width+x)*4+c]/255.0f;
            if(rgba_reference_srgb && c<3)value=value<=.04045f?value/12.92f:powf((value+.055f)/1.055f,2.4f);
            rgb[c]=value;
        }
        return;
    }
    unsigned scale=1u<<(f->bits-8);float max=(1u<<f->bits)-1;
    if(f->format==VK_FORMAT_R8G8B8A8_UNORM) {rgb[0]=128.0f/255;rgb[1]=64.0f/255;rgb[2]=rgb[3]=1;return;}
    if(f->format==VK_FORMAT_A2B10G10R10_UNORM_PACK32) {rgb[0]=512.0f/1023;rgb[1]=256.0f/1023;rgb[2]=rgb[3]=1;return;}
    if(f->format==VK_FORMAT_R16G16B16A16_SFLOAT) {rgb[0]=.5f;rgb[1]=.25f;rgb[2]=2;rgb[3]=1;return;}
    float yc=sample_code(f,0,0,x,y,0,0,false), cb=100*scale, cr=140*scale;
    if(pattern) {
        float cx=filter==VK_FILTER_NEAREST?(float)(x/2):fminf(fmaxf(((float)x-.5f)/2,0),width/2-1);
        float cy=filter==VK_FILTER_NEAREST?(float)(y/2):fminf(fmaxf(((float)y-.5f)/2,0),height/2-1);
        cb=(100+cx*3+cy*5)*scale;cr=(140+cx*3+cy*5)*scale;
    }
    if(f->planes==1) {
        if(filter==VK_FILTER_LINEAR) {
            unsigned nx=x+1<width?x+1:x,ny=y+1<height?y+1:y;
            yc=yc*.5625f+sample_code(f,0,0,nx,y,0,0,false)*.1875f+
                sample_code(f,0,0,x,ny,0,0,false)*.1875f+sample_code(f,0,0,nx,ny,0,0,false)*.0625f;
        }
        rgb[0]=yc/max;rgb[1]=rgb[2]=0;rgb[3]=1;return;
    }
    if(model==VK_SAMPLER_YCBCR_MODEL_CONVERSION_RGB_IDENTITY) {
        rgb[0]=cr/max;rgb[1]=yc/max;rgb[2]=cb/max;rgb[3]=1;return;
    }
    if(range==VK_SAMPLER_YCBCR_RANGE_ITU_NARROW) {
        yc=(yc-16*scale)/(219*scale);cb=(cb-128*scale)/(224*scale);cr=(cr-128*scale)/(224*scale);
    } else {yc/=max;cb=(cb-128*scale)/max;cr=(cr-128*scale)/max;}
    float kr=model==VK_SAMPLER_YCBCR_MODEL_CONVERSION_YCBCR_601?.299f:
        model==VK_SAMPLER_YCBCR_MODEL_CONVERSION_YCBCR_709?.2126f:.2627f;
    float kb=model==VK_SAMPLER_YCBCR_MODEL_CONVERSION_YCBCR_601?.114f:
        model==VK_SAMPLER_YCBCR_MODEL_CONVERSION_YCBCR_709?.0722f:.0593f;
    rgb[0]=yc+2*(1-kr)*cr;rgb[2]=yc+2*(1-kb)*cb;
    rgb[1]=yc-2*kb*(1-kb)/(1-kr-kb)*cb-2*kr*(1-kr)/(1-kr-kb)*cr;rgb[3]=1;
}

static void sample_round(const VideoFormat *f, Img *src, VkSamplerYcbcrModelConversion model,
                         VkSamplerYcbcrRange range, VkFilter filter, bool pattern,
                         uint64_t external_format, VkComponentMapping mapping,
                         VkChromaLocation xoffset, VkChromaLocation yoffset, VkImageLayout old_layout)
{
    VkSamplerYcbcrConversion conversion=VK_NULL_HANDLE;
    VkExternalFormatANDROID external={.sType=VK_STRUCTURE_TYPE_EXTERNAL_FORMAT_ANDROID,.externalFormat=external_format};
    VkSamplerYcbcrConversionInfo conversion_info={.sType=VK_STRUCTURE_TYPE_SAMPLER_YCBCR_CONVERSION_INFO};
    if(f->planes>1 || external_format) {
        VkSamplerYcbcrConversionCreateInfo ci={.sType=VK_STRUCTURE_TYPE_SAMPLER_YCBCR_CONVERSION_CREATE_INFO,
            .pNext=external_format?&external:NULL,.format=external_format?VK_FORMAT_UNDEFINED:f->format,
            .ycbcrModel=model,.ycbcrRange=range,.components=mapping,.xChromaOffset=xoffset,
            .yChromaOffset=yoffset,.chromaFilter=filter};
        VKC(vkCreateSamplerYcbcrConversion(dev,&ci,NULL,&conversion));conversion_info.conversion=conversion;
    }
    VkSamplerCreateInfo sci={.sType=VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,.pNext=conversion?&conversion_info:NULL,
        .magFilter=filter,.minFilter=filter,.mipmapMode=VK_SAMPLER_MIPMAP_MODE_NEAREST,
        .addressModeU=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,.addressModeV=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeW=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,.maxLod=0};
    VkSampler sampler;VKC(vkCreateSampler(dev,&sci,NULL,&sampler));
    VkImageViewCreateInfo vi={.sType=VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,.pNext=conversion?&conversion_info:NULL,
        .image=src->img,.viewType=VK_IMAGE_VIEW_TYPE_2D,.format=external_format?VK_FORMAT_UNDEFINED:f->format,
        .subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}};
    VkImageView view;VKC(vkCreateImageView(dev,&vi,NULL,&view));
    VkDescriptorSetLayout saved_dsl=dsl;VkPipelineLayout saved_layout=playout;
    VkDescriptorSetLayoutBinding binding={0,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,&sampler};
    VkDescriptorSetLayoutCreateInfo dci={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,.bindingCount=1,.pBindings=&binding};
    VKC(vkCreateDescriptorSetLayout(dev,&dci,NULL,&dsl));
    VkPushConstantRange pc={VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,64};
    VkPipelineLayoutCreateInfo lci={.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,.setLayoutCount=1,.pSetLayouts=&dsl,
        .pushConstantRangeCount=1,.pPushConstantRanges=&pc};VKC(vkCreatePipelineLayout(dev,&lci,NULL,&playout));
    Img dst=img_new(VK_FORMAT_R32G32B32A32_SFLOAT,src->w,src->h,1,1,VK_SAMPLE_COUNT_1_BIT,U_RT);
    VkRenderPass rp=rp_new(&(RpDesc){.ncolor=1,.color={dst.fmt}});
    VkFramebuffer fb=fb_new(rp,1,&dst.view,src->w,src->h);
    PipeDesc pd=pipe_defaults(rp,"fstri.vert","video-sample.frag",1);VkPipeline pipeline=pipe_new(&pd);
    VkDescriptorSet ds=ds_new(view,sampler,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    VkCommandBuffer cb=cb_begin();barrier(cb,src,old_layout,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    rp_begin(cb,rp,fb,src->w,src->h,1,&(VkClearValue){0});rect(cb,0,0,src->w,src->h);
    vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline);ds_bind(cb,ds);
    float params[16]={(float)src->w,(float)src->h};
    if(f->planes==1 && filter==VK_FILTER_LINEAR)params[2]=params[3]=.25f;
    push(cb,params);vkCmdDraw(cb,3,1,0,0);vkCmdEndRenderPass(cb);
    barrier(cb,src,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,old_layout);
    Buf rb=buf_new(src->w*src->h*16,0);
    VkBufferImageCopy copy={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={src->w,src->h,1}};
    vkCmdCopyImageToBuffer(cb,dst.img,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,rb.buf,1,&copy);mem_barrier(cb);finish(cb);
    unsigned wrong=0;float max_error=0;
    for(unsigned y=0;y<src->h;++y) for(unsigned x=0;x<src->w;++x) {
        float want[4];expected_rgb(f,x,y,model,range,filter,pattern,src->w,src->h,want);
        for(unsigned c=0;c<4;++c) {
            float got;memcpy(&got,rb.map+(y*src->w+x)*16+c*4,4);float diff=fabsf(got-want[c]);
            if(diff>max_error) max_error=diff;
            wrong+=!isfinite(got)||diff>(f->planes==1 ? 1.0f/((1u<<f->bits)-1)+.000001f : 2.0f/((1u<<f->bits)-1)+.0001f);
        }
    }
    char name[150];snprintf(name,sizeof(name),"sample-format%u-model%u-range%u-filter%u-pattern%u-ext%u",f->format,model,range,filter,pattern,!!external_format);
    if(rgba_reference)snprintf(name,sizeof(name),"pvrtc-rgba-case%u-mip%u-srgb%u",fixture_case,fixture_mip,rgba_reference_srgb);
    printf("PRECISION test=%s max_error=%.9f\n",name,max_error);
    result(name,wrong);
    if(result_dir) {
        char path[512];snprintf(path,sizeof(path),"%s/%s.f32",result_dir,name);
        FILE *out=fopen(path,"wb");if(!out) exit(2);if(fwrite(rb.map,1,rb.size,out)!=rb.size) exit(2);fclose(out);
    }
    vkResetDescriptorPool(dev,dpool,0);vkDestroyPipeline(dev,pipeline,NULL);vkDestroyFramebuffer(dev,fb,NULL);
    vkDestroyRenderPass(dev,rp,NULL);vkDestroyImageView(dev,view,NULL);release_img(&dst);release_buf(&rb);
    vkDestroyPipelineLayout(dev,playout,NULL);vkDestroyDescriptorSetLayout(dev,dsl,NULL);dsl=saved_dsl;playout=saved_layout;
    vkDestroySampler(dev,sampler,NULL);if(conversion)vkDestroySamplerYcbcrConversion(dev,conversion,NULL);
}

static void private_round(void)
{
    PFN_vkGetPhysicalDeviceFormatProperties2 get_props=(PFN_vkGetPhysicalDeviceFormatProperties2)gipa(inst,"vkGetPhysicalDeviceFormatProperties2");
    for(unsigned i=0;i<ARRAY_LEN(formats);++i) {
        const VideoFormat *f=&formats[i];VkFormatProperties3 p3={.sType=VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_3};
        VkFormatProperties2 p2={.sType=VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_2,.pNext=&p3};get_props(phys,f->format,&p2);
        printf("FORMAT vk=%u bits=%u planes=%u optimal=0x%llx linear=0x%llx\n",f->format,f->bits,f->planes,
            (unsigned long long)p3.optimalTilingFeatures,(unsigned long long)p3.linearTilingFeatures);
        const VkFormatFeatureFlags2 need=VK_FORMAT_FEATURE_2_SAMPLED_IMAGE_BIT|VK_FORMAT_FEATURE_2_TRANSFER_SRC_BIT|VK_FORMAT_FEATURE_2_TRANSFER_DST_BIT;
        if((p3.optimalTilingFeatures&need)!=need){++skipped;printf("VIDEO format=%u SKIP missing sampled/transfer flags\n",f->format);continue;}
        Img im=video_image(f,8,6,f->planes==1?3:1,1);transfer_round(f,&im,false,false);transfer_round(f,&im,true,false);
        if(f->planes==1) {
            sample_round(f,&im,VK_SAMPLER_YCBCR_MODEL_CONVERSION_RGB_IDENTITY,VK_SAMPLER_YCBCR_RANGE_ITU_FULL,
                VK_FILTER_NEAREST,false,0,(VkComponentMapping){0},VK_CHROMA_LOCATION_MIDPOINT,VK_CHROMA_LOCATION_MIDPOINT,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
            if(p3.optimalTilingFeatures&VK_FORMAT_FEATURE_2_SAMPLED_IMAGE_FILTER_LINEAR_BIT)
                sample_round(f,&im,VK_SAMPLER_YCBCR_MODEL_CONVERSION_RGB_IDENTITY,VK_SAMPLER_YCBCR_RANGE_ITU_FULL,
                    VK_FILTER_LINEAR,false,0,(VkComponentMapping){0},VK_CHROMA_LOCATION_MIDPOINT,VK_CHROMA_LOCATION_MIDPOINT,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        } else {
            const VkSamplerYcbcrModelConversion models[]={VK_SAMPLER_YCBCR_MODEL_CONVERSION_RGB_IDENTITY,
                VK_SAMPLER_YCBCR_MODEL_CONVERSION_YCBCR_601,VK_SAMPLER_YCBCR_MODEL_CONVERSION_YCBCR_709,VK_SAMPLER_YCBCR_MODEL_CONVERSION_YCBCR_2020};
            for(unsigned m=0;m<ARRAY_LEN(models);++m) for(unsigned range=0;range<(m?2u:1u);++range) for(unsigned filter=0;filter<2;++filter) {
                if(filter && !(p3.optimalTilingFeatures&VK_FORMAT_FEATURE_2_SAMPLED_IMAGE_YCBCR_CONVERSION_LINEAR_FILTER_BIT)) {++skipped;continue;}
                sample_round(f,&im,models[m],range,filter,false,0,(VkComponentMapping){0},VK_CHROMA_LOCATION_MIDPOINT,VK_CHROMA_LOCATION_MIDPOINT,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
            }
            transfer_round(f,&im,true,true);
            sample_round(f,&im,VK_SAMPLER_YCBCR_MODEL_CONVERSION_YCBCR_709,VK_SAMPLER_YCBCR_RANGE_ITU_NARROW,VK_FILTER_NEAREST,
                true,0,(VkComponentMapping){0},VK_CHROMA_LOCATION_MIDPOINT,VK_CHROMA_LOCATION_MIDPOINT,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
            if(p3.optimalTilingFeatures&VK_FORMAT_FEATURE_2_SAMPLED_IMAGE_YCBCR_CONVERSION_LINEAR_FILTER_BIT)
                sample_round(f,&im,VK_SAMPLER_YCBCR_MODEL_CONVERSION_YCBCR_709,VK_SAMPLER_YCBCR_RANGE_ITU_NARROW,VK_FILTER_LINEAR,
                    true,0,(VkComponentMapping){0},VK_CHROMA_LOCATION_MIDPOINT,VK_CHROMA_LOCATION_MIDPOINT,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        }
        release_img(&im);
    }
}

typedef struct { int version, numFds, numInts; int data[]; } NativeHandle;
static bool fill_ahb(AHardwareBuffer *buffer,const AHardwareBuffer_Desc *desc,const VideoFormat *f)
{
    AHardwareBuffer_Planes p={0};
    int locked=AHardwareBuffer_lockPlanes(buffer,AHARDWAREBUFFER_USAGE_CPU_WRITE_OFTEN,-1,NULL,&p);
    if(locked){printf("AHB fill=SKIP lock=%d\n",locked);return false;}
    bool valid=f->planes>1 ? p.planeCount==3 : p.planeCount==1;
    if(valid) for(unsigned plane=0;plane<p.planeCount;++plane) {
        unsigned w=desc->width/(plane?2:1),h=desc->height/(plane?2:1);
        for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x) {
            uint8_t *dst=(uint8_t *)p.planes[plane].data+y*p.planes[plane].rowStride+x*p.planes[plane].pixelStride;
            if(f->format==VK_FORMAT_R8G8B8A8_UNORM) {uint8_t values[]={128,64,255,255};memcpy(dst,values,4);}
            else if(f->format==VK_FORMAT_A2B10G10R10_UNORM_PACK32) {
                uint32_t value=512u|(256u<<10)|(1023u<<20)|(3u<<30);memcpy(dst,&value,4);
            } else if(f->format==VK_FORMAT_R16G16B16A16_SFLOAT) {
                uint16_t values[]={0x3800,0x3400,0x4000,0x3c00};memcpy(dst,values,8);
            } else {
                unsigned code=!plane?sample_code(f,0,0,x,y,0,0,false):
                    (plane==1?100:140)*(1u<<(f->bits-8));store_code(dst,code,f->bits);
            }
        }
    }
    int fence=-1;int unlocked=AHardwareBuffer_unlock(buffer,&fence);
    if(fence>=0) {struct pollfd wait={.fd=fence,.events=POLLIN};valid &= poll(&wait,1,10000)>0;close(fence);}
    return valid&&!unlocked;
}

static void import_ahb(AHardwareBuffer *buffer,const AHardwareBuffer_Desc *desc,
                      const VkAndroidHardwareBufferPropertiesANDROID *props,
                      const VkAndroidHardwareBufferFormatProperties2ANDROID *format,bool external)
{
    VideoFormat f={.format=format->format,.bits=8,.planes=0};
    if(desc->format==0x36){f.bits=10;f.planes=2;}
    else if(desc->format==0x23)f.planes=2;
    else if(desc->format==0x2b)f.bits=10;
    else if(desc->format==0x16)f.bits=16;
    if(!fill_ahb(buffer,desc,&f)){++skipped;return;}
    Img im={.fmt=f.format,.w=desc->width,.h=desc->height,.d=1,.mips=1,.layers=1,
        .samples=VK_SAMPLE_COUNT_1_BIT,.aspect=VK_IMAGE_ASPECT_COLOR_BIT};
    VkExternalFormatANDROID ef={.sType=VK_STRUCTURE_TYPE_EXTERNAL_FORMAT_ANDROID,.externalFormat=external?format->externalFormat:0};
    VkExternalMemoryImageCreateInfo ei={.sType=VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO,.pNext=external?&ef:NULL,
        .handleTypes=VK_EXTERNAL_MEMORY_HANDLE_TYPE_ANDROID_HARDWARE_BUFFER_BIT_ANDROID};
    VkImageCreateInfo ci={.sType=VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,.pNext=&ei,.imageType=VK_IMAGE_TYPE_2D,
        .format=external?VK_FORMAT_UNDEFINED:f.format,.extent={desc->width,desc->height,1},.mipLevels=1,.arrayLayers=1,
        .samples=VK_SAMPLE_COUNT_1_BIT,.tiling=VK_IMAGE_TILING_OPTIMAL,.usage=VK_IMAGE_USAGE_SAMPLED_BIT};
    VkResult creation=vkCreateImage(dev,&ci,NULL,&im.img);
    char name[80];snprintf(name,sizeof(name),"ahb-import-format%u-ext%u",desc->format,external);
    if(creation){result(name,1);printf("AHB create=%d\n",creation);return;}
    VkImportAndroidHardwareBufferInfoANDROID import={.sType=VK_STRUCTURE_TYPE_IMPORT_ANDROID_HARDWARE_BUFFER_INFO_ANDROID,.buffer=buffer};
    VkMemoryDedicatedAllocateInfo dedicated={.sType=VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO,.pNext=&import,.image=im.img};
    unsigned type=0;while(type<memprops.memoryTypeCount && !(props->memoryTypeBits&(1u<<type)))++type;
    if(type==memprops.memoryTypeCount)exit(2);
    VkMemoryAllocateInfo ai={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.pNext=&dedicated,
        .allocationSize=props->allocationSize,.memoryTypeIndex=type};
    VkResult allocated=vkAllocateMemory(dev,&ai,NULL,&im.mem);
    if(allocated){result(name,1);printf("AHB allocate=%d\n",allocated);vkDestroyImage(dev,im.img,NULL);return;}
    VKC(vkBindImageMemory(dev,im.img,im.mem,0));result(name,0);
    VkCommandBuffer cb=cb_begin();
    VkImageMemoryBarrier acquire={.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,.dstAccessMask=VK_ACCESS_SHADER_READ_BIT,
        .oldLayout=VK_IMAGE_LAYOUT_UNDEFINED,.newLayout=VK_IMAGE_LAYOUT_GENERAL,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_FOREIGN_EXT,
        .dstQueueFamilyIndex=qfam,.image=im.img,.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}};
    vkCmdPipelineBarrier(cb,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,0,0,NULL,0,NULL,1,&acquire);finish(cb);
    sample_round(&f,&im,format->suggestedYcbcrModel,format->suggestedYcbcrRange,VK_FILTER_NEAREST,false,
        external?format->externalFormat:0,format->samplerYcbcrConversionComponents,format->suggestedXChromaOffset,
        format->suggestedYChromaOffset,VK_IMAGE_LAYOUT_GENERAL);
    cb=cb_begin();
    VkImageMemoryBarrier release={.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_SHADER_READ_BIT,
        .oldLayout=VK_IMAGE_LAYOUT_GENERAL,.newLayout=VK_IMAGE_LAYOUT_GENERAL,.srcQueueFamilyIndex=qfam,
        .dstQueueFamilyIndex=VK_QUEUE_FAMILY_FOREIGN_EXT,.image=im.img,.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}};
    vkCmdPipelineBarrier(cb,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,0,0,NULL,0,NULL,1,&release);finish(cb);
    release_img(&im);
}

static void ahb_inventory(void)
{
    PFN_vkGetAndroidHardwareBufferPropertiesANDROID query=(PFN_vkGetAndroidHardwareBufferPropertiesANDROID)vkGetDeviceProcAddr(dev,"vkGetAndroidHardwareBufferPropertiesANDROID");
    if(!query) exit(2);
    void *lib=dlopen("libnativewindow.so",RTLD_NOW|RTLD_LOCAL);
    const NativeHandle *(*get_handle)(const AHardwareBuffer *)=dlsym(lib,"AHardwareBuffer_getNativeHandle");
    const unsigned android_formats[]={1,0x2b,0x16,0x23,0x36,0x3c};
    for(unsigned i=0;i<ARRAY_LEN(android_formats);++i) {
        unsigned width=getenv("QUASAR_VIDEO_WIDTH")?(unsigned)strtoul(getenv("QUASAR_VIDEO_WIDTH"),NULL,10):16;
        unsigned height=getenv("QUASAR_VIDEO_HEIGHT")?(unsigned)strtoul(getenv("QUASAR_VIDEO_HEIGHT"),NULL,10):8;
        if(!width||!height||width>1920||height>1080||(width&1)||(height&1))exit(2);
        AHardwareBuffer_Desc desc={.width=width,.height=height,.layers=1,.format=android_formats[i],
            .usage=AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE|AHARDWAREBUFFER_USAGE_CPU_READ_OFTEN|AHARDWAREBUFFER_USAGE_CPU_WRITE_OFTEN};
        printf("AHB format=0x%x supported=%d\n",desc.format,AHardwareBuffer_isSupported(&desc));
        AHardwareBuffer *buffer=NULL;int allocated=AHardwareBuffer_allocate(&desc,&buffer);
        if(allocated) {++skipped;printf("AHB allocate=SKIP error=%d\n",allocated);continue;}
        AHardwareBuffer_describe(buffer,&desc);const NativeHandle *h=get_handle?get_handle(buffer):NULL;
        if(h && h->numFds+h->numInts>=51 && (unsigned)h->data[5]==0x59700795) {
            printf("HANDLE fds=%d ints=%d magic=0x%x width=%u height=%u pixel_stride=%u alloc_format=0x%x planes=%u\n",
                h->numFds,h->numInts,h->data[5],h->data[30],h->data[31],h->data[35],h->data[37],h->data[39]);
            for(unsigned p=0;p<(unsigned)h->data[39] && p<3;++p) {
                unsigned base=41+p*10;if(base+9>=(unsigned)(h->numFds+h->numInts))break;
                uint64_t fields[5];for(unsigned j=0;j<5;++j) fields[j]=(uint32_t)h->data[base+j*2]|((uint64_t)(uint32_t)h->data[base+j*2+1]<<32);
                printf("HANDLE plane=%u size=%llu offset=%llu byte_stride=%llu alloc_w=%llu alloc_h=%llu\n",p,
                    (unsigned long long)fields[0],(unsigned long long)fields[1],(unsigned long long)fields[2],(unsigned long long)fields[3],(unsigned long long)fields[4]);
            }
        }
        AHardwareBuffer_Planes planes={0};int locked=AHardwareBuffer_lockPlanes(buffer,AHARDWAREBUFFER_USAGE_CPU_WRITE_OFTEN,-1,NULL,&planes);
        printf("AHB lockPlanes=%d count=%u stride=%u\n",locked,planes.planeCount,desc.stride);
        if(!locked) {
            for(unsigned p=0;p<planes.planeCount;++p) printf("AHB cpu_plane=%u row=%u pixel=%u\n",p,planes.planes[p].rowStride,planes.planes[p].pixelStride);
            AHardwareBuffer_unlock(buffer,NULL);
        }
        VkAndroidHardwareBufferFormatPropertiesANDROID legacy={.sType=VK_STRUCTURE_TYPE_ANDROID_HARDWARE_BUFFER_FORMAT_PROPERTIES_ANDROID};
        VkAndroidHardwareBufferFormatProperties2ANDROID format={.sType=VK_STRUCTURE_TYPE_ANDROID_HARDWARE_BUFFER_FORMAT_PROPERTIES_2_ANDROID,.pNext=&legacy};
        VkAndroidHardwareBufferPropertiesANDROID properties={.sType=VK_STRUCTURE_TYPE_ANDROID_HARDWARE_BUFFER_PROPERTIES_ANDROID,.pNext=&format};
        VkResult value=query(dev,buffer,&properties);
        if(value==VK_ERROR_INVALID_EXTERNAL_HANDLE && desc.format==0x23) {
            ++skipped;printf("AHB format=0x%x import=SKIP unsupported external layout\n",desc.format);
            AHardwareBuffer_release(buffer);continue;
        }
        if(!format.formatFeatures && legacy.formatFeatures) {
            format.format=legacy.format;format.externalFormat=legacy.externalFormat;format.formatFeatures=legacy.formatFeatures;
            format.samplerYcbcrConversionComponents=legacy.samplerYcbcrConversionComponents;
            format.suggestedYcbcrModel=legacy.suggestedYcbcrModel;format.suggestedYcbcrRange=legacy.suggestedYcbcrRange;
            format.suggestedXChromaOffset=legacy.suggestedXChromaOffset;format.suggestedYChromaOffset=legacy.suggestedYChromaOffset;
        }
        printf("AHB query=%d vk=%u external=%llu flags=0x%llx size=%llu types=0x%x model=%u range=%u x=%u y=%u swizzle=%u,%u,%u,%u\n",
            value,format.format,(unsigned long long)format.externalFormat,(unsigned long long)format.formatFeatures,
            (unsigned long long)properties.allocationSize,properties.memoryTypeBits,format.suggestedYcbcrModel,format.suggestedYcbcrRange,
            format.suggestedXChromaOffset,format.suggestedYChromaOffset,format.samplerYcbcrConversionComponents.r,
            format.samplerYcbcrConversionComponents.g,format.samplerYcbcrConversionComponents.b,format.samplerYcbcrConversionComponents.a);
        char name[60];snprintf(name,sizeof(name),"ahb-query-format%u",desc.format);
        result(name,value!=VK_SUCCESS || !format.externalFormat || !(format.formatFeatures&VK_FORMAT_FEATURE_2_SAMPLED_IMAGE_BIT));
        if(value==VK_SUCCESS && format.externalFormat && (format.formatFeatures&VK_FORMAT_FEATURE_2_SAMPLED_IMAGE_BIT)) {
            if(format.format!=VK_FORMAT_UNDEFINED)import_ahb(buffer,&desc,&properties,&format,false);
            else {++skipped;printf("AHB native-format=SKIP external format required\n");}
            import_ahb(buffer,&desc,&properties,&format,true);
        }
        AHardwareBuffer_release(buffer);
    }
}

static void pvrtc_round(void)
{
    for(fixture_case=0;fixture_case<28;++fixture_case) {
        char path[512];snprintf(path,sizeof(path),"%s/pvrtc-fixtures/case%02u/texture.json",spv_dir,fixture_case);
        FILE *metadata=fopen(path,"r");if(!metadata)exit(2);
        char line[512];fixture_mip=0;bool srgb=false;
        while(fgets(line,sizeof(line),metadata)) {
            if(strstr(line,"\"color_space\":\"sRGB\""))srgb=true;
            char name[64];unsigned w,h,size;
            if(sscanf(line," {\"file\":\"%63[^\"]\",\"width\":%u,\"height\":%u,\"bytes\":%u}",name,&w,&h,&size)!=4)continue;
            if(!w||!h||w>64||h>32||size!=w*h*4)exit(2);
            snprintf(path,sizeof(path),"%s/pvrtc-fixtures/case%02u/mip%02u.rgba",spv_dir,fixture_case,fixture_mip);
            FILE *input=fopen(path,"rb");if(!input)exit(2);uint8_t *bytes=malloc(size);
            if(fread(bytes,1,size,input)!=size || fgetc(input)!=EOF)exit(2);fclose(input);
            VideoFormat f={srgb?VK_FORMAT_R8G8B8A8_SRGB:VK_FORMAT_R8G8B8A8_UNORM,8,0};
            Img im=img_new(f.format,w,h,1,1,VK_SAMPLE_COUNT_1_BIT,U_TEX);
            Buf upload=buf_data(0,bytes,size);VkCommandBuffer cb=cb_begin();barrier(cb,&im,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
            VkBufferImageCopy region={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={w,h,1}};
            vkCmdCopyBufferToImage(cb,upload.buf,im.img,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&region);
            barrier(cb,&im,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);finish(cb);
            rgba_reference=bytes;rgba_reference_width=w;rgba_reference_srgb=srgb;
            sample_round(&f,&im,VK_SAMPLER_YCBCR_MODEL_CONVERSION_RGB_IDENTITY,VK_SAMPLER_YCBCR_RANGE_ITU_FULL,VK_FILTER_NEAREST,
                false,0,(VkComponentMapping){0},VK_CHROMA_LOCATION_MIDPOINT,VK_CHROMA_LOCATION_MIDPOINT,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            rgba_reference=NULL;free(bytes);release_img(&im);release_buf(&upload);++fixture_mip;
        }
        fclose(metadata);
    }
}

int main(int argc,char **argv)
{
    if(argc<4 || argc>5)return 2;setvbuf(stdout,NULL,_IONBF,0);spv_dir=argv[2];result_dir=argc==5?argv[4]:NULL;
    probe_api_version=VK_API_VERSION_1_3;
    VkPhysicalDeviceSamplerYcbcrConversionFeatures ycbcr={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SAMPLER_YCBCR_CONVERSION_FEATURES,.samplerYcbcrConversion=VK_TRUE};
    probe_device_features=&ycbcr;
    const char *ext[]={VK_ANDROID_EXTERNAL_MEMORY_ANDROID_HARDWARE_BUFFER_EXTENSION_NAME,VK_EXT_QUEUE_FAMILY_FOREIGN_EXTENSION_NAME};
    if(!strcmp(argv[3],"ahb")){probe_device_extensions=ext;probe_device_extension_count=2;}
    init_vulkan(argv[1]);
#define VIDEO_LOAD(n) n=(PFN_##n)vkGetDeviceProcAddr(dev,#n);if(!n)return 2;
    VIDEO_FUNCS(VIDEO_LOAD)
    if(!strcmp(argv[3],"private"))private_round();else if(!strcmp(argv[3],"ahb"))ahb_inventory();
    else if(!strcmp(argv[3],"pvrtc"))pvrtc_round();else return 2;
    printf("video_probe=%s checked=%u errors=%u skips=%u\n",errors?"FAIL":"PASS",checked,errors,skipped);
    return errors?1:0;
}
