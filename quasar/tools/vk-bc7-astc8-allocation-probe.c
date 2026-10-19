/* SPDX-License-Identifier: MIT */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#define QUASAR_IMAGE_MEMORY_NO_MAIN
#include "vk-image-memory-probe.c"
#pragma clang diagnostic pop

int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    setvbuf(stdout,NULL,_IONBF,0);init_vulkan(argv[1]);
#define LOAD(n) n=(PFN_##n)vkGetDeviceProcAddr(dev,#n);if(!n)return 2;
    EXTRA_FUNCS(LOAD)
#undef LOAD
    for(unsigned srgb=0;srgb<2;srgb++) for(unsigned levels=1;levels<=13;levels+=12){
        VkImageCreateInfo info={.sType=VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,.imageType=VK_IMAGE_TYPE_2D,
            .format=srgb?VK_FORMAT_BC7_SRGB_BLOCK:VK_FORMAT_BC7_UNORM_BLOCK,.extent={4096,4096,1},
            .mipLevels=levels,.arrayLayers=1,.samples=VK_SAMPLE_COUNT_1_BIT,
            .tiling=VK_IMAGE_TILING_OPTIMAL,.usage=VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT|
                VK_IMAGE_USAGE_TRANSFER_SRC_BIT,.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED};
        VkImage image;VKC(vkCreateImage(dev,&info,NULL,&image));
        VkMemoryRequirements requirement;vkGetImageMemoryRequirements(dev,image,&requirement);
        printf("bcn_memory format=%s extent=4096x4096 levels=%u bytes=%llu alignment=%llu\n",
            srgb?"bc7s":"bc7",levels,(unsigned long long)requirement.size,(unsigned long long)requirement.alignment);
        vkDestroyImage(dev,image,NULL);
    }
    printf("bcn_allocation_probe=PASS images=4 memory_allocated=0 gpu_submitted=0 game_tested=0\n");
    vkDestroyDevice(dev,NULL);return 0;
}
