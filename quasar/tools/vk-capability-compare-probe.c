/* SPDX-License-Identifier: MIT */
#include <dlfcn.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vulkan.h>

struct probe_hal_module;
struct probe_hal_methods { int (*open)(const struct probe_hal_module *, const char *, void **); };
struct probe_hal_module {
    uint32_t tag; uint16_t version, hal_version;
    const char *id, *name, *author; struct probe_hal_methods *methods; void *dso; uint64_t reserved[25];
};
struct probe_hal_device {
    uint32_t tag, version; struct probe_hal_module *module; uint64_t reserved[12];
    int (*close)(void *); PFN_vkEnumerateInstanceExtensionProperties enumerate;
    PFN_vkCreateInstance create; PFN_vkGetInstanceProcAddr get;
};

static int extension_order(const void *a, const void *b)
{
    return strcmp(((const VkExtensionProperties *)a)->extensionName,
                  ((const VkExtensionProperties *)b)->extensionName);
}

int main(int argc, char **argv)
{
    if (argc < 2 || argc > 3) return 2;
    const int loader = !strncmp(argv[1], "loader:", 7);
    const int hal = !strncmp(argv[1], "hal:", 4);
    void *library = dlopen(loader ? argv[1] + 7 : hal ? argv[1] + 4 : argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!library) { puts(dlerror()); return 1; }
    PFN_vkGetInstanceProcAddr get;
    if (hal) {
        struct probe_hal_module *module = dlsym(library, "HMI");
        struct probe_hal_device *device = NULL;
        if (!module || !module->methods || !module->methods->open ||
            module->methods->open(module, "vk0", (void **)&device) || !device || !device->get) return 1;
        get = device->get;
    } else {
        get = (PFN_vkGetInstanceProcAddr)dlsym(library, loader ? "vkGetInstanceProcAddr" : "vk_icdGetInstanceProcAddr");
    }
    if (!get) return 1;
    PFN_vkCreateInstance create = (PFN_vkCreateInstance)get(NULL, "vkCreateInstance");
    if (!create) return 1;
    const VkApplicationInfo app = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .apiVersion = VK_API_VERSION_1_4};
    const VkInstanceCreateInfo info = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pApplicationInfo = &app};
    VkInstance instance;
    if (create(&info, NULL, &instance) != VK_SUCCESS) return 1;
#define LOAD(name) PFN_##name name = (PFN_##name)get(instance, #name); if (!name) return 1
    LOAD(vkEnumeratePhysicalDevices);
    LOAD(vkGetPhysicalDeviceProperties2);
    LOAD(vkGetPhysicalDeviceFeatures2);
    LOAD(vkGetPhysicalDeviceFormatProperties2);
    LOAD(vkGetPhysicalDeviceQueueFamilyProperties);
    LOAD(vkEnumerateDeviceExtensionProperties);
    LOAD(vkDestroyInstance);
#undef LOAD
    uint32_t count = 1;
    VkPhysicalDevice physical;
    VkResult result = vkEnumeratePhysicalDevices(instance, &count, &physical);
    if (!count || (result != VK_SUCCESS && result != VK_INCOMPLETE)) return 1;
    VkPhysicalDeviceDriverProperties driver = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES};
    VkPhysicalDeviceProperties2 properties = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &driver};
    vkGetPhysicalDeviceProperties2(physical, &properties);
    printf("device=%s\napi_version=%u\ndriver_version=%u\ndriver_id=%u\ndriver_info=%s\n",
        properties.properties.deviceName, properties.properties.apiVersion,
        properties.properties.driverVersion, driver.driverID, driver.driverInfo);
    VkPhysicalDeviceVulkan14Features f14 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_4_FEATURES};
    VkPhysicalDeviceVulkan13Features f13 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, .pNext = &f14};
    VkPhysicalDeviceVulkan12Features f12 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, .pNext = &f13};
    VkPhysicalDeviceVulkan11Features f11 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES, .pNext = &f12};
    VkPhysicalDeviceFeatures2 features = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &f11};
    vkGetPhysicalDeviceFeatures2(physical, &features);
