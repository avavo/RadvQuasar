#define VK_NO_PROTOTYPES
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vulkan.h>

static int compare_extensions(const void *a, const void *b)
{
    return strcmp(((const VkExtensionProperties *)a)->extensionName,
                  ((const VkExtensionProperties *)b)->extensionName);
}

int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    const int loader = !strcmp(argv[1], "system") || !strncmp(argv[1], "loader:", 7);
    const char *path = !strcmp(argv[1], "system") ? "libvulkan.so" :
                       loader ? argv[1] + 7 : argv[1];
    void *lib = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!lib) { fprintf(stderr, "%s\n", dlerror()); return 1; }
    PFN_vkGetInstanceProcAddr gipa = (PFN_vkGetInstanceProcAddr)dlsym(lib,
        loader ? "vkGetInstanceProcAddr" : "vk_icdGetInstanceProcAddr");
    if (!gipa) return 1;
    PFN_vkEnumerateInstanceVersion ver = (PFN_vkEnumerateInstanceVersion)gipa(NULL, "vkEnumerateInstanceVersion");
    uint32_t instance_version = VK_API_VERSION_1_0;
    if (ver && ver(&instance_version) != VK_SUCCESS) return 1;
    printf("INSTANCE api=%u.%u.%u\n", VK_API_VERSION_MAJOR(instance_version),
           VK_API_VERSION_MINOR(instance_version), VK_API_VERSION_PATCH(instance_version));
    VkApplicationInfo app = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "quasar-capabilities", .apiVersion = VK_API_VERSION_1_4};
    VkInstanceCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app};
    PFN_vkCreateInstance create = (PFN_vkCreateInstance)gipa(NULL, "vkCreateInstance");
    VkInstance instance;
    VkResult result = create ? create(&ci, NULL, &instance) : VK_ERROR_INITIALIZATION_FAILED;
    if (result) { printf("FAIL create_instance=%d\n", result); return 1; }
    PFN_vkEnumeratePhysicalDevices enumerate = (PFN_vkEnumeratePhysicalDevices)gipa(instance, "vkEnumeratePhysicalDevices");
    PFN_vkGetPhysicalDeviceProperties2 properties = (PFN_vkGetPhysicalDeviceProperties2)gipa(instance, "vkGetPhysicalDeviceProperties2");
    PFN_vkGetPhysicalDeviceProperties legacy_properties = (PFN_vkGetPhysicalDeviceProperties)gipa(instance, "vkGetPhysicalDeviceProperties");
    PFN_vkEnumerateDeviceExtensionProperties extensions = (PFN_vkEnumerateDeviceExtensionProperties)gipa(instance, "vkEnumerateDeviceExtensionProperties");
    PFN_vkDestroyInstance destroy = (PFN_vkDestroyInstance)gipa(instance, "vkDestroyInstance");
    if (!enumerate || !properties || !legacy_properties || !extensions || !destroy) return 1;
    uint32_t count = 1;
    VkPhysicalDevice physical;
    result = enumerate(instance, &count, &physical);
    if ((result != VK_SUCCESS && result != VK_INCOMPLETE) || !count) return 1;
    VkPhysicalDeviceDriverProperties driver = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES};
    VkPhysicalDeviceProperties2 p = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &driver};
    properties(physical, &p);
    VkPhysicalDeviceProperties legacy;
    legacy_properties(physical, &legacy);
    printf("CACHE_UUID ");
    for (unsigned i = 0; i < VK_UUID_SIZE; i++) printf("%02x", p.properties.pipelineCacheUUID[i]);
    printf("\n");
    uint32_t n = 0;
    if (extensions(physical, NULL, &n, NULL)) return 1;
    VkExtensionProperties *items = calloc(n ? n : 1, sizeof(*items));
    if (!items || extensions(physical, NULL, &n, items)) return 1;
    qsort(items, n, sizeof(*items), compare_extensions);
    unsigned duplicate = 0;
    for (uint32_t i = 0; i < n; i++) {
        printf("EXT %s %u\n", items[i].extensionName, items[i].specVersion);
        duplicate += i && !strcmp(items[i - 1].extensionName, items[i].extensionName);
    }
    const int api_pass = p.properties.apiVersion >= VK_API_VERSION_1_4 &&
                         p.properties.apiVersion == legacy.apiVersion;
    const int pass = api_pass && n == 227 && !duplicate;
    printf("CAPABILITIES status=%s api=%u.%u.%u api_consistent=%u vulkan14=%s device_extensions=%u expected_extensions=227 duplicates=%u driver_id=%u device=\"%s\" gpu_tested=0\n",
           pass ? "PASS" : "FAIL", VK_API_VERSION_MAJOR(p.properties.apiVersion),
           VK_API_VERSION_MINOR(p.properties.apiVersion), VK_API_VERSION_PATCH(p.properties.apiVersion),
           p.properties.apiVersion == legacy.apiVersion, api_pass ? "PASS" : "FAIL",
           n, duplicate, driver.driverID, p.properties.deviceName);
    free(items);
    destroy(instance, NULL);
    dlclose(lib);
    return pass ? 0 : 1;
}
