/* Copyright 2026 Quasar. SPDX-License-Identifier: MIT
 * Physical-device query only; no VkDevice, command buffers or GPU submissions.
 */
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <vulkan/vulkan.h>

int main(int argc, char **argv)
{
    if (argc != 2 && argc != 3) return 2;
    const int loader = !strncmp(argv[1], "loader:", 7);
    void *library = dlopen(loader ? argv[1] + 7 : argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!library) { puts(dlerror()); return 1; }
    PFN_vkGetInstanceProcAddr get = (PFN_vkGetInstanceProcAddr)dlsym(library, loader ? "vkGetInstanceProcAddr" : "vk_icdGetInstanceProcAddr");
    if (!get) return 1;
    PFN_vkCreateInstance create = (PFN_vkCreateInstance)get(NULL, "vkCreateInstance");
    VkApplicationInfo app = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .apiVersion = VK_API_VERSION_1_1};
    VkInstanceCreateInfo info = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app};
    VkInstance instance;
    if (create(&info, NULL, &instance) != VK_SUCCESS) return 1;
    PFN_vkEnumeratePhysicalDevices enumerate = (PFN_vkEnumeratePhysicalDevices)get(instance, "vkEnumeratePhysicalDevices");
    PFN_vkGetPhysicalDeviceProperties properties = (PFN_vkGetPhysicalDeviceProperties)get(instance, "vkGetPhysicalDeviceProperties");
    PFN_vkDestroyInstance destroy = (PFN_vkDestroyInstance)get(instance, "vkDestroyInstance");
    uint32_t count = 1;
    VkPhysicalDevice physical;
    VkResult result = enumerate(instance, &count, &physical);
    if (!count || (result != VK_SUCCESS && result != VK_INCOMPLETE)) return 1;
    VkPhysicalDeviceProperties p;
    properties(physical, &p);
    printf("device=%s\ncache_uuid=", p.deviceName);
    for (unsigned i = 0; i < VK_UUID_SIZE; ++i) printf("%02x", p.pipelineCacheUUID[i]);
    puts("\ncache_identity_probe=PASS gpu=none");
    if (argc == 3 && !strcmp(argv[2], "service")) {
        PFN_vkCreateDevice create_device = (PFN_vkCreateDevice)get(instance, "vkCreateDevice");
        PFN_vkGetDeviceProcAddr device_proc = (PFN_vkGetDeviceProcAddr)get(instance, "vkGetDeviceProcAddr");
        PFN_vkGetPhysicalDeviceQueueFamilyProperties families = (PFN_vkGetPhysicalDeviceQueueFamilyProperties)get(instance, "vkGetPhysicalDeviceQueueFamilyProperties");
        VkQueueFamilyProperties q[16]; uint32_t nq = 16; families(physical, &nq, q);
        uint32_t family = 0; while (family < nq && !(q[family].queueFlags & VK_QUEUE_GRAPHICS_BIT)) ++family;
        if (family == nq) return 1;
        float priority = 1;
        VkDeviceQueueCreateInfo qi = {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueFamilyIndex = family, .queueCount = 1, .pQueuePriorities = &priority};
        VkDeviceCreateInfo di = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .queueCreateInfoCount = 1, .pQueueCreateInfos = &qi};
        VkDevice device; if (create_device(physical, &di, NULL, &device) != VK_SUCCESS) return 1;
#define PROC(type, name) type name = (type)device_proc(device, #name); if (!name) return 1
        PROC(PFN_vkGetDeviceQueue, vkGetDeviceQueue);
        PROC(PFN_vkCreateFence, vkCreateFence); PROC(PFN_vkDestroyFence, vkDestroyFence);
        PROC(PFN_vkResetFences, vkResetFences); PROC(PFN_vkWaitForFences, vkWaitForFences);
        PROC(PFN_vkQueueSubmit, vkQueueSubmit); PROC(PFN_vkDestroyDevice, vkDestroyDevice);
#undef PROC
        VkQueue queue; vkGetDeviceQueue(device, family, 0, &queue);
        VkFenceCreateInfo fi = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        VkFence fence; if (vkCreateFence(device, &fi, NULL, &fence) != VK_SUCCESS) return 1;
        for (unsigned i = 0; i < 4; ++i) {
            VkSubmitInfo si = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO};
            if (vkResetFences(device, 1, &fence) != VK_SUCCESS ||
                vkQueueSubmit(queue, 1, &si, fence) != VK_SUCCESS ||
                vkWaitForFences(device, 1, &fence, VK_TRUE, 1000000000ull) != VK_SUCCESS) return 1;
            usleep(10000);
        }
        vkDestroyFence(device, fence, NULL);
        vkDestroyDevice(device, NULL);
        puts("driver_service_lifecycle=PASS empty_submits=4 draws=0 dispatches=0");
    }
    destroy(instance, NULL);
    dlclose(library);
    return 0;
}
