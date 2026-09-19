/* Feasibility gate for the RADV -> Quasar bridge: does a RADV ICD initialise
 * at all on the SM-S926B?
 *
 * This is a diagnostic, not a result. It claims nothing about Quasar and runs
 * no shader. It answers one question that decides whether the rest of the
 * integration is reachable: on an unrooted device, loading the ICD directly
 * with dlopen (the Android loader would need it installed in /vendor), can
 * RADV create an instance, see the Xclipse 940 and create a compute device?
 *
 * Everything it prints is observed, and every failure is reported with the
 * VkResult rather than swallowed.
 */
#define VK_NO_PROTOTYPES
#include <dlfcn.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vulkan.h>

static const char *res_name(VkResult r)
{
    switch (r) {
    case VK_SUCCESS: return "VK_SUCCESS";
    case VK_INCOMPLETE: return "VK_INCOMPLETE";
    case VK_ERROR_OUT_OF_HOST_MEMORY: return "OUT_OF_HOST_MEMORY";
    case VK_ERROR_OUT_OF_DEVICE_MEMORY: return "OUT_OF_DEVICE_MEMORY";
    case VK_ERROR_INITIALIZATION_FAILED: return "INITIALIZATION_FAILED";
    case VK_ERROR_DEVICE_LOST: return "DEVICE_LOST";
    case VK_ERROR_LAYER_NOT_PRESENT: return "LAYER_NOT_PRESENT";
    case VK_ERROR_EXTENSION_NOT_PRESENT: return "EXTENSION_NOT_PRESENT";
    case VK_ERROR_FEATURE_NOT_PRESENT: return "FEATURE_NOT_PRESENT";
    case VK_ERROR_INCOMPATIBLE_DRIVER: return "INCOMPATIBLE_DRIVER";
    default: return "OTHER";
    }
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc != 2) { printf("usage: radv-icd-probe <path-to-libvulkan_radeon.so>\n"); return 2; }

    dlerror();
    void *lib = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!lib) { printf("icd_dlopen=FAIL error=%s\n", dlerror()); return 1; }
    printf("icd_dlopen=PASS path=%s\n", argv[1]);

    PFN_vkGetInstanceProcAddr gipa =
        (PFN_vkGetInstanceProcAddr)dlsym(lib, "vk_icdGetInstanceProcAddr");
    PFN_vkVoidFunction negotiate = (PFN_vkVoidFunction)dlsym(
        lib, "vk_icdNegotiateLoaderICDInterfaceVersion");
    printf("icd_symbols gipa=%d negotiate=%d\n", gipa != NULL, negotiate != NULL);
    if (!gipa) { printf("icd_entry=FAIL\n"); return 1; }
    if (negotiate) {
        uint32_t version = 5;
        VkResult r = ((VkResult(*)(uint32_t *))negotiate)(&version);
        printf("icd_negotiate result=%s version=%u\n", res_name(r), version);
    }