#define FEATURE(group, name) printf("feature=%s:%u\n", #name, group.name)
    FEATURE(features.features, textureCompressionBC);
    FEATURE(features.features, sparseBinding);
    FEATURE(features.features, shaderInt16);
    FEATURE(features.features, shaderFloat64);
    FEATURE(features.features, samplerAnisotropy);
    FEATURE(f11, protectedMemory);
    FEATURE(f12, descriptorIndexing);
    FEATURE(f12, bufferDeviceAddress);
    FEATURE(f12, timelineSemaphore);
    FEATURE(f12, shaderFloat16);
    FEATURE(f12, scalarBlockLayout);
    FEATURE(f12, samplerFilterMinmax);
    FEATURE(f13, dynamicRendering);
    FEATURE(f13, synchronization2);
    FEATURE(f13, maintenance4);
    FEATURE(f13, robustImageAccess);
    FEATURE(f13, subgroupSizeControl);
    FEATURE(f14, maintenance5);
    FEATURE(f14, maintenance6);
    FEATURE(f14, hostImageCopy);
    FEATURE(f14, pipelineRobustness);
    FEATURE(f14, pushDescriptor);
#undef FEATURE
    count = 0;
    if (vkEnumerateDeviceExtensionProperties(physical, NULL, &count, NULL) != VK_SUCCESS) return 1;
    VkExtensionProperties *extensions = calloc(count, sizeof(*extensions));
    if (!extensions) return 1;
    if (vkEnumerateDeviceExtensionProperties(physical, NULL, &count, extensions) != VK_SUCCESS) return 1;
    qsort(extensions, count, sizeof(*extensions), extension_order);
    for (uint32_t i = 0; i < count; ++i)
        printf("extension=%s:%u\n", extensions[i].extensionName, extensions[i].specVersion);
    free(extensions);
    VkQueueFamilyProperties queues[32];
    count = 32;
    vkGetPhysicalDeviceQueueFamilyProperties(physical, &count, queues);
    if (count > 32) return 1;
    for (uint32_t i = 0; i < count; ++i)
        printf("queue=%u:%u:%u\n", i, queues[i].queueFlags, queues[i].queueCount);
    const VkFormat formats[] = {VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R16G16B16A16_SFLOAT,
        VK_FORMAT_D32_SFLOAT, VK_FORMAT_BC1_RGB_UNORM_BLOCK, VK_FORMAT_BC1_RGB_SRGB_BLOCK,
        VK_FORMAT_BC1_RGBA_UNORM_BLOCK, VK_FORMAT_BC1_RGBA_SRGB_BLOCK,
        VK_FORMAT_BC2_UNORM_BLOCK, VK_FORMAT_BC2_SRGB_BLOCK, VK_FORMAT_BC3_UNORM_BLOCK,
        VK_FORMAT_BC3_SRGB_BLOCK, VK_FORMAT_BC4_UNORM_BLOCK, VK_FORMAT_BC4_SNORM_BLOCK,
        VK_FORMAT_BC5_UNORM_BLOCK, VK_FORMAT_BC5_SNORM_BLOCK, VK_FORMAT_BC6H_UFLOAT_BLOCK,
        VK_FORMAT_BC6H_SFLOAT_BLOCK, VK_FORMAT_BC7_UNORM_BLOCK, VK_FORMAT_BC7_SRGB_BLOCK,
        VK_FORMAT_ETC2_R8G8B8_UNORM_BLOCK, VK_FORMAT_EAC_R11_UNORM_BLOCK,
        VK_FORMAT_ASTC_4x4_UNORM_BLOCK};
    for (unsigned i = 0; i < sizeof(formats) / sizeof(formats[0]); ++i) {
        VkFormatProperties3 p3 = {.sType = VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_3};
        VkFormatProperties2 p2 = {.sType = VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_2, .pNext = &p3};
        vkGetPhysicalDeviceFormatProperties2(physical, formats[i], &p2);
        printf("format=%u:%" PRIu64 ":%" PRIu64 ":%" PRIu64 "\n", formats[i],
            p3.optimalTilingFeatures, p3.linearTilingFeatures, p3.bufferFeatures);
    }
    vkDestroyInstance(instance, NULL);
    dlclose(library);
    puts("capability_query=PASS gpu=none");
    return 0;
}
