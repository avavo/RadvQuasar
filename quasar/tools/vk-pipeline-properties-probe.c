#define VK_NO_PROTOTYPES
#include <dlfcn.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vulkan.h>

#define REQUIRE(x) do { if (!(x)) { fprintf(stderr, "FAIL line=%d check=%s\n", __LINE__, #x); return 1; } } while (0)
#define CALL(x) do { VkResult r = (x); if (r != VK_SUCCESS) { fprintf(stderr, "FAIL line=%d result=%d call=%s\n", __LINE__, r, #x); return 1; } } while (0)
#define INSTANCE_PROC(n) PFN_##n n = (PFN_##n)gipa(instance, #n); REQUIRE(n)
#define DEVICE_PROC(n) PFN_##n n = (PFN_##n)gdpa(device, #n); REQUIRE(n)

struct reader {
    PFN_vkGetPipelinePropertiesEXT query;
    VkDevice device;
    VkPipeline pipeline;
    uint8_t identifier[VK_UUID_SIZE];
    unsigned failed;
};

static void *read_identifiers(void *argument)
{
    struct reader *r = argument;
    const VkPipelineInfoKHR info = {.sType = VK_STRUCTURE_TYPE_PIPELINE_INFO_KHR, .pipeline = r->pipeline};
    for (unsigned i = 0; i < 1024; i++) {
        VkPipelinePropertiesIdentifierEXT result = {.sType = VK_STRUCTURE_TYPE_PIPELINE_PROPERTIES_IDENTIFIER_EXT};
        if (r->query(r->device, &info, (VkBaseOutStructure *)&result) != VK_SUCCESS ||
            memcmp(result.pipelineIdentifier, r->identifier, VK_UUID_SIZE)) r->failed++;
    }
    return NULL;
}

