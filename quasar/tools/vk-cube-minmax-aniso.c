#include <math.h>
#define main quasar_scene_main
#include "vk-scenes.c"
#undef main
int main(int argc,char **argv)
{
    if (argc != 4) return 2;
    setvbuf(stdout,NULL,_IONBF,0);
    spv_dir=argv[2];probe_filter_minmax=true;probe_api_version=VK_API_VERSION_1_2;
    static const char *ext[]={"VK_EXT_image_view_min_lod"};
    VkPhysicalDeviceImageViewMinLodFeaturesEXT feature={
        .sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_VIEW_MIN_LOD_FEATURES_EXT,.minLod=VK_TRUE};
    probe_device_extensions=ext;probe_device_extension_count=1;probe_device_features=&feature;
    init_vulkan(argv[1]);
    Img tex=img_new_ex(VK_FORMAT_R8G8B8A8_UNORM,8,8,1,4,6,VK_SAMPLE_COUNT_1_BIT,U_TEX,IMG_CUBE);
    uint8_t data[8*8*4];
    const uint8_t colors[4][4]={{255,0,0,255},{0,255,0,255},{0,0,255,255},{255,255,0,255}};
    for(unsigned level=0;level<4;level++){
        unsigned size=8>>level;
        for(unsigned face=0;face<6;face++){
            uint8_t v=face==0?40:face==4?200:120;
            for(unsigned i=0;i<size*size;i++){uint8_t p[4]={v,v,v,255};memcpy(data+4*i,p,4);}
            img_upload(&tex,VK_IMAGE_ASPECT_COLOR_BIT,level,face,data,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        }
    }
    VkImageViewMinLodCreateInfoEXT minlod={.sType=VK_STRUCTURE_TYPE_IMAGE_VIEW_MIN_LOD_CREATE_INFO_EXT,.minLod=0.0f};
    VkImageViewCreateInfo vi={.sType=VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,.pNext=&minlod,.image=tex.img,
      .viewType=VK_IMAGE_VIEW_TYPE_CUBE,.format=tex.fmt,.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,4,0,6}};
    VkImageView view; VKC(vkCreateImageView(dev,&vi,NULL,&view));
    Target target=target_begin(VK_FORMAT_R8G8B8A8_UNORM,16,16);
    PipeDesc pd=pipe_defaults(target.rp,"fstri.vert","cube-minlod.frag",1);
    vkCmdBindPipeline(target.cb,VK_PIPELINE_BIND_POINT_GRAPHICS,pipe_new(&pd));
    VkSamplerReductionModeCreateInfo mode={.sType=VK_STRUCTURE_TYPE_SAMPLER_REDUCTION_MODE_CREATE_INFO,.reductionMode=argv[3][0]=='m'&&argv[3][1]=='i'?VK_SAMPLER_REDUCTION_MODE_MIN:VK_SAMPLER_REDUCTION_MODE_MAX};
    VkSamplerCreateInfo sci={.sType=VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,.pNext=&mode,.magFilter=VK_FILTER_LINEAR,.minFilter=VK_FILTER_LINEAR,.mipmapMode=VK_SAMPLER_MIPMAP_MODE_NEAREST,.addressModeU=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,.addressModeV=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,.addressModeW=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,.maxLod=0,.anisotropyEnable=VK_TRUE,.maxAnisotropy=8};
    VkSampler sampler;VKC(vkCreateSampler(dev,&sci,NULL,&sampler));
    ds_bind(target.cb,ds_new(view,sampler,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
    float pc[16]={0,0,1.0f/16,1.0f/16,0,0,0,1};
    push(target.cb,pc);vkCmdDraw(target.cb,3,1,0,0);
    vkCmdEndRenderPass(target.cb);cb_submit(target.cb);
    Buf out=buf_new(16*16*4,0);VkCommandBuffer cb=cb_begin();
    VkBufferImageCopy copy={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={16,16,1}};
    vkCmdCopyImageToBuffer(cb,target.rt.img,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,out.buf,1,&copy);
    mem_barrier(cb);cb_submit(cb);
    unsigned wrong=0;bool minimum=argv[3][0]=='m'&&argv[3][1]=='i';
    uint8_t expected[4]={minimum?40:200,minimum?40:200,minimum?40:200,255};
    for(unsigned i=0;i<16*16;i++)if(memcmp(out.map+4*i,expected,4))wrong++;
    printf("cube_edge_minmax=%s wrong=%u first=%u,%u,%u,%u expected=minmax\n",wrong?"FAIL":"PASS",wrong,out.map[0],out.map[1],out.map[2],out.map[3]);
    return wrong?1:0;
}