#define LOAD(inst, name) ((PFN_##name)gipa((inst), #name))
    PFN_vkCreateInstance p_create = LOAD(NULL, vkCreateInstance);
    PFN_vkEnumerateInstanceVersion p_ver = LOAD(NULL, vkEnumerateInstanceVersion);
    if (p_ver) {
        uint32_t v = 0;
        if (p_ver(&v) == VK_SUCCESS)
            printf("instance_version=%u.%u.%u\n", VK_VERSION_MAJOR(v), VK_VERSION_MINOR(v),
                   VK_VERSION_PATCH(v));
    }
    if (!p_create) { printf("vkCreateInstance=MISSING\n"); return 1; }

    VkApplicationInfo app = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
                             .pApplicationName = "quasar-radv-probe",
                             .apiVersion = VK_API_VERSION_1_1};
    VkInstanceCreateInfo ici = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
                                .pApplicationInfo = &app};
    VkInstance instance = VK_NULL_HANDLE;
    VkResult r = p_create(&ici, NULL, &instance);
    printf("vkCreateInstance result=%s\n", res_name(r));
    if (r != VK_SUCCESS) return 1;

    PFN_vkEnumeratePhysicalDevices p_enum = LOAD(instance, vkEnumeratePhysicalDevices);
    PFN_vkGetPhysicalDeviceProperties p_props = LOAD(instance, vkGetPhysicalDeviceProperties);
    PFN_vkGetPhysicalDeviceQueueFamilyProperties p_qf =
        LOAD(instance, vkGetPhysicalDeviceQueueFamilyProperties);
    PFN_vkGetPhysicalDeviceMemoryProperties p_mem =
        LOAD(instance, vkGetPhysicalDeviceMemoryProperties);
    PFN_vkCreateDevice p_dev = LOAD(instance, vkCreateDevice);
    if (!p_enum || !p_props || !p_qf || !p_dev) { printf("instance_fn=MISSING\n"); return 1; }

    uint32_t count = 0;
    r = p_enum(instance, &count, NULL);
    printf("vkEnumeratePhysicalDevices result=%s count=%u\n", res_name(r), count);
    if (r != VK_SUCCESS || !count) { printf("physical_device=NONE\n"); return 1; }

    VkPhysicalDevice devices[8];
    if (count > 8) count = 8;
    r = p_enum(instance, &count, devices);
    if (r != VK_SUCCESS && r != VK_INCOMPLETE) return 1;

    for (uint32_t i = 0; i < count; i++) {
        VkPhysicalDeviceProperties props;
        p_props(devices[i], &props);
        printf("device[%u] name=\"%s\" type=%u api=%u.%u.%u driver=0x%x vendor=0x%04x"
               " device_id=0x%04x\n",
               i, props.deviceName, props.deviceType, VK_VERSION_MAJOR(props.apiVersion),
               VK_VERSION_MINOR(props.apiVersion), VK_VERSION_PATCH(props.apiVersion),
               props.driverVersion, props.vendorID, props.deviceID);

        uint32_t families = 0;
        p_qf(devices[i], &families, NULL);
        VkQueueFamilyProperties qfp[8];
        if (families > 8) families = 8;
        p_qf(devices[i], &families, qfp);
        int compute = -1;
        for (uint32_t f = 0; f < families; f++) {
            printf("  queue_family[%u] flags=0x%x count=%u\n", f, qfp[f].queueFlags,
                   qfp[f].queueCount);
            if (compute < 0 && (qfp[f].queueFlags & VK_QUEUE_COMPUTE_BIT)) compute = (int)f;
        }
        printf("  compute_family=%d\n", compute);

        if (p_mem) {
            VkPhysicalDeviceMemoryProperties mp;
            p_mem(devices[i], &mp);
            printf("  memory_types=%u heaps=%u\n", mp.memoryTypeCount, mp.memoryHeapCount);
            for (uint32_t h = 0; h < mp.memoryHeapCount && h < 4; h++)
                printf("  heap[%u] size=%llu flags=0x%x\n", h,
                       (unsigned long long)mp.memoryHeaps[h].size, mp.memoryHeaps[h].flags);
        }
        if (compute < 0) { printf("  device_create=SKIPPED reason=no_compute_queue\n"); continue; }

        const float priority = 1.0f;
        VkDeviceQueueCreateInfo dqci = {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
                                        .queueFamilyIndex = (uint32_t)compute,
                                        .queueCount = 1, .pQueuePriorities = &priority};
        VkDeviceCreateInfo dci = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
                                  .queueCreateInfoCount = 1, .pQueueCreateInfos = &dqci};
        VkDevice device = VK_NULL_HANDLE;
        r = p_dev(devices[i], &dci, NULL, &device);
        printf("  vkCreateDevice result=%s\n", res_name(r));
        if (r == VK_SUCCESS) {
            PFN_vkDestroyDevice p_destroy = (PFN_vkDestroyDevice)gipa(instance, "vkDestroyDevice");
            printf("  compute_device=READY\n");
            if (p_destroy) p_destroy(device, NULL);
        }
    }

    PFN_vkDestroyInstance p_di = LOAD(instance, vkDestroyInstance);
    if (p_di) p_di(instance, NULL);
    printf("radv_icd_probe=DONE\n");
    return 0;
}
