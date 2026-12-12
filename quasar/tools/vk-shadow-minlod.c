#include <math.h>
#define main quasar_scene_main
#include "vk-scenes.c"
#undef main
int main(int argc,char **argv)
{
    if (argc != 3) return 2;
    setvbuf(stdout,NULL,_IONBF,0);
    spv_dir=argv[2];
    static const char *ext[]={"VK_EXT_image_view_min_lod"};
    VkPhysicalDeviceImageViewMinLodFeaturesEXT feature={
        .sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_VIEW_MIN_LOD_FEATURES_EXT,.minLod=VK_TRUE};
    probe_device_extensions=ext;probe_device_extension_count=1;probe_device_features=&feature;
    init_vulkan(argv[1]);
    Img tex=img_new(VK_FORMAT_D32_SFLOAT,8,8,4,1,VK_SAMPLE_COUNT_1_BIT,U_TEX);
    float data[8*8];
    for(unsigned level=0;level<4;level++){
        unsigned size=8>>level;
        for(unsigned i=0;i<size*size;i++)data[i]=level==2 ? .75f : .25f;
        img_upload(&tex,VK_IMAGE_ASPECT_DEPTH_BIT,level,0,data,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }
    VkImageViewMinLodCreateInfoEXT minlod={.sType=VK_STRUCTURE_TYPE_IMAGE_VIEW_MIN_LOD_CREATE_INFO_EXT,.minLod=2.0f};
    VkImageViewCreateInfo vi={.sType=VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,.pNext=&minlod,.image=tex.img,
      .viewType=VK_IMAGE_VIEW_TYPE_2D,.format=tex.fmt,.subresourceRange={VK_IMAGE_ASPECT_DEPTH_BIT,0,4,0,1}};
    VkImageView view; VKC(vkCreateImageView(dev,&vi,NULL,&view));
    Target target=target_begin(VK_FORMAT_R8G8B8A8_UNORM,16,16);
    PipeDesc pd=pipe_defaults(target.rp,"fstri.vert","shadow-minlod.frag",1);
    vkCmdBindPipeline(target.cb,VK_PIPELINE_BIND_POINT_GRAPHICS,pipe_new(&pd));
    VkSamplerCreateInfo sci={.sType=VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,.magFilter=VK_FILTER_NEAREST,.minFilter=VK_FILTER_NEAREST,.mipmapMode=VK_SAMPLER_MIPMAP_MODE_NEAREST,.addressModeU=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,.addressModeV=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,.addressModeW=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,.compareEnable=VK_TRUE,.compareOp=VK_COMPARE_OP_LESS,.maxLod=4};
    VkSampler sampler; VKC(vkCreateSampler(dev,&sci,NULL,&sampler));
    ds_bind(target.cb,ds_new(view,sampler,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
    float pc[16]={0,0,1.0f/16,1.0f/16,0,0,0,1};
    push(target.cb,pc);vkCmdDraw(target.cb,3,1,0,0);
    vkCmdEndRenderPass(target.cb);cb_submit(target.cb);
    Buf out=buf_new(16*16*4,0);VkCommandBuffer cb=cb_begin();
    VkBufferImageCopy copy={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={16,16,1}};
    vkCmdCopyImageToBuffer(cb,target.rt.img,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,out.buf,1,&copy);
    mem_barrier(cb);cb_submit(cb);
    unsigned wrong=0;for(unsigned i=0;i<16*16;i++)if(memcmp(out.map+4*i,(uint8_t[4]){255,255,255,255},4))wrong++;
    printf("shadow_minlod=%s wrong=%u first=%u,%u,%u,%u expected=255,255,255,255\n",wrong?"FAIL":"PASS",wrong,out.map[0],out.map[1],out.map[2],out.map[3]);
    return wrong?1:0;
}
