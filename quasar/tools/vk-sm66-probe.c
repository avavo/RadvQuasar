/* Query the Vulkan gates used by vkd3d-proton 2.8 for Shader Model 6.6.
 * Does not allocate device memory, create shaders, or submit GPU commands. */
#define VK_NO_PROTOTYPES
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vulkan.h>

int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    int loader = !strncmp(argv[1], "loader:", 7);
    void *lib = dlopen(loader ? argv[1] + 7 : argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!lib) { fprintf(stderr, "%s\n", dlerror()); return 1; }
    PFN_vkGetInstanceProcAddr gipa = (PFN_vkGetInstanceProcAddr)dlsym(lib,
        loader ? "vkGetInstanceProcAddr" : "vk_icdGetInstanceProcAddr");
    if (!gipa) return 1;
    PFN_vkCreateInstance create = (PFN_vkCreateInstance)gipa(NULL, "vkCreateInstance");
    VkApplicationInfo app = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "quasar-sm66", .pEngineName = "vkd3d", .apiVersion = VK_API_VERSION_1_3};
    VkInstanceCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app};
    VkInstance instance;
    VkResult result = create ? create(&ci, NULL, &instance) : VK_ERROR_INITIALIZATION_FAILED;
    if (result) { printf("create_instance=%d\n", result); return 1; }
    PFN_vkEnumeratePhysicalDevices enumerate = (PFN_vkEnumeratePhysicalDevices)gipa(instance, "vkEnumeratePhysicalDevices");
    PFN_vkGetPhysicalDeviceProperties2 props = (PFN_vkGetPhysicalDeviceProperties2)gipa(instance, "vkGetPhysicalDeviceProperties2");
    PFN_vkGetPhysicalDeviceFeatures2 feats = (PFN_vkGetPhysicalDeviceFeatures2)gipa(instance, "vkGetPhysicalDeviceFeatures2");
    PFN_vkEnumerateDeviceExtensionProperties extensions = (PFN_vkEnumerateDeviceExtensionProperties)gipa(instance, "vkEnumerateDeviceExtensionProperties");
    PFN_vkDestroyInstance destroy = (PFN_vkDestroyInstance)gipa(instance, "vkDestroyInstance");
    if (!enumerate || !props || !feats || !extensions || !destroy) return 1;
    uint32_t count = 1;
    VkPhysicalDevice physical;
    result = enumerate(instance, &count, &physical);
    if ((result != VK_SUCCESS && result != VK_INCOMPLETE) || !count) return 1;
    const char *names[] = {"VK_KHR_shader_float_controls", "VK_KHR_spirv_1_4",
        "VK_EXT_subgroup_size_control", "VK_NV_compute_shader_derivatives",
        "VK_KHR_shader_atomic_int64", "VK_EXT_shader_demote_to_helper_invocation",
        "VK_KHR_shader_float16_int8"};
    int has[sizeof(names)/sizeof(names[0])] = {0};
    uint32_t n = 0;
    if (extensions(physical, NULL, &n, NULL)) return 1;
    VkExtensionProperties *ext = calloc(n, sizeof(*ext));
    if (!ext || extensions(physical, NULL, &n, ext)) return 1;
    for (unsigned i=0;i<sizeof(names)/sizeof(names[0]);i++) {
        for (unsigned j=0;j<n;j++) if (!strcmp(names[i],ext[j].extensionName)) has[i]=1;
        printf("extension %s=%d\n",names[i],has[i]);
    }
    VkPhysicalDeviceDriverProperties driver = {.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES};
    VkPhysicalDeviceSubgroupProperties subgroup = {.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_PROPERTIES,.pNext=&driver};
    VkPhysicalDeviceFloatControlsProperties floats = {.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FLOAT_CONTROLS_PROPERTIES,.pNext=&subgroup};
    VkPhysicalDeviceSubgroupSizeControlProperties size = {.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_SIZE_CONTROL_PROPERTIES,.pNext=&floats};
    VkPhysicalDeviceProperties2 p = {.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,.pNext=&size};
    props(physical,&p);
    printf("device=%s api=%u.%u driverID=%u\n",p.properties.deviceName,VK_API_VERSION_MAJOR(p.properties.apiVersion),VK_API_VERSION_MINOR(p.properties.apiVersion),driver.driverID);
    printf("subgroup size=%u operations=0x%x stages=0x%x min=%u max=%u requiredStages=0x%x\n",subgroup.subgroupSize,subgroup.supportedOperations,subgroup.supportedStages,size.minSubgroupSize,size.maxSubgroupSize,size.requiredSubgroupSizeStages);
    printf("float denormIndependence=%u flush32=%u preserve32=%u\n",floats.denormBehaviorIndependence,floats.shaderDenormFlushToZeroFloat32,floats.shaderDenormPreserveFloat32);
    VkPhysicalDeviceUniformBufferStandardLayoutFeatures layout = {.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_UNIFORM_BUFFER_STANDARD_LAYOUT_FEATURES};
    VkPhysicalDeviceShaderFloat16Int8Features int8 = {.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_FLOAT16_INT8_FEATURES,.pNext=&layout};
    VkPhysicalDeviceShaderDemoteToHelperInvocationFeatures demote = {.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_DEMOTE_TO_HELPER_INVOCATION_FEATURES,.pNext=&int8};
    VkPhysicalDeviceShaderAtomicInt64Features atomic = {.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_ATOMIC_INT64_FEATURES,.pNext=&demote};
    VkPhysicalDeviceComputeShaderDerivativesFeaturesNV derivatives = {.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_COMPUTE_SHADER_DERIVATIVES_FEATURES_NV,.pNext=&atomic};
    VkPhysicalDeviceSubgroupSizeControlFeatures control = {.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_SIZE_CONTROL_FEATURES,.pNext=&derivatives};
    VkPhysicalDeviceFeatures2 f = {.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,.pNext=&control};
    feats(physical,&f);
    printf("features uniformLayout=%u int8=%u demote=%u bufferAtomic64=%u linearDerivatives=%u sizeControl=%u fullSubgroups=%u\n",layout.uniformBufferStandardLayout,int8.shaderInt8,demote.shaderDemoteToHelperInvocation,atomic.shaderBufferInt64Atomics,derivatives.computeDerivativeGroupLinear,control.subgroupSizeControl,control.computeFullSubgroups);
    const uint32_t ops = VK_SUBGROUP_FEATURE_ARITHMETIC_BIT|VK_SUBGROUP_FEATURE_BASIC_BIT|VK_SUBGROUP_FEATURE_BALLOT_BIT|VK_SUBGROUP_FEATURE_SHUFFLE_BIT|VK_SUBGROUP_FEATURE_QUAD_BIT|VK_SUBGROUP_FEATURE_VOTE_BIT;
    const uint32_t stages = VK_SHADER_STAGE_COMPUTE_BIT|VK_SHADER_STAGE_FRAGMENT_BIT;
    int sm60 = p.properties.apiVersion>=VK_API_VERSION_1_1 && subgroup.subgroupSize>=4 && layout.uniformBufferStandardLayout && (subgroup.supportedOperations&ops)==ops && (subgroup.supportedStages&stages)==stages;
    int sm65 = sm60 && has[0] && has[1] && floats.denormBehaviorIndependence!=VK_SHADER_FLOAT_CONTROLS_INDEPENDENCE_NONE && floats.shaderDenormFlushToZeroFloat32 && floats.shaderDenormPreserveFloat32;
    int sm66 = sm65 && has[2] && has[3] && has[4] && has[5] && has[6] && derivatives.computeDerivativeGroupLinear && atomic.shaderBufferInt64Atomics && demote.shaderDemoteToHelperInvocation && int8.shaderInt8 && control.computeFullSubgroups && control.subgroupSizeControl && (size.minSubgroupSize==size.maxSubgroupSize || (size.requiredSubgroupSizeStages&VK_SHADER_STAGE_COMPUTE_BIT));
    printf("SM66_GATES sm60=%d sm65=%d sm66=%d gpu_tested=0\n",sm60,sm65,sm66);
    free(ext); destroy(instance,NULL); dlclose(lib);
    return sm66 ? 0 : 1;
}