static uint32_t *read_spirv(const char *path, size_t *size)
{
    FILE *file = fopen(path, "rb");
    if (!file) return NULL;
    if (fseek(file, 0, SEEK_END)) { fclose(file); return NULL; }
    long length = ftell(file);
    if (length <= 0 || length > 1024 * 1024 || length % 4 || fseek(file, 0, SEEK_SET)) { fclose(file); return NULL; }
    uint32_t *code = malloc((size_t)length);
    if (!code || fread(code, 1, (size_t)length, file) != (size_t)length) { free(code); fclose(file); return NULL; }
    fclose(file);
    *size = (size_t)length;
    return code;
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc != 3 && argc != 7) return 2;
    const bool present = !strcmp(argv[2], "present");
    REQUIRE(present || !strcmp(argv[2], "absent"));
    REQUIRE(present ? argc == 7 : argc == 3);
    bool system = !strcmp(argv[1], "system");
    void *lib = dlopen(system ? "libvulkan.so" : argv[1], RTLD_NOW | RTLD_LOCAL);
    REQUIRE(lib);
    PFN_vkGetInstanceProcAddr gipa = (PFN_vkGetInstanceProcAddr)dlsym(lib, system ? "vkGetInstanceProcAddr" : "vk_icdGetInstanceProcAddr");
    REQUIRE(gipa);
    VkInstance instance = VK_NULL_HANDLE;
    INSTANCE_PROC(vkCreateInstance);
    VkApplicationInfo app = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .pApplicationName = "quasar-pipeline-properties-contract", .apiVersion = VK_API_VERSION_1_2};
    VkInstanceCreateInfo ici = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app};
    CALL(vkCreateInstance(&ici, NULL, &instance));
    INSTANCE_PROC(vkDestroyInstance);
    INSTANCE_PROC(vkEnumeratePhysicalDevices);
    INSTANCE_PROC(vkEnumerateDeviceExtensionProperties);
    INSTANCE_PROC(vkGetPhysicalDeviceFeatures2);
    INSTANCE_PROC(vkGetPhysicalDeviceQueueFamilyProperties);
    INSTANCE_PROC(vkCreateDevice);
    INSTANCE_PROC(vkGetDeviceProcAddr);
    uint32_t count = 1;
    VkPhysicalDevice physical = VK_NULL_HANDLE;
    CALL(vkEnumeratePhysicalDevices(instance, &count, &physical));
    REQUIRE(count == 1);
    uint32_t extension_count = 0;
    CALL(vkEnumerateDeviceExtensionProperties(physical, NULL, &extension_count, NULL));
    REQUIRE(extension_count < 512);
    VkExtensionProperties *extensions = calloc(extension_count, sizeof(*extensions));
    REQUIRE(extensions);
    CALL(vkEnumerateDeviceExtensionProperties(physical, NULL, &extension_count, extensions));
    unsigned advertised = 0;
    for (uint32_t i = 0; i < extension_count; i++)
        if (!strcmp(extensions[i].extensionName, VK_EXT_PIPELINE_PROPERTIES_EXTENSION_NAME)) {
            advertised++;
            REQUIRE(extensions[i].specVersion == VK_EXT_PIPELINE_PROPERTIES_SPEC_VERSION);
        }
    free(extensions);
    REQUIRE(advertised == (unsigned)present);
    VkPhysicalDevicePipelinePropertiesFeaturesEXT pp = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_PROPERTIES_FEATURES_EXT};
    VkPhysicalDeviceGraphicsPipelineLibraryFeaturesEXT gpl = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_GRAPHICS_PIPELINE_LIBRARY_FEATURES_EXT};
    VkPhysicalDeviceRayTracingPipelineFeaturesKHR rt = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_PIPELINE_FEATURES_KHR};
    VkPhysicalDeviceAccelerationStructureFeaturesKHR as = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR};
    VkPhysicalDeviceBufferDeviceAddressFeatures bda = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BUFFER_DEVICE_ADDRESS_FEATURES};
    VkPhysicalDeviceFeatures2 features = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
    if (present) { features.pNext = &pp; pp.pNext = &gpl; gpl.pNext = &rt; rt.pNext = &as; as.pNext = &bda; }
    vkGetPhysicalDeviceFeatures2(physical, &features);
    if (present) REQUIRE(pp.pipelinePropertiesIdentifier && gpl.graphicsPipelineLibrary && rt.rayTracingPipeline && as.accelerationStructure && bda.bufferDeviceAddress);
    uint32_t nq = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(physical, &nq, NULL);
    REQUIRE(nq > 0 && nq < 64);
    VkQueueFamilyProperties *queues = calloc(nq, sizeof(*queues));
    REQUIRE(queues);
    vkGetPhysicalDeviceQueueFamilyProperties(physical, &nq, queues);
    uint32_t family = UINT32_MAX;
    for (uint32_t i = 0; i < nq; i++) if (queues[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) { family = i; break; }
    free(queues);
    REQUIRE(family != UINT32_MAX);
    float priority = 1.0f;
    VkDeviceQueueCreateInfo qci = {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueFamilyIndex = family, .queueCount = 1, .pQueuePriorities = &priority};
    const char *names[] = {VK_EXT_PIPELINE_PROPERTIES_EXTENSION_NAME, VK_EXT_GRAPHICS_PIPELINE_LIBRARY_EXTENSION_NAME,
        VK_KHR_PIPELINE_LIBRARY_EXTENSION_NAME, VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME,
        VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME, VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME};
    VkDeviceCreateInfo dci = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .queueCreateInfoCount = 1, .pQueueCreateInfos = &qci,
        .enabledExtensionCount = present ? 6 : 1, .ppEnabledExtensionNames = names};
    pp.pipelinePropertiesIdentifier = VK_TRUE;
    gpl.graphicsPipelineLibrary = VK_TRUE;
    gpl.pNext = &rt;
    rt.rayTracingPipeline = VK_TRUE;
    rt.rayTracingPipelineShaderGroupHandleCaptureReplay = VK_FALSE;
    rt.rayTracingPipelineShaderGroupHandleCaptureReplayMixed = VK_FALSE;
    rt.rayTracingPipelineTraceRaysIndirect = VK_FALSE;
    rt.rayTraversalPrimitiveCulling = VK_FALSE;
    as.accelerationStructure = VK_TRUE;
    as.accelerationStructureCaptureReplay = VK_FALSE;
    as.accelerationStructureIndirectBuild = VK_FALSE;
    as.accelerationStructureHostCommands = VK_FALSE;
    as.descriptorBindingAccelerationStructureUpdateAfterBind = VK_FALSE;
    bda.bufferDeviceAddress = VK_TRUE;
    bda.bufferDeviceAddressCaptureReplay = VK_FALSE;
    bda.bufferDeviceAddressMultiDevice = VK_FALSE;
    if (present) dci.pNext = &pp;
    VkDevice device = VK_NULL_HANDLE;
    VkResult creation = vkCreateDevice(physical, &dci, NULL, &device);
    if (!present) {
        REQUIRE(creation == VK_ERROR_EXTENSION_NOT_PRESENT);
        vkDestroyInstance(instance, NULL); dlclose(lib);
        puts("pipeline_properties_contract=PASS advertisement=0 create_device=EXTENSION_NOT_PRESENT gpu_submits=0");
        return 0;
    }
    REQUIRE(creation == VK_SUCCESS);
    PFN_vkGetDeviceProcAddr gdpa = vkGetDeviceProcAddr;
    DEVICE_PROC(vkDestroyDevice);
    DEVICE_PROC(vkCreateShaderModule);
    DEVICE_PROC(vkDestroyShaderModule);
    DEVICE_PROC(vkCreatePipelineLayout);
    DEVICE_PROC(vkDestroyPipelineLayout);
    DEVICE_PROC(vkCreateComputePipelines);
    DEVICE_PROC(vkCreateGraphicsPipelines);
    DEVICE_PROC(vkCreateRayTracingPipelinesKHR);
    DEVICE_PROC(vkDestroyPipeline);
    DEVICE_PROC(vkCreateRenderPass);
    DEVICE_PROC(vkDestroyRenderPass);
    DEVICE_PROC(vkGetPipelinePropertiesEXT);
    VkShaderModule modules[4] = {0};
    for (unsigned i = 0; i < 4; i++) {
        size_t size = 0;
        uint32_t *code = read_spirv(argv[3 + i], &size);
        REQUIRE(code);
        VkShaderModuleCreateInfo sm = {.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = size, .pCode = code};
        CALL(vkCreateShaderModule(device, &sm, NULL, &modules[i]));
        free(code);
    }
    VkPipelineLayoutCreateInfo lci = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    VkPipelineLayout layout = VK_NULL_HANDLE;
    CALL(vkCreatePipelineLayout(device, &lci, NULL, &layout));
    VkAttachmentDescription attachment = {.format = VK_FORMAT_R8G8B8A8_UNORM, .samples = VK_SAMPLE_COUNT_1_BIT,
        .loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE, .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE, .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED, .finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkAttachmentReference reference = {.attachment = 0, .layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription subpass = {.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS, .colorAttachmentCount = 1, .pColorAttachments = &reference};
    VkRenderPassCreateInfo rpci = {.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO, .attachmentCount = 1,
        .pAttachments = &attachment, .subpassCount = 1, .pSubpasses = &subpass};
    VkRenderPass render_pass = VK_NULL_HANDLE;
    CALL(vkCreateRenderPass(device, &rpci, NULL, &render_pass));
    VkPipelineShaderStageCreateInfo cs = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
        .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = modules[0], .pName = "main"};
    VkComputePipelineCreateInfo compute = {.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, .stage = cs, .layout = layout};
    VkPipelineShaderStageCreateInfo stages[2] = {
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = modules[1], .pName = "main"},
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = modules[2], .pName = "main"},
    };
    VkPipelineVertexInputStateCreateInfo vi = {.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo ia = {.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
    VkViewport viewport = {0, 0, 16, 16, 0, 1};
    VkRect2D scissor = {{0, 0}, {16, 16}};
    VkPipelineViewportStateCreateInfo vp = {.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
        .viewportCount = 1, .pViewports = &viewport, .scissorCount = 1, .pScissors = &scissor};
    VkPipelineRasterizationStateCreateInfo rs = {.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
        .polygonMode = VK_POLYGON_MODE_FILL, .cullMode = VK_CULL_MODE_NONE, .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE, .lineWidth = 1};
    VkPipelineMultisampleStateCreateInfo ms = {.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO, .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT};
    VkPipelineColorBlendAttachmentState blend = {.colorWriteMask = 15};
    VkPipelineColorBlendStateCreateInfo cb = {.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO, .attachmentCount = 1, .pAttachments = &blend};
    VkGraphicsPipelineCreateInfo graphics = {.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .stageCount = 2, .pStages = stages, .pVertexInputState = &vi, .pInputAssemblyState = &ia,
        .pViewportState = &vp, .pRasterizationState = &rs, .pMultisampleState = &ms, .pColorBlendState = &cb,
        .layout = layout, .renderPass = render_pass};
    VkGraphicsPipelineLibraryCreateInfoEXT library = {.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_LIBRARY_CREATE_INFO_EXT,
        .flags = VK_GRAPHICS_PIPELINE_LIBRARY_VERTEX_INPUT_INTERFACE_BIT_EXT};
    VkGraphicsPipelineCreateInfo lib_info = {.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, .pNext = &library,
        .flags = VK_PIPELINE_CREATE_LIBRARY_BIT_KHR, .pVertexInputState = &vi, .pInputAssemblyState = &ia};
    VkPipelineShaderStageCreateInfo ray_stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
        .stage = VK_SHADER_STAGE_RAYGEN_BIT_KHR, .module = modules[3], .pName = "main"};
    VkRayTracingShaderGroupCreateInfoKHR group = {.sType = VK_STRUCTURE_TYPE_RAY_TRACING_SHADER_GROUP_CREATE_INFO_KHR,
        .type = VK_RAY_TRACING_SHADER_GROUP_TYPE_GENERAL_KHR, .generalShader = 0,
        .closestHitShader = VK_SHADER_UNUSED_KHR, .anyHitShader = VK_SHADER_UNUSED_KHR, .intersectionShader = VK_SHADER_UNUSED_KHR};
    VkRayTracingPipelineCreateInfoKHR ray = {.sType = VK_STRUCTURE_TYPE_RAY_TRACING_PIPELINE_CREATE_INFO_KHR,
        .stageCount = 1, .pStages = &ray_stage, .groupCount = 1, .pGroups = &group, .maxPipelineRayRecursionDepth = 1, .layout = layout};
    uint8_t identifiers[32][VK_UUID_SIZE];
    VkPipeline pipelines[32] = {0};
    unsigned completed = 0;
    for (unsigned i = 0; i < 32; i++) {
        switch (i % 4) {
        case 0: CALL(vkCreateComputePipelines(device, VK_NULL_HANDLE, 1, &compute, NULL, &pipelines[i])); break;
        case 1: CALL(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &graphics, NULL, &pipelines[i])); break;
        case 2: CALL(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &lib_info, NULL, &pipelines[i])); break;
        case 3: CALL(vkCreateRayTracingPipelinesKHR(device, VK_NULL_HANDLE, VK_NULL_HANDLE, 1, &ray, NULL, &pipelines[i])); break;
        }
        VkPipelineInfoKHR info = {.sType = VK_STRUCTURE_TYPE_PIPELINE_INFO_KHR, .pipeline = pipelines[i]};
        struct { uint64_t prefix; VkPipelinePropertiesIdentifierEXT result; uint64_t suffix; } guarded = {
            .prefix = UINT64_C(0x123456789abcdef0), .result = {.sType = VK_STRUCTURE_TYPE_PIPELINE_PROPERTIES_IDENTIFIER_EXT},
            .suffix = UINT64_C(0xfedcba9876543210)};
        CALL(vkGetPipelinePropertiesEXT(device, &info, (VkBaseOutStructure *)&guarded.result));
        REQUIRE(guarded.prefix == UINT64_C(0x123456789abcdef0) && guarded.suffix == UINT64_C(0xfedcba9876543210));
        REQUIRE(guarded.result.sType == VK_STRUCTURE_TYPE_PIPELINE_PROPERTIES_IDENTIFIER_EXT && guarded.result.pNext == NULL);
        memcpy(identifiers[i], guarded.result.pipelineIdentifier, VK_UUID_SIZE);
        const uint8_t zero[VK_UUID_SIZE] = {0};
        REQUIRE(memcmp(identifiers[i], zero, VK_UUID_SIZE));
        for (unsigned j = 0; j < i; j++) REQUIRE(memcmp(identifiers[i], identifiers[j], VK_UUID_SIZE));
        completed++;
    }
    pthread_t threads[4];
    struct reader readers[4];
    for (unsigned i = 0; i < 4; i++) {
        readers[i] = (struct reader){.query = vkGetPipelinePropertiesEXT, .device = device, .pipeline = pipelines[i]};
        memcpy(readers[i].identifier, identifiers[i], VK_UUID_SIZE);
        REQUIRE(pthread_create(&threads[i], NULL, read_identifiers, &readers[i]) == 0);
    }
    for (unsigned i = 0; i < 4; i++) { REQUIRE(pthread_join(threads[i], NULL) == 0); REQUIRE(readers[i].failed == 0); }
    for (unsigned i = 0; i < 32; i++) vkDestroyPipeline(device, pipelines[i], NULL);
    vkDestroyRenderPass(device, render_pass, NULL);
    vkDestroyPipelineLayout(device, layout, NULL);
    for (unsigned i = 0; i < 4; i++) vkDestroyShaderModule(device, modules[i], NULL);
    vkDestroyDevice(device, NULL); vkDestroyInstance(instance, NULL); dlclose(lib);
    printf("pipeline_properties_contract=PASS advertisement=1 pipelines=%u compute=8 graphics=8 gpl=8 raytracing=8 threaded_queries=4096 guard_violations=0 gpu_submits=0\n", completed);
    return 0;
}
