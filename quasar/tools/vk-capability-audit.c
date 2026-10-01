/* Enumerate advertisement separately from hardware execution. */
#define VK_NO_PROTOTYPES
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vulkan.h>

static VkPhysicalDevice phys;
static uint32_t api_version, extension_count;
static VkExtensionProperties *extensions;
static PFN_vkGetPhysicalDeviceFeatures2 get_features2;

static int has_extension(const char *name)
{
    for (uint32_t i = 0; i < extension_count; i++)
        if (!strcmp(extensions[i].extensionName, name)) return 1;
    return 0;
}

#include "vk-capability-fields.h"

#define CHECK(x) do { VkResult r=(x); if(r!=VK_SUCCESS) {printf("FAIL %s result=%d\n",#x,r); return 1;} } while(0)
#define LOAD(n) PFN_##n n=(PFN_##n)gipa(instance,#n); if(!n){printf("FAIL missing %s\n",#n);return 1;}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if(argc!=2){printf("usage: vk-capability-audit <icd.so|system>\n");return 2;}
    int system=!strcmp(argv[1],"system");
    void *lib=dlopen(system?"libvulkan.so":argv[1],RTLD_NOW|RTLD_LOCAL);
    if(!lib){printf("FAIL dlopen %s\n",dlerror());return 1;}
    PFN_vkGetInstanceProcAddr gipa=(PFN_vkGetInstanceProcAddr)dlsym(lib,system?"vkGetInstanceProcAddr":"vk_icdGetInstanceProcAddr");
    if(!gipa)return 1;
    VkInstance instance=VK_NULL_HANDLE;
    LOAD(vkCreateInstance)
    LOAD(vkEnumerateInstanceExtensionProperties)
    uint32_t ni=0;
    CHECK(vkEnumerateInstanceExtensionProperties(NULL,&ni,NULL));
    VkExtensionProperties *ie=calloc(ni,sizeof(*ie));
    if(!ie)return 1;
    CHECK(vkEnumerateInstanceExtensionProperties(NULL,&ni,ie));
    const char *wanted[]={"VK_KHR_surface","VK_KHR_android_surface"};
    const char *enabled[2];uint32_t ne=0;
    for(uint32_t i=0;i<ni;i++){
        printf("INSTANCE_EXT %s %u\n",ie[i].extensionName,ie[i].specVersion);
        for(unsigned j=0;j<2;j++)if(!strcmp(ie[i].extensionName,wanted[j])){
            enabled[ne++]=wanted[j];printf("INSTANCE_ENABLED %s\n",wanted[j]);
        }
    }
    PFN_vkEnumerateInstanceVersion version=(PFN_vkEnumerateInstanceVersion)gipa(NULL,"vkEnumerateInstanceVersion");
    uint32_t supported=VK_API_VERSION_1_1;
    if(version)CHECK(version(&supported));
    /* Vulkan 1.3 is the common DXVK 2.x entry point; query newer physical-device capabilities too. */
    VkApplicationInfo app={.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO,.pApplicationName="quasar-p72-capabilities",.apiVersion=supported<VK_API_VERSION_1_3?supported:VK_API_VERSION_1_3};
    VkInstanceCreateInfo ici={.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,.pApplicationInfo=&app,.enabledExtensionCount=ne,.ppEnabledExtensionNames=enabled};
    CHECK(vkCreateInstance(&ici,NULL,&instance));
    free(ie);
    LOAD(vkEnumeratePhysicalDevices)
    LOAD(vkEnumerateDeviceExtensionProperties)
    LOAD(vkGetPhysicalDeviceProperties)
    LOAD(vkGetPhysicalDeviceProperties2)
    LOAD(vkGetPhysicalDeviceMemoryProperties)
    LOAD(vkGetPhysicalDeviceQueueFamilyProperties)
    LOAD(vkGetPhysicalDeviceFormatProperties)
    LOAD(vkGetPhysicalDeviceImageFormatProperties)
    LOAD(vkDestroyInstance)
    get_features2=(PFN_vkGetPhysicalDeviceFeatures2)gipa(instance,"vkGetPhysicalDeviceFeatures2");
    if(!get_features2)return 1;
    uint32_t n=1;
    VkResult er=vkEnumeratePhysicalDevices(instance,&n,&phys);
    if((er!=VK_SUCCESS && er!=VK_INCOMPLETE)||!n)return 1;
    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties(phys,&props);
    api_version=props.apiVersion;
    printf("DEVICE name=%s\nAPI %u %u %u\nIDENTITY vendor=%u device=%u driver=%u header=%u\n",props.deviceName,VK_API_VERSION_MAJOR(api_version),VK_API_VERSION_MINOR(api_version),VK_API_VERSION_PATCH(api_version),props.vendorID,props.deviceID,props.driverVersion,VK_HEADER_VERSION);
    CHECK(vkEnumerateDeviceExtensionProperties(phys,NULL,&extension_count,NULL));
    extensions=calloc(extension_count,sizeof(*extensions));
    if(!extensions)return 1;
    CHECK(vkEnumerateDeviceExtensionProperties(phys,NULL,&extension_count,extensions));
    for(uint32_t i=0;i<extension_count;i++)printf("EXT %s %u\n",extensions[i].extensionName,extensions[i].specVersion);
    dump_registry_fields();
    dump_limits(&props.limits);
    VkPhysicalDeviceMemoryProperties mem;
    vkGetPhysicalDeviceMemoryProperties(phys,&mem);
    for(uint32_t i=0;i<mem.memoryHeapCount;i++)printf("HEAP %u %llu %u\n",i,(unsigned long long)mem.memoryHeaps[i].size,mem.memoryHeaps[i].flags);
    for(uint32_t i=0;i<mem.memoryTypeCount;i++)printf("MEMORY %u %u %u\n",i,mem.memoryTypes[i].heapIndex,mem.memoryTypes[i].propertyFlags);
    uint32_t nq=0;
    vkGetPhysicalDeviceQueueFamilyProperties(phys,&nq,NULL);
    VkQueueFamilyProperties *queues=calloc(nq,sizeof(*queues));
    if(!queues)return 1;
    vkGetPhysicalDeviceQueueFamilyProperties(phys,&nq,queues);
    for(uint32_t i=0;i<nq;i++)printf("QUEUE %u %u %u\n",i,queues[i].queueFlags,queues[i].queueCount);
    /* Core formats 1..184. Extension-numbered formats are outside this snapshot. */
    for(uint32_t i=1;i<=184;i++){
        VkFormatProperties fp;
        vkGetPhysicalDeviceFormatProperties(phys,(VkFormat)i,&fp);
        printf("FORMAT %u %u %u %u\n",i,fp.linearTilingFeatures,fp.optimalTilingFeatures,fp.bufferFeatures);
        VkImageFormatProperties ip;
        VkResult r=vkGetPhysicalDeviceImageFormatProperties(phys,(VkFormat)i,VK_IMAGE_TYPE_2D,VK_IMAGE_TILING_OPTIMAL,VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT,0,&ip);
        printf("IMAGEFORMAT %u %d %u\n",i,r,r==VK_SUCCESS?ip.sampleCounts:0);
    }
    if(has_extension("VK_EXT_transform_feedback")){
        VkPhysicalDeviceTransformFeedbackPropertiesEXT tf={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TRANSFORM_FEEDBACK_PROPERTIES_EXT};
        VkPhysicalDeviceProperties2 p={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,.pNext=&tf};
        vkGetPhysicalDeviceProperties2(phys,&p);
        printf("PROPERTY transformFeedback maxStreams=%u maxBuffers=%u maxBufferSize=%llu queries=%u draw=%u rasterizationStreamSelect=%u\n",tf.maxTransformFeedbackStreams,tf.maxTransformFeedbackBuffers,(unsigned long long)tf.maxTransformFeedbackBufferSize,tf.transformFeedbackQueries,tf.transformFeedbackDraw,tf.transformFeedbackRasterizationStreamSelect);
    }
    if(has_extension("VK_EXT_robustness2")){
        VkPhysicalDeviceRobustness2PropertiesEXT rb={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ROBUSTNESS_2_PROPERTIES_EXT};
        VkPhysicalDeviceProperties2 p={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,.pNext=&rb};
        vkGetPhysicalDeviceProperties2(phys,&p);
        printf("PROPERTY robustness2 storageAlignment=%llu uniformAlignment=%llu\n",(unsigned long long)rb.robustStorageBufferAccessSizeAlignment,(unsigned long long)rb.robustUniformBufferAccessSizeAlignment);
    }
    printf("capability_audit=COLLECTED execution_proven=0\n");
    free(queues);free(extensions);vkDestroyInstance(instance,NULL);dlclose(lib);
    return 0;
}
