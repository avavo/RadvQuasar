#define VK_NO_PROTOTYPES
#include <vulkan/vulkan_core.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(call) do { VkResult result = (call); if (result != VK_SUCCESS) { \
   printf("FAIL %s result=%d\n", #call, result); return 1; } } while (0)
#define INSTANCE(name) PFN_##name name = (PFN_##name)get_instance(instance, #name)
#define DEVICE(name) PFN_##name name = (PFN_##name)get_device(device, #name)

int main(int argc, char **argv)
{
   if (argc != 2)
      return 2;
   void *library = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
   if (!library) { puts(dlerror()); return 1; }
   PFN_vkGetInstanceProcAddr get_instance = dlsym(library, "vkGetInstanceProcAddr");
   if (!get_instance)
      get_instance = dlsym(library, "vk_icdGetInstanceProcAddr");
   if (!get_instance)
      return 1;
   PFN_vkCreateInstance create = (PFN_vkCreateInstance)get_instance(VK_NULL_HANDLE, "vkCreateInstance");
   VkApplicationInfo app = {.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO, .pApplicationName="Quasar timing probe", .apiVersion=VK_API_VERSION_1_3};
   VkInstanceCreateInfo instance_info = {.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo=&app};
   VkInstance instance;
   CHECK(create(&instance_info, NULL, &instance));
   INSTANCE(vkEnumeratePhysicalDevices);
   INSTANCE(vkGetPhysicalDeviceQueueFamilyProperties);
   INSTANCE(vkGetPhysicalDeviceProperties);
   INSTANCE(vkCreateDevice);
   INSTANCE(vkDestroyInstance);
   PFN_vkGetDeviceProcAddr get_device = (PFN_vkGetDeviceProcAddr)get_instance(instance, "vkGetDeviceProcAddr");
   uint32_t count=1;
   VkPhysicalDevice physical;
   CHECK(vkEnumeratePhysicalDevices(instance, &count, &physical));
   VkPhysicalDeviceProperties properties;
   vkGetPhysicalDeviceProperties(physical, &properties);
   printf("device=%s period_ns=%.9g\n", properties.deviceName, properties.limits.timestampPeriod);
   count=0;
   vkGetPhysicalDeviceQueueFamilyProperties(physical, &count, NULL);
   VkQueueFamilyProperties *families=calloc(count, sizeof(*families));
   if (!families)
      return 1;
   vkGetPhysicalDeviceQueueFamilyProperties(physical, &count, families);
   uint32_t family=0;
   while (family<count && (!(families[family].queueFlags & VK_QUEUE_GRAPHICS_BIT) || !families[family].timestampValidBits))
      ++family;
   free(families);
   if (family==count)
      return 1;
   float priority=1;
   VkDeviceQueueCreateInfo queue_info={.sType=VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueFamilyIndex=family, .queueCount=1, .pQueuePriorities=&priority};
   VkPhysicalDeviceVulkan13Features features={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, .synchronization2=VK_TRUE};
   VkDeviceCreateInfo device_info={.sType=VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .pNext=&features, .queueCreateInfoCount=1, .pQueueCreateInfos=&queue_info};
   VkDevice device;
   CHECK(vkCreateDevice(physical, &device_info, NULL, &device));
   DEVICE(vkGetDeviceQueue);
   DEVICE(vkQueueSubmit2);
   DEVICE(vkDeviceWaitIdle);
   DEVICE(vkDestroyDevice);
   VkQueue queue;
   vkGetDeviceQueue(device, family, 0, &queue);
   VkSubmitInfo2 submit={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO_2};
   for (unsigned i=0;i<3;++i)
      CHECK(vkQueueSubmit2(queue, 1, &submit, VK_NULL_HANDLE));
   CHECK(vkDeviceWaitIdle(device));
   vkDestroyDevice(device, NULL);
   vkDestroyInstance(instance, NULL);
   puts("WRAPPER_GPU_TIMING_PROBE=PASS");
   return 0;
}
