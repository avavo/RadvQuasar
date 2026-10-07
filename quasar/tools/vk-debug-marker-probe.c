#define VK_NO_PROTOTYPES
#include <dlfcn.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vulkan.h>

#define REQUIRE(condition) do { if (!(condition)) { fprintf(stderr, "FAIL line=%d check=%s\n", __LINE__, #condition); return 1; } } while (0)
#define CALL(expression) do { VkResult result = (expression); if (result != VK_SUCCESS) { fprintf(stderr, "FAIL line=%d result=%d call=%s\n", __LINE__, result, #expression); return 1; } } while (0)
#define INSTANCE_PROC(name) PFN_##name name = (PFN_##name)gipa(instance, #name); REQUIRE(name)
#define DEVICE_PROC(name) PFN_##name name = (PFN_##name)gdpa(device, #name); REQUIRE(name)

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc != 3 || (strcmp(argv[2], "present") && strcmp(argv[2], "absent"))) return 2;
    const bool expected = !strcmp(argv[2], "present");
    const bool loader = !strcmp(argv[1], "system");
    void *library = dlopen(loader ? "libvulkan.so" : argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!library) { fprintf(stderr, "FAIL dlopen=%s\n", dlerror()); return 1; }
    PFN_vkGetInstanceProcAddr gipa = (PFN_vkGetInstanceProcAddr)dlsym(library,
        loader ? "vkGetInstanceProcAddr" : "vk_icdGetInstanceProcAddr");
    REQUIRE(gipa);
    VkInstance instance = VK_NULL_HANDLE;
    INSTANCE_PROC(vkCreateInstance);
    INSTANCE_PROC(vkEnumerateInstanceExtensionProperties);
    uint32_t instance_count = 0;
    CALL(vkEnumerateInstanceExtensionProperties(NULL, &instance_count, NULL));
    REQUIRE(instance_count > 0 && instance_count < 512);
    VkExtensionProperties *instance_extensions = calloc(instance_count, sizeof(*instance_extensions));
    REQUIRE(instance_extensions);
    CALL(vkEnumerateInstanceExtensionProperties(NULL, &instance_count, instance_extensions));
    bool report_present = false;
    for (uint32_t i = 0; i < instance_count; i++)
        report_present |= !strcmp(instance_extensions[i].extensionName, VK_EXT_DEBUG_REPORT_EXTENSION_NAME);
    free(instance_extensions);
    REQUIRE(report_present);
    const char *instance_names[] = {VK_EXT_DEBUG_REPORT_EXTENSION_NAME};
    VkApplicationInfo application = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "quasar-debug-marker-contract", .apiVersion = VK_API_VERSION_1_1};
    VkInstanceCreateInfo create_instance = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pApplicationInfo = &application, .enabledExtensionCount = 1, .ppEnabledExtensionNames = instance_names};
    CALL(vkCreateInstance(&create_instance, NULL, &instance));
    INSTANCE_PROC(vkDestroyInstance);
    INSTANCE_PROC(vkEnumeratePhysicalDevices);
    INSTANCE_PROC(vkGetPhysicalDeviceProperties);
    INSTANCE_PROC(vkEnumerateDeviceExtensionProperties);
    INSTANCE_PROC(vkGetPhysicalDeviceQueueFamilyProperties);
    INSTANCE_PROC(vkCreateDevice);
    INSTANCE_PROC(vkGetDeviceProcAddr);
    PFN_vkGetDeviceProcAddr gdpa = vkGetDeviceProcAddr;
    uint32_t physical_count = 1;
    VkPhysicalDevice physical = VK_NULL_HANDLE;
    CALL(vkEnumeratePhysicalDevices(instance, &physical_count, &physical));
    REQUIRE(physical_count == 1);
    VkPhysicalDeviceProperties properties;
    vkGetPhysicalDeviceProperties(physical, &properties);
    printf("device=%s api=%u.%u.%u\n", properties.deviceName,
        VK_API_VERSION_MAJOR(properties.apiVersion), VK_API_VERSION_MINOR(properties.apiVersion),
        VK_API_VERSION_PATCH(properties.apiVersion));
    uint32_t extension_count = 0;
    CALL(vkEnumerateDeviceExtensionProperties(physical, NULL, &extension_count, NULL));
    REQUIRE(extension_count > 0 && extension_count < 512);
    VkExtensionProperties *extensions = calloc(extension_count, sizeof(*extensions));
    REQUIRE(extensions);
    CALL(vkEnumerateDeviceExtensionProperties(physical, NULL, &extension_count, extensions));
    unsigned marker_count = 0;
    for (uint32_t i = 0; i < extension_count; i++)
        if (!strcmp(extensions[i].extensionName, VK_EXT_DEBUG_MARKER_EXTENSION_NAME)) {
            marker_count++;
            REQUIRE(extensions[i].specVersion == VK_EXT_DEBUG_MARKER_SPEC_VERSION);
        }
    free(extensions);
    REQUIRE(marker_count == (unsigned)expected);
    uint32_t queue_count = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(physical, &queue_count, NULL);
    REQUIRE(queue_count > 0 && queue_count < 64);
    VkQueueFamilyProperties *queues = calloc(queue_count, sizeof(*queues));
    REQUIRE(queues);
    vkGetPhysicalDeviceQueueFamilyProperties(physical, &queue_count, queues);
    uint32_t family = UINT32_MAX;
    for (uint32_t i = 0; i < queue_count; i++)
        if ((queues[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) && queues[i].queueCount) { family = i; break; }
    free(queues);
    REQUIRE(family != UINT32_MAX);
    const float priority = 1.0f;
    VkDeviceQueueCreateInfo queue_info = {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex = family, .queueCount = 1, .pQueuePriorities = &priority};
    const char *device_names[] = {VK_EXT_DEBUG_MARKER_EXTENSION_NAME};
    VkDeviceCreateInfo create_device = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .queueCreateInfoCount = 1, .pQueueCreateInfos = &queue_info,
        .enabledExtensionCount = 1, .ppEnabledExtensionNames = device_names};
    VkDevice device = VK_NULL_HANDLE;
    VkResult creation = vkCreateDevice(physical, &create_device, NULL, &device);
    if (!expected) {
        REQUIRE(creation == VK_ERROR_EXTENSION_NOT_PRESENT);
        vkDestroyInstance(instance, NULL);
        dlclose(library);
        puts("debug_marker_contract=PASS advertisement=0 create_device=EXTENSION_NOT_PRESENT gpu_submits=0");
        return 0;
    }
    REQUIRE(creation == VK_SUCCESS);
    DEVICE_PROC(vkDestroyDevice);
    DEVICE_PROC(vkCreateBuffer);
    DEVICE_PROC(vkDestroyBuffer);
    DEVICE_PROC(vkCreateCommandPool);
    DEVICE_PROC(vkDestroyCommandPool);
    DEVICE_PROC(vkAllocateCommandBuffers);
    DEVICE_PROC(vkBeginCommandBuffer);
    DEVICE_PROC(vkEndCommandBuffer);
    DEVICE_PROC(vkResetCommandPool);
    DEVICE_PROC(vkDebugMarkerSetObjectNameEXT);
    DEVICE_PROC(vkDebugMarkerSetObjectTagEXT);
    DEVICE_PROC(vkCmdDebugMarkerBeginEXT);
    DEVICE_PROC(vkCmdDebugMarkerEndEXT);
    DEVICE_PROC(vkCmdDebugMarkerInsertEXT);
    VkBufferCreateInfo buffer_info = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = 64, .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT, .sharingMode = VK_SHARING_MODE_EXCLUSIVE};
    VkBuffer buffer = VK_NULL_HANDLE;
    CALL(vkCreateBuffer(device, &buffer_info, NULL, &buffer));
    VkCommandPoolCreateInfo pool_info = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, .queueFamilyIndex = family};
    VkCommandPool pool = VK_NULL_HANDLE;
    CALL(vkCreateCommandPool(device, &pool_info, NULL, &pool));
    unsigned recordings = 0, names = 0, tags = 0;
    for (unsigned cycle = 0; cycle < 32; cycle++) {
        char name[96];
        snprintf(name, sizeof(name), "quasar-marker-buffer-%u", cycle);
        VkDebugMarkerObjectNameInfoEXT object_name = {.sType = VK_STRUCTURE_TYPE_DEBUG_MARKER_OBJECT_NAME_INFO_EXT,
            .objectType = VK_DEBUG_REPORT_OBJECT_TYPE_BUFFER_EXT,
            .object = (uint64_t)(uintptr_t)buffer, .pObjectName = name};
        CALL(vkDebugMarkerSetObjectNameEXT(device, &object_name));
        names++;
        memset(name, 'x', strlen(name));
        const uint32_t payload[] = {cycle, 0x12345678, 0xabcdef01, 0x55555555};
        VkDebugMarkerObjectTagInfoEXT tag = {.sType = VK_STRUCTURE_TYPE_DEBUG_MARKER_OBJECT_TAG_INFO_EXT,
            .objectType = VK_DEBUG_REPORT_OBJECT_TYPE_BUFFER_EXT,
            .object = (uint64_t)(uintptr_t)buffer, .tagName = 42,
            .tagSize = sizeof(payload), .pTag = payload};
        CALL(vkDebugMarkerSetObjectTagEXT(device, &tag));
        tags++;
        for (unsigned level = 0; level < 2; level++) {
            VkCommandBufferAllocateInfo allocation = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
                .commandPool = pool, .level = level ? VK_COMMAND_BUFFER_LEVEL_SECONDARY : VK_COMMAND_BUFFER_LEVEL_PRIMARY,
                .commandBufferCount = 1};
            VkCommandBuffer command_buffer = VK_NULL_HANDLE;
            CALL(vkAllocateCommandBuffers(device, &allocation, &command_buffer));
            VkCommandBufferInheritanceInfo inheritance = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_INHERITANCE_INFO};
            VkCommandBufferBeginInfo begin = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
                .pInheritanceInfo = level ? &inheritance : NULL};
            CALL(vkBeginCommandBuffer(command_buffer, &begin));
            VkDebugMarkerMarkerInfoEXT marker = {.sType = VK_STRUCTURE_TYPE_DEBUG_MARKER_MARKER_INFO_EXT,
                .pMarkerName = "outer", .color = {1.0f, 0.25f, 0.5f, 1.0f}};
            vkCmdDebugMarkerBeginEXT(command_buffer, &marker);
            marker.pMarkerName = "inner";
            vkCmdDebugMarkerBeginEXT(command_buffer, &marker);
            marker.pMarkerName = "point";
            vkCmdDebugMarkerInsertEXT(command_buffer, &marker);
            vkCmdDebugMarkerEndEXT(command_buffer);
            vkCmdDebugMarkerEndEXT(command_buffer);
            CALL(vkEndCommandBuffer(command_buffer));
            recordings++;
        }
        CALL(vkResetCommandPool(device, pool, 0));
    }
    vkDestroyCommandPool(device, pool, NULL);
    vkDestroyBuffer(device, buffer, NULL);
    vkDestroyDevice(device, NULL);
    vkDestroyInstance(instance, NULL);
    dlclose(library);
    printf("debug_marker_contract=PASS advertisement=1 names=%u tags=%u primary_secondary_recordings=%u gpu_submits=0\n", names, tags, recordings);
    return 0;
}
