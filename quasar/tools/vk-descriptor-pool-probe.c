#define main quasar_scenes_main
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#pragma clang diagnostic ignored "-Wunused-but-set-variable"
#include "vk-scenes.c"
#pragma clang diagnostic pop
#undef main

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc != 2) return 2;
    init_vulkan(argv[1]);
    PFN_vkFreeDescriptorSets free_sets = (PFN_vkFreeDescriptorSets)vkGetDeviceProcAddr(dev, "vkFreeDescriptorSets");
    PFN_vkDestroyDescriptorPool destroy_pool = (PFN_vkDestroyDescriptorPool)vkGetDeviceProcAddr(dev, "vkDestroyDescriptorPool");
    PFN_vkDestroyDescriptorSetLayout destroy_layout = (PFN_vkDestroyDescriptorSetLayout)vkGetDeviceProcAddr(dev, "vkDestroyDescriptorSetLayout");
    if (!free_sets || !destroy_pool || !destroy_layout) return 1;
    VkDescriptorSetLayoutBinding binding[2] = {
        {.binding=0, .descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .descriptorCount=1, .stageFlags=VK_SHADER_STAGE_COMPUTE_BIT},
        {.binding=1, .descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, .descriptorCount=1, .stageFlags=VK_SHADER_STAGE_COMPUTE_BIT}};
    VkDescriptorSetLayoutCreateInfo li = {.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
                                         .bindingCount=2, .pBindings=binding};
    VkDescriptorSetLayout layout;
    VKC(vkCreateDescriptorSetLayout(dev, &li, NULL, &layout));
    VkDescriptorPoolSize sizes[2] = {{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1}, {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1}};
    VkDescriptorPoolCreateInfo pi = {.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
                                    .flags=VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT,
                                    .maxSets=32, .poolSizeCount=2, .pPoolSizes=sizes};
    VkDescriptorPool pool;
    VKC(vkCreateDescriptorPool(dev, &pi, NULL, &pool));
    VkDescriptorSetAllocateInfo ai = {.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
                                     .descriptorPool=pool, .descriptorSetCount=1, .pSetLayouts=&layout};
    VkDescriptorSet first, next=(VkDescriptorSet)(uintptr_t)1;
    VKC(vkAllocateDescriptorSets(dev, &ai, &first));
    unsigned wrong=0;
    for (unsigned i=0; i<32; i++) {
        VkResult result=vkAllocateDescriptorSets(dev, &ai, &next);
        printf("EXHAUST iteration=%u result=%d null_set=%d expected=%d\n", i, result, next==VK_NULL_HANDLE, VK_ERROR_OUT_OF_POOL_MEMORY);
        wrong += result!=VK_ERROR_OUT_OF_POOL_MEMORY || next!=VK_NULL_HANDLE;
    }
    VKC(free_sets(dev, pool, 1, &first));
    VKC(vkAllocateDescriptorSets(dev, &ai, &next));
    VKC(free_sets(dev, pool, 1, &next));
    destroy_pool(dev, pool, NULL);
    destroy_layout(dev, layout, NULL);

    VkDescriptorPoolSize size={VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 16};
    pi.maxSets=32; pi.poolSizeCount=1; pi.pPoolSizes=&size;
    VKC(vkCreateDescriptorPool(dev, &pi, NULL, &pool));
    li.bindingCount=1; binding[0].descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_IMAGE; binding[0].descriptorCount=1;
    VKC(vkCreateDescriptorSetLayout(dev, &li, NULL, &layout));
    ai.descriptorPool=pool; ai.pSetLayouts=&layout;
    VkDescriptorSet small[16];
    for (unsigned i=0; i<16; i++) VKC(vkAllocateDescriptorSets(dev, &ai, &small[i]));
    for (unsigned i=0; i<16; i+=2) VKC(free_sets(dev, pool, 1, &small[i]));
    binding[0].descriptorCount=2;
    VkDescriptorSetLayout large;
    VKC(vkCreateDescriptorSetLayout(dev, &li, NULL, &large));
    ai.pSetLayouts=&large;
    VkResult fragmented=vkAllocateDescriptorSets(dev, &ai, &next);
    printf("FRAGMENT result=%d null_set=%d allowed_success_or_fragmented=1\n", fragmented, next==VK_NULL_HANDLE);
    if (fragmented==VK_SUCCESS) VKC(free_sets(dev, pool, 1, &next));
    else wrong += (fragmented!=VK_ERROR_FRAGMENTED_POOL && fragmented!=VK_ERROR_OUT_OF_POOL_MEMORY) || next!=VK_NULL_HANDLE;
    destroy_pool(dev, pool, NULL);
    destroy_layout(dev, layout, NULL);
    destroy_layout(dev, large, NULL);
    printf("descriptor_pool_probe=%s wrong=%u gpu_submitted=0 exhaustion_attempts=32\n", wrong?"FAIL":"PASS", wrong);
    return wrong?1:0;
}
