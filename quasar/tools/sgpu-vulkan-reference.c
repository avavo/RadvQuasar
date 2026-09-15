/* Controlled Samsung compiler/dispatch reference. NOT an independent ICD test. */
#include <errno.h>
#include <vulkan/vulkan.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef INPUT_INDEX
#define INPUT_INDEX 0
#endif
#ifndef SGPU_REFERENCE_DATA_BYTES
#define SGPU_REFERENCE_DATA_BYTES 65536
#endif
_Static_assert(SGPU_REFERENCE_DATA_BYTES == 65536 || SGPU_REFERENCE_DATA_BYTES == 131072 || SGPU_REFERENCE_DATA_BYTES == 262144, "bounded data BO experiment");
_Static_assert(INPUT_INDEX < SGPU_REFERENCE_DATA_BYTES / 4 && INPUT_INDEX != 16, "input bounds/alias");
#define VK_CHECK(x) do { VkResult r=(x); printf("%s result=%d\n",#x,r); if(r!=VK_SUCCESS) return 1; } while(0)
int main(int argc,char **argv)
{
    setvbuf(stdout,NULL,_IONBF,0);
    if(argc!=4 && argc!=5) {fprintf(stderr,"usage: %s shader.spv new-cache-file value [17|32]\n",argv[0]);return 2;}
    unsigned target_index=16;
    if(argc==5) {
        if(!strcmp(argv[4],"17")) target_index=17;
        else if(!strcmp(argv[4],"32")) target_index=32;
        else return 2;
    }
    printf("target_index=%u\n",target_index);
    printf("data_bytes=%u guard_scan_words=%u\n",(unsigned)SGPU_REFERENCE_DATA_BYTES,(unsigned)SGPU_REFERENCE_DATA_BYTES/4);
    char *end; unsigned long v=strtoul(argv[3],&end,0);
    if(!*argv[3] || *end || v>UINT32_MAX || v==0xcafedead) return 2;
    uint32_t value=(uint32_t)v;
    const char *add_one=getenv("SGPU_EXPECT_ADD_ONE");
    const char *add_two=getenv("SGPU_EXPECT_ADD_TWO");
    if(add_two && (strcmp(add_two,"1") || add_one)) return 2;
    if(add_one && strcmp(add_one,"1")) return 2;
    uint32_t addend=add_two ? 2u:add_one ? 1u:0u;
    const char *add_constant=getenv("SGPU_EXPECT_ADD_CONSTANT");
    if(add_constant) {
        if(add_one || add_two) return 2;
        if(!strcmp(add_constant,"64")) addend=64;
        else if(!strcmp(add_constant,"65")) addend=65;
        else if(!strcmp(add_constant,"66")) addend=66;
        else return 2;
    }
    const char *add_literal=getenv("SGPU_EXPECT_ADD_LITERAL");
    if(add_literal) {
        if(add_one || add_two || add_constant) return 2;
        errno=0; char *literal_end; unsigned long long literal=strtoull(add_literal,&literal_end,0);
        if(errno || !*add_literal || *literal_end || literal>UINT32_MAX) return 2;
        addend=(uint32_t)literal;
    }
    uint32_t expected=value+addend;
    printf("expected_addend=%u\n",addend);
    if(expected==0xcafedead) return 2;
    printf("input=0x%08x expected=0x%08x add_one=%u\n",value,expected,add_one!=NULL);
    printf("add_two=%u\n",add_two!=NULL);
    FILE *f=fopen(argv[1],"rb"); if(!f) return 1;
    if(fseek(f,0,SEEK_END)) return 1;
    long size=ftell(f); if(size<=0 || size%4 || size>65536) return 1;
    rewind(f); uint32_t *code=malloc((size_t)size); if(!code) return 1;
    if(fread(code,1,(size_t)size,f)!=(size_t)size) return 1;
    fclose(f);
    VkApplicationInfo app={.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO,.pApplicationName="SGPU reference",.apiVersion=VK_API_VERSION_1_0};
    VkInstanceCreateInfo ici={.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,.pApplicationInfo=&app};
    VkInstance instance; VK_CHECK(vkCreateInstance(&ici,NULL,&instance));
    uint32_t count=0; VK_CHECK(vkEnumeratePhysicalDevices(instance,&count,NULL));
    if(!count || count>16) return 1;
    VkPhysicalDevice devices[16]; VK_CHECK(vkEnumeratePhysicalDevices(instance,&count,devices));
    VkPhysicalDevice physical=VK_NULL_HANDLE;
    for(uint32_t i=0;i<count;i++) {VkPhysicalDeviceProperties p;vkGetPhysicalDeviceProperties(devices[i],&p);
        printf("device=%s vendor=%x id=%x driver=%x\n",p.deviceName,p.vendorID,p.deviceID,p.driverVersion);
        if(p.vendorID==0x144d && p.deviceID==0x02600200) physical=devices[i];}
    if(!physical) return 1;
    uint32_t nq=0;vkGetPhysicalDeviceQueueFamilyProperties(physical,&nq,NULL);if(!nq || nq>32) return 1;
    VkQueueFamilyProperties qp[32];vkGetPhysicalDeviceQueueFamilyProperties(physical,&nq,qp);
    uint32_t family=UINT32_MAX;
    for(uint32_t i=0;i<nq;i++) {printf("queue_family=%u flags=%x count=%u\n",i,qp[i].queueFlags,qp[i].queueCount);
        if((qp[i].queueFlags&VK_QUEUE_COMPUTE_BIT) &&
           (family==UINT32_MAX || !(qp[i].queueFlags&VK_QUEUE_GRAPHICS_BIT))) family=i;}
    if(family==UINT32_MAX) return 1;
    float priority=1;
    VkDeviceQueueCreateInfo qci={.sType=VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,.queueFamilyIndex=family,.queueCount=1,.pQueuePriorities=&priority};
    VkDeviceCreateInfo dci={.sType=VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,.queueCreateInfoCount=1,.pQueueCreateInfos=&qci};
    VkDevice device;VK_CHECK(vkCreateDevice(physical,&dci,NULL,&device));
    VkQueue queue;vkGetDeviceQueue(device,family,0,&queue);
    VkBufferCreateInfo bci={.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,.size=SGPU_REFERENCE_DATA_BYTES,.usage=VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,.sharingMode=VK_SHARING_MODE_EXCLUSIVE};
    VkBuffer buffer;VK_CHECK(vkCreateBuffer(device,&bci,NULL,&buffer));
    VkMemoryRequirements req;vkGetBufferMemoryRequirements(device,buffer,&req);
    VkPhysicalDeviceMemoryProperties mp;vkGetPhysicalDeviceMemoryProperties(physical,&mp);
    uint32_t type=UINT32_MAX;
    for(uint32_t i=0;i<mp.memoryTypeCount;i++) if((req.memoryTypeBits&(1u<<i)) && (mp.memoryTypes[i].propertyFlags&VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT)) {type=i;break;}
    if(type==UINT32_MAX) return 1;
    printf("allocation_size=%llu memory_type=%u flags=%x\n",(unsigned long long)req.size,type,mp.memoryTypes[type].propertyFlags);
    VkMemoryAllocateInfo mai={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.allocationSize=req.size,.memoryTypeIndex=type};
    VkDeviceMemory memory;VK_CHECK(vkAllocateMemory(device,&mai,NULL,&memory));
    VK_CHECK(vkBindBufferMemory(device,buffer,memory,0));
    void *mapped;VK_CHECK(vkMapMemory(device,memory,0,VK_WHOLE_SIZE,0,&mapped));
    volatile uint32_t *words=mapped;for(unsigned i=0;i<SGPU_REFERENCE_DATA_BYTES/4;i++) words[i]=0xcafedead;
#ifdef SGPU_REFERENCE_SSBO_READ
    words[INPUT_INDEX]=value;
    uint32_t push_value=~value;
    printf("ssbo_input_index=%u ssbo_input=%08x distinct_push=%08x\n",(unsigned)INPUT_INDEX,value,push_value);
#else
    uint32_t push_value=value;
#endif
    VkMappedMemoryRange range={.sType=VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE,.memory=memory,.size=VK_WHOLE_SIZE};
    VK_CHECK(vkFlushMappedMemoryRanges(device,1,&range));
    VkDescriptorSetLayoutBinding binding={.binding=0,.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,.descriptorCount=1,.stageFlags=VK_SHADER_STAGE_COMPUTE_BIT};
    VkDescriptorSetLayoutCreateInfo slci={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,.bindingCount=1,.pBindings=&binding};
    VkDescriptorSetLayout setlayout;VK_CHECK(vkCreateDescriptorSetLayout(device,&slci,NULL,&setlayout));
    VkPushConstantRange push={.stageFlags=VK_SHADER_STAGE_COMPUTE_BIT,.size=4};
    VkPipelineLayoutCreateInfo plci={.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,.setLayoutCount=1,.pSetLayouts=&setlayout,.pushConstantRangeCount=1,.pPushConstantRanges=&push};
    VkPipelineLayout layout;VK_CHECK(vkCreatePipelineLayout(device,&plci,NULL,&layout));
    VkShaderModuleCreateInfo smci={.sType=VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,.codeSize=(size_t)size,.pCode=code};
    VkShaderModule shader;VK_CHECK(vkCreateShaderModule(device,&smci,NULL,&shader));free(code);
    VkPipelineCacheCreateInfo pcci={.sType=VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO};
    VkPipelineCache cache;VK_CHECK(vkCreatePipelineCache(device,&pcci,NULL,&cache));
    VkComputePipelineCreateInfo cpci={.sType=VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage={.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_COMPUTE_BIT,.module=shader,.pName="main"},.layout=layout};
    VkPipeline pipeline;VK_CHECK(vkCreateComputePipelines(device,cache,1,&cpci,NULL,&pipeline));
    size_t cache_size=0;VK_CHECK(vkGetPipelineCacheData(device,cache,&cache_size,NULL));
    void *cache_bytes=malloc(cache_size);if(!cache_bytes) return 1;
    VK_CHECK(vkGetPipelineCacheData(device,cache,&cache_size,cache_bytes));
    f=fopen(argv[2],"wbx");if(!f) {perror("cache-exclusive");return 1;}
    if(fwrite(cache_bytes,1,cache_size,f)!=cache_size || fclose(f)) return 1;
    free(cache_bytes);printf("cache_bytes=%zu\n",cache_size);
    VkDescriptorPoolSize ps={.type=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,.descriptorCount=1};
    VkDescriptorPoolCreateInfo dpci={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,.maxSets=1,.poolSizeCount=1,.pPoolSizes=&ps};
    VkDescriptorPool pool;VK_CHECK(vkCreateDescriptorPool(device,&dpci,NULL,&pool));
    VkDescriptorSetAllocateInfo sai={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,.descriptorPool=pool,.descriptorSetCount=1,.pSetLayouts=&setlayout};
    VkDescriptorSet set;VK_CHECK(vkAllocateDescriptorSets(device,&sai,&set));
    VkDescriptorBufferInfo bi={.buffer=buffer,.range=SGPU_REFERENCE_DATA_BYTES};
    VkWriteDescriptorSet write={.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=set,.descriptorCount=1,.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,.pBufferInfo=&bi};
    vkUpdateDescriptorSets(device,1,&write,0,NULL);
    VkCommandPoolCreateInfo pci={.sType=VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,.queueFamilyIndex=family};
    VkCommandPool commandpool;VK_CHECK(vkCreateCommandPool(device,&pci,NULL,&commandpool));
    VkCommandBufferAllocateInfo cai={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,.commandPool=commandpool,.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY,.commandBufferCount=1};
    VkCommandBuffer cb;VK_CHECK(vkAllocateCommandBuffers(device,&cai,&cb));
    VkCommandBufferBeginInfo begin={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};VK_CHECK(vkBeginCommandBuffer(cb,&begin));
    vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_COMPUTE,pipeline);
    vkCmdBindDescriptorSets(cb,VK_PIPELINE_BIND_POINT_COMPUTE,layout,0,1,&set,0,NULL);
    vkCmdPushConstants(cb,layout,VK_SHADER_STAGE_COMPUTE_BIT,0,4,&push_value);
    vkCmdDispatch(cb,1,1,1);
    VkMemoryBarrier barrier={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_SHADER_WRITE_BIT,.dstAccessMask=VK_ACCESS_HOST_READ_BIT};
    vkCmdPipelineBarrier(cb,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,1,&barrier,0,NULL,0,NULL);
    VK_CHECK(vkEndCommandBuffer(cb));
    for(unsigned i=0;i<SGPU_REFERENCE_DATA_BYTES/4;i++) {
#ifdef SGPU_REFERENCE_SSBO_READ
        if(i==INPUT_INDEX) { if(words[i]!=value) return 1; continue; }
#endif
        if(words[i]!=0xcafedead) return 1;
    }
    puts("negative_control=PASS; dispatch=1x1x1 local=1x1x1; fence_timeout_ns=2000000000");
    VkFenceCreateInfo fci={.sType=VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};VkFence fence;VK_CHECK(vkCreateFence(device,&fci,NULL,&fence));
    VkSubmitInfo submit={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,.commandBufferCount=1,.pCommandBuffers=&cb};
    VK_CHECK(vkQueueSubmit(queue,1,&submit,fence));
    VK_CHECK(vkWaitForFences(device,1,&fence,VK_TRUE,2000000000));
    VK_CHECK(vkInvalidateMappedMemoryRanges(device,1,&range));
    unsigned bad=0;for(unsigned i=0;i<SGPU_REFERENCE_DATA_BYTES/4;i++) {
#ifdef SGPU_REFERENCE_SSBO_READ
        if(i==INPUT_INDEX) { if(words[i]!=value) bad++; continue; }
#endif
        if(words[i]!=(i==target_index ? expected:0xcafedead)) bad++;
    }
    printf("readback=%08x expected=%08x mismatches=%u vendor_shader=%s independent_driver=0\n",words[target_index],expected,bad,bad ? "FAIL":"PASS");
    vkDestroyFence(device,fence,NULL);vkDestroyCommandPool(device,commandpool,NULL);
    vkDestroyDescriptorPool(device,pool,NULL);vkDestroyPipeline(device,pipeline,NULL);
    vkDestroyPipelineCache(device,cache,NULL);vkDestroyShaderModule(device,shader,NULL);
    vkDestroyPipelineLayout(device,layout,NULL);vkDestroyDescriptorSetLayout(device,setlayout,NULL);
    vkUnmapMemory(device,memory);vkDestroyBuffer(device,buffer,NULL);vkFreeMemory(device,memory,NULL);
    vkDestroyDevice(device,NULL);vkDestroyInstance(instance,NULL);return bad ? 1:0;
}
