/* SPDX-License-Identifier: MIT */
#define WIN32_LEAN_AND_MEAN
#define VK_NO_PROTOTYPES
#include <windows.h>
#include <vulkan/vulkan.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void inspect(FILE *log, PFN_vkGetInstanceProcAddr gipa, uint32_t version)
{
    PFN_vkCreateInstance create = (PFN_vkCreateInstance)gipa(VK_NULL_HANDLE, "vkCreateInstance");
    VkApplicationInfo app = {.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO, .pApplicationName="Quasar caps", .apiVersion=version};
    VkInstanceCreateInfo ci = {.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo=&app};
    VkInstance instance = VK_NULL_HANDLE;
    VkResult result = create(&ci,NULL,&instance);
    fprintf(log,"instance api=%u.%u result=%d\n",VK_VERSION_MAJOR(version),VK_VERSION_MINOR(version),result);
    if (result != VK_SUCCESS) return;
    PFN_vkEnumeratePhysicalDevices enumerate = (PFN_vkEnumeratePhysicalDevices)gipa(instance,"vkEnumeratePhysicalDevices");
    PFN_vkEnumerateDeviceExtensionProperties extensions = (PFN_vkEnumerateDeviceExtensionProperties)gipa(instance,"vkEnumerateDeviceExtensionProperties");
    PFN_vkGetPhysicalDeviceFeatures2 features = (PFN_vkGetPhysicalDeviceFeatures2)gipa(instance,"vkGetPhysicalDeviceFeatures2");
    PFN_vkGetPhysicalDeviceProperties2 properties = (PFN_vkGetPhysicalDeviceProperties2)gipa(instance,"vkGetPhysicalDeviceProperties2");
    PFN_vkDestroyInstance destroy = (PFN_vkDestroyInstance)gipa(instance,"vkDestroyInstance");
    uint32_t count=0;
    result=enumerate(instance,&count,NULL);
    VkPhysicalDevice *devices=calloc(count,sizeof(*devices));
    if (!devices || result != VK_SUCCESS) { free(devices); destroy(instance,NULL); return; }
    enumerate(instance,&count,devices);
    for (uint32_t i=0;i<count;i++) {
        VkPhysicalDeviceSubgroupProperties subgroup={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_PROPERTIES};
        VkPhysicalDeviceProperties2 p={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,.pNext=&subgroup};
        properties(devices[i],&p);
        fprintf(log,"device=%s api=%u.%u subgroup=%u stages=%x ops=%x quad=%u\n",p.properties.deviceName,
                VK_VERSION_MAJOR(p.properties.apiVersion),VK_VERSION_MINOR(p.properties.apiVersion),subgroup.subgroupSize,
                subgroup.supportedStages,subgroup.supportedOperations,subgroup.quadOperationsInAllStages);
        uint32_t n=0;
        extensions(devices[i],NULL,&n,NULL);
        VkExtensionProperties *ext=calloc(n,sizeof(*ext));
        if (ext) {
            extensions(devices[i],NULL,&n,ext);
            for (uint32_t j=0;j<n;j++)
                if (strstr(ext[j].extensionName,"layout") || strstr(ext[j].extensionName,"subgroup") ||
                    strstr(ext[j].extensionName,"float_controls") || strstr(ext[j].extensionName,"spirv_1_4"))
                    fprintf(log,"extension=%s version=%u\n",ext[j].extensionName,ext[j].specVersion);
            free(ext);
        }
        VkPhysicalDeviceUniformBufferStandardLayoutFeatures standard={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_UNIFORM_BUFFER_STANDARD_LAYOUT_FEATURES};
        VkPhysicalDeviceScalarBlockLayoutFeatures scalar={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SCALAR_BLOCK_LAYOUT_FEATURES,.pNext=&standard};
        VkPhysicalDeviceFeatures2 f={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,.pNext=&scalar};
        features(devices[i],&f);
        fprintf(log,"individual scalar=%u standard=%u int64=%u\n",scalar.scalarBlockLayout,standard.uniformBufferStandardLayout,f.features.shaderInt64);
        if (version >= VK_API_VERSION_1_2) {
            VkPhysicalDeviceVulkan12Features v12={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES};
            f.pNext=&v12;
            features(devices[i],&f);
            fprintf(log,"aggregate scalar=%u standard=%u float16=%u int8=%u\n",v12.scalarBlockLayout,v12.uniformBufferStandardLayout,v12.shaderFloat16,v12.shaderInt8);
            VkPhysicalDeviceVulkan11Properties v11={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_PROPERTIES};
            p.pNext=&v11;
            properties(devices[i],&p);
            fprintf(log,"aggregate subgroup=%u stages=%x ops=%x quad=%u\n",v11.subgroupSize,v11.subgroupSupportedStages,v11.subgroupSupportedOperations,v11.subgroupQuadOperationsInAllStages);
        }
    }
    free(devices);
    destroy(instance,NULL);
}

int main(void)
{
    char path[MAX_PATH]={0};
    GetEnvironmentVariableA("QUASAR_VK_CAP_LOG",path,sizeof(path));
    FILE *log=fopen(path[0]?path:"D:\\quasar-wine-vk-caps.txt","w");
    if (!log) return 2;
    HMODULE dll=LoadLibraryA("vulkan-1.dll");
    union {FARPROC symbol; PFN_vkGetInstanceProcAddr gipa;} entry;
    entry.symbol=dll?GetProcAddress(dll,"vkGetInstanceProcAddr"):NULL;
    if (!entry.symbol) {fprintf(log,"load_error=%lu\n",(unsigned long)GetLastError());fclose(log);return 3;}
    inspect(log,entry.gipa,VK_API_VERSION_1_1);
    inspect(log,entry.gipa,VK_API_VERSION_1_3);
    fprintf(log,"probe=COMPLETE\n");
    fclose(log);
    return 0;
}
