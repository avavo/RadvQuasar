#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>
#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static PFN_vkCreateInstance create_instance;
static PFN_vkDestroyInstance destroy_instance;

static void *instance_thread(void *arg)
{
    VkInstanceCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    VkInstance instance;
    VkResult result = create_instance(&ci, NULL, &instance);
    if (result != VK_SUCCESS) return (void *)1;
    destroy_instance(instance, NULL);
    return NULL;
}

int main(int argc, char **argv)
{
    if (argc == 5 && !strcmp(argv[1], "--exec")) {
        execl("/proc/self/exe", argv[2], argv[3], argv[4], (char *)NULL);
        return 2;
    }
    if (argc != 3) return 2;
    void *lib = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!lib) { fprintf(stderr, "%s\n", dlerror()); return 3; }
    PFN_vkGetInstanceProcAddr gipa = (PFN_vkGetInstanceProcAddr)dlsym(lib, "vk_icdGetInstanceProcAddr");
    if (!gipa) return 4;
    create_instance = (PFN_vkCreateInstance)gipa(NULL, "vkCreateInstance");
    if (!create_instance) return 5;
    VkInstanceCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    VkInstance instance;
    if (create_instance(&ci, NULL, &instance)) return 6;
    destroy_instance = (PFN_vkDestroyInstance)gipa(instance, "vkDestroyInstance");
    PFN_vkEnumeratePhysicalDevices enumerate = (PFN_vkEnumeratePhysicalDevices)gipa(instance, "vkEnumeratePhysicalDevices");
    PFN_vkGetPhysicalDeviceProperties properties = (PFN_vkGetPhysicalDeviceProperties)gipa(instance, "vkGetPhysicalDeviceProperties");
    const char *value = getenv("MESA_SHADER_CACHE_MAX_SIZE");
    printf("argv0=%s cache=%s\n", argv[0], value ? value : "<unset>");
    if (strcmp(value ? value : "<unset>", argv[2])) return 7;
    uint32_t count = 1;
    VkPhysicalDevice physical;
    if (enumerate(instance, &count, &physical) || !count) return 8;
    VkPhysicalDeviceProperties props;
    properties(physical, &props);
    printf("device=%s uuid=", props.deviceName);
    for (unsigned i = 0; i < VK_UUID_SIZE; i++) printf("%02x", props.pipelineCacheUUID[i]);
    puts("");
    destroy_instance(instance, NULL);
    pthread_t threads[8];
    for (unsigned i = 0; i < 8; i++) if (pthread_create(&threads[i], NULL, instance_thread, NULL)) return 9;
    for (unsigned i = 0; i < 8; i++) {
        void *result;
        if (pthread_join(threads[i], &result) || result) return 10;
    }
    printf("app_profile_probe=PASS instances=9\n");
    return 0;
}
