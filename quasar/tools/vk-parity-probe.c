/* Execute on each advertised GFX queue, exercise protected submission and WMMA.
 * Protected results are deliberately never copied to unprotected memory. */
#define VK_NO_PROTOTYPES
#define ANDROID_API_LEVEL 34
#include <vulkan/vulkan.h>
#include <hardware/hwvulkan.h>
#include <dlfcn.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define INSTANCE_FUNCS(X) X(vkCreateInstance) X(vkDestroyInstance) \
    X(vkEnumeratePhysicalDevices) X(vkGetPhysicalDeviceProperties) \
    X(vkGetPhysicalDeviceFeatures2) X(vkGetPhysicalDeviceFormatProperties2) X(vkGetPhysicalDeviceMemoryProperties) X(vkGetPhysicalDeviceMemoryProperties2) \
    X(vkGetPhysicalDeviceQueueFamilyProperties) X(vkEnumerateDeviceExtensionProperties) \
    X(vkCreateDevice) X(vkGetDeviceProcAddr)
#define DEVICE_FUNCS(X) X(vkDestroyDevice) X(vkGetDeviceQueue2) X(vkCreateBuffer) \
    X(vkGetBufferMemoryRequirements) X(vkAllocateMemory) X(vkBindBufferMemory) \
    X(vkMapMemory) X(vkUnmapMemory) X(vkFreeMemory) X(vkDestroyBuffer) \
    X(vkCreateCommandPool) X(vkDestroyCommandPool) X(vkAllocateCommandBuffers) \
    X(vkBeginCommandBuffer) X(vkEndCommandBuffer) X(vkCmdFillBuffer) X(vkCmdUpdateBuffer) X(vkCmdCopyBuffer) \
    X(vkCmdPipelineBarrier) X(vkCreateFence) X(vkDestroyFence) X(vkQueueSubmit) \
    X(vkWaitForFences) X(vkCreateDescriptorSetLayout) X(vkCreatePipelineLayout) \
    X(vkCreateDescriptorPool) X(vkAllocateDescriptorSets) X(vkUpdateDescriptorSets) \
    X(vkCreateShaderModule) X(vkCreateComputePipelines) X(vkCmdBindPipeline) \
    X(vkCmdBindDescriptorSets) X(vkCmdDispatch) X(vkDestroyPipeline) \
    X(vkDestroyShaderModule) X(vkDestroyDescriptorPool) X(vkDestroyPipelineLayout) \
    X(vkDestroyDescriptorSetLayout)
#define DECLARE(name) static PFN_##name name;
#define GPA_FUNCS(X) X(vkCreateGpaSessionAMD) X(vkDestroyGpaSessionAMD) \
    X(vkCmdBeginGpaSessionAMD) X(vkCmdEndGpaSessionAMD) X(vkCmdBeginGpaSampleAMD) \
    X(vkCmdEndGpaSampleAMD) X(vkGetGpaSessionStatusAMD) X(vkGetGpaSessionResultsAMD) \
    X(vkResetGpaSessionAMD) X(vkCmdCopyGpaSessionResultsAMD)
INSTANCE_FUNCS(DECLARE)
DEVICE_FUNCS(DECLARE)
GPA_FUNCS(DECLARE)
#define CHECK(call) do { VkResult r = (call); if (r != VK_SUCCESS) { \
    printf("FAIL %s result=%d line=%d\n", #call, r, __LINE__); exit(1); } } while (0)
static uint64_t expected_xclipse_heap_size(void)
{
    const char *heap_mb = getenv("RADV_XCLIPSE_HEAP_MB");
    if (heap_mb && *heap_mb) {
        char *end = NULL;
        unsigned long long value = strtoull(heap_mb, &end, 10);
        if (end && end != heap_mb && !*end && value && value <= (UINT64_MAX >> 20))
            return (uint64_t)value << 20;
    }
    const char *ram_profile = getenv("QUASAR_RAM");
    return ram_profile && strcmp(ram_profile, "1") == 0 ?
        UINT64_C(2147483648) : UINT64_C(8589934592);
}
static bool extension(VkPhysicalDevice physical, const char *name)
{
    uint32_t count = 0;
    CHECK(vkEnumerateDeviceExtensionProperties(physical, NULL, &count, NULL));
    VkExtensionProperties *props = calloc(count, sizeof(*props));
    if (!props) exit(1);
    CHECK(vkEnumerateDeviceExtensionProperties(physical, NULL, &count, props));
    bool found = false;
    for (uint32_t i = 0; i < count; i++) found |= !strcmp(props[i].extensionName, name);
    free(props);
    return found;
}

int main(int argc, char **argv)
{
    if (argc < 3 || argc > 4) return 2;
    bool matrix = !strcmp(argv[2], "matrix") || !strcmp(argv[2], "protected-matrix");
    bool allocate_only = !strcmp(argv[2], "protected-alloc");
    bool protected = !strcmp(argv[2], "protected") || !strcmp(argv[2], "protected-matrix") || !strcmp(argv[2], "protected-stock") || allocate_only;
    bool audit = !strcmp(argv[2], "audit");
    bool alias_queues = !strcmp(argv[2], "alias-queues");
    bool gpa = !strcmp(argv[2], "gpa");
    if (!audit && !matrix && !protected && !gpa && !alias_queues && strcmp(argv[2], "queues")) return 2;
    if (matrix && argc != 4) return 2;
    setvbuf(stdout, NULL, _IONBF, 0);
    bool loader = !strncmp(argv[1], "loader:", 7);
    bool hal = !strncmp(argv[1], "hal:", 4);
    bool custom = !strncmp(argv[1], "adrenotools:", 12);
    void *lib;
    if(custom) {
        void *tools=dlopen("/data/user/0/com.winlator.vanilla/files/imagefs/usr/lib/libadrenotools.so", RTLD_NOW | RTLD_LOCAL);
        void *(*open_vulkan)(int,int,const char*,const char*,const char*,const char*,const char*,void**) =
            tools ? dlsym(tools,"adrenotools_open_libvulkan") : NULL;
        if(!open_vulkan) { printf("FAIL AdrenoTools %s\n",dlerror()); return 1; }
        char *directory=strdup(argv[1]+12), *name=strrchr(directory,'/');
        if(!name) return 1;
        char *filename=strdup(name+1); name[1]=0;
        const char *hooks=getenv("ADRENOTOOLS_HOOKS_PATH");
        if(!hooks || !hooks[0]) { puts("FAIL missing AdrenoTools hook directory"); return 1; }
        printf("AdrenoTools directory=%s file=%s\n",directory,filename);
        lib=open_vulkan(RTLD_NOW,1,NULL,hooks,directory,filename,NULL,NULL);
        printf("AdrenoTools loaded=%u\n",lib!=NULL);
        free(filename); free(directory); loader=true;
    } else lib = dlopen(loader ? argv[1] + 7 : hal ? argv[1]+4 : argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!lib) { const char *error=dlerror(); printf("FAIL library load: %s\n", error ? error : "loader returned NULL"); return 1; }
    PFN_vkGetInstanceProcAddr gipa = (PFN_vkGetInstanceProcAddr)dlsym(lib, loader ? "vkGetInstanceProcAddr" : "vk_icdGetInstanceProcAddr");
    hwvulkan_device_t *hal_device = NULL;
    if(hal) {
        hwvulkan_module_t *module=dlsym(lib, HAL_MODULE_INFO_SYM_AS_STR);
        if(!module || module->common.methods->open(&module->common, HWVULKAN_DEVICE_0, (hw_device_t **)&hal_device)) return 1;
        gipa=hal_device->GetInstanceProcAddr;
    }
    if (!gipa) { puts("FAIL missing instance procedure lookup"); return 1; }
    vkCreateInstance = (PFN_vkCreateInstance)gipa(NULL, "vkCreateInstance");
    if(!vkCreateInstance && hal) vkCreateInstance=hal_device->CreateInstance;
    if (!vkCreateInstance && loader)
        vkCreateInstance = (PFN_vkCreateInstance)dlsym(lib, "vkCreateInstance");
    if (!vkCreateInstance) { puts("FAIL missing vkCreateInstance"); return 1; }
    VkApplicationInfo app = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .apiVersion = VK_API_VERSION_1_3};
    VkInstanceCreateInfo ici = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app};
    VkInstance instance;
    CHECK(vkCreateInstance(&ici, NULL, &instance));
#define LOAD_INSTANCE(name) name = (PFN_##name)gipa(instance, #name); if (!name && loader) name = (PFN_##name)dlsym(lib, #name); if (!name) { printf("FAIL missing %s\n", #name); return 1; }
    INSTANCE_FUNCS(LOAD_INSTANCE)
    uint32_t count = 1;
    VkPhysicalDevice physical;
    CHECK(vkEnumeratePhysicalDevices(instance, &count, &physical));
    if (count != 1) { printf("FAIL physical device count=%u\n", count); return 1; }
    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties(physical, &props);
    printf("device=%s\n",props.deviceName);
    if(custom && !strstr(props.deviceName,"Quasar")) return 1;
    count = 8;
    VkQueueFamilyProperties families[8];
    vkGetPhysicalDeviceQueueFamilyProperties(physical, &count, families);
    printf("families=%u queue_count=%u flags=%u type=%u\n", count, families[0].queueCount, families[0].queueFlags, props.deviceType);
    if (!audit && !allocate_only && !(loader && protected) && (count != 1 || families[0].queueCount != 4 || props.deviceType != 1)) return 1;
    VkPhysicalDeviceVulkan11Features f11 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES};
    VkPhysicalDeviceCooperativeMatrixFeaturesKHR coop = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_COOPERATIVE_MATRIX_FEATURES_KHR};
    VkPhysicalDevicePipelineProtectedAccessFeaturesEXT protection_feature={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_PROTECTED_ACCESS_FEATURES_EXT};
    VkPhysicalDeviceUnifiedImageLayoutsFeaturesKHR unified_feature={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_UNIFIED_IMAGE_LAYOUTS_FEATURES_KHR,.pNext=&protection_feature};
    VkPhysicalDeviceCooperativeMatrixMaintenance1FeaturesEXT maintenance_feature={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_COOPERATIVE_MATRIX_MAINTENANCE_1_FEATURES_EXT,.pNext=&unified_feature};
    coop.pNext=&maintenance_feature;
    VkPhysicalDeviceFeatures2 queried = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &f11};
    f11.pNext = &coop;
    vkGetPhysicalDeviceFeatures2(physical, &queried);
    bool protection_available = f11.protectedMemory;
    printf("protectedMemory=%u cooperativeMatrix=%u\n", f11.protectedMemory, coop.cooperativeMatrix);
    if(audit) printf("pipelineProtectedAccess=%u unifiedImageLayouts=%u unifiedImageLayoutsVideo=%u cooperativeMatrixProperties2=%u\n",protection_feature.pipelineProtectedAccess,unified_feature.unifiedImageLayouts,unified_feature.unifiedImageLayoutsVideo,maintenance_feature.cooperativeMatrixProperties2);
    if (audit) {
        const char *names[] = {
            "VK_EXT_cooperative_matrix_maintenance1", "VK_EXT_image_compression_control_swapchain",
            "VK_EXT_pipeline_protected_access", "VK_EXT_present_timing", "VK_KHR_cooperative_matrix",
            "VK_KHR_present_id", "VK_KHR_present_id2", "VK_KHR_present_wait", "VK_KHR_present_wait2",
            "VK_KHR_swapchain_maintenance1", "VK_KHR_unified_image_layouts", "VK_AMD_gpa_interface",
            "VK_EXT_present_mode_fifo_latest_ready", "VK_EXT_swapchain_maintenance1",
        };
        for (unsigned i = 0; i < sizeof(names) / sizeof(names[0]); i++)
            printf("extension=%s supported=%u\n", names[i], extension(physical, names[i]));
        VkPhysicalDeviceMemoryProperties m;
        vkGetPhysicalDeviceMemoryProperties(physical, &m);
        printf("heaps=%u memory_types=%u\n", m.memoryHeapCount, m.memoryTypeCount);
        for (unsigned i = 0; i < m.memoryHeapCount; i++)
            printf("heap=%u size=%llu flags=%u\n", i, (unsigned long long)m.memoryHeaps[i].size, m.memoryHeaps[i].flags);
        for (unsigned i = 0; i < m.memoryTypeCount; i++)
            printf("memory_type=%u heap=%u flags=%u\n", i, m.memoryTypes[i].heapIndex, m.memoryTypes[i].propertyFlags);
        for (unsigned i = 0; i < count; i++)
            printf("queue_family=%u count=%u flags=%u\n", i, families[i].queueCount, families[i].queueFlags);
        for(unsigned format=VK_FORMAT_BC1_RGB_UNORM_BLOCK;format<=VK_FORMAT_BC7_SRGB_BLOCK;format++) {
            VkFormatProperties3 modern={.sType=VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_3};
            VkFormatProperties2 format_props={.sType=VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_2,.pNext=&modern};
            vkGetPhysicalDeviceFormatProperties2(physical,(VkFormat)format,&format_props);
            printf("bcn_format=%u optimal=0x%llx linear=0x%llx buffer=0x%llx\n",format,(unsigned long long)modern.optimalTilingFeatures,(unsigned long long)modern.linearTilingFeatures,(unsigned long long)modern.bufferFeatures);
            if(custom && !(modern.optimalTilingFeatures&VK_FORMAT_FEATURE_2_SAMPLED_IMAGE_BIT))return 1;
        }
        if(maintenance_feature.cooperativeMatrixProperties2) {
            PFN_vkGetPhysicalDeviceCooperativeMatrixProperties2EXT matrix_props2=(PFN_vkGetPhysicalDeviceCooperativeMatrixProperties2EXT)gipa(instance,"vkGetPhysicalDeviceCooperativeMatrixProperties2EXT");
            if(!matrix_props2)return 1;
            const unsigned sizes[]={0,32,64};
            for(unsigned i=0;i<3;i++) {
                VkPhysicalDeviceCooperativeMatrixInfo2EXT info={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_COOPERATIVE_MATRIX_INFO_2_EXT,.scope=VK_SCOPE_SUBGROUP_KHR,.subgroupSize=sizes[i]};
                unsigned properties_count=0;CHECK(matrix_props2(physical,&info,&properties_count,NULL));
                if(properties_count!=1)return 1;
                VkCooperativeMatrixProperties2EXT prop={.sType=VK_STRUCTURE_TYPE_COOPERATIVE_MATRIX_PROPERTIES_2_EXT};CHECK(matrix_props2(physical,&info,&properties_count,&prop));
                if(prop.MGranularity!=16||prop.NGranularity!=16||prop.KGranularity!=16||prop.AType!=VK_COMPONENT_TYPE_FLOAT16_KHR||prop.BType!=VK_COMPONENT_TYPE_FLOAT16_KHR||prop.CType!=VK_COMPONENT_TYPE_FLOAT32_KHR||prop.ResultType!=VK_COMPONENT_TYPE_FLOAT32_KHR)return 1;
                printf("matrix_properties2 subgroup=%u count=%u shape=16x16x16 types=FP16xFP16-FP32 PASS\n",sizes[i],properties_count);
            }
        }
        vkDestroyInstance(instance, NULL); dlclose(lib); return 0;
    }
    if (families[0].queueFlags != (f11.protectedMemory ? 31u : 15u) ||
        (protected && !f11.protectedMemory) || (matrix && !coop.cooperativeMatrix)) return 1;
    uint32_t queue_count = matrix || gpa ? 1 : 4;
    float priorities[4] = {1, 1, 1, 1};
    VkDeviceQueueCreateInfo qci = {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .flags = protected ? VK_DEVICE_QUEUE_CREATE_PROTECTED_BIT : 0,
        .queueFamilyIndex = 0, .queueCount = queue_count, .pQueuePriorities = priorities};
    f11 = (VkPhysicalDeviceVulkan11Features){.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES,
        .protectedMemory = protected, .storageBuffer16BitAccess = matrix};
    VkPhysicalDeviceVulkan12Features f12 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, .shaderFloat16 = matrix};
    coop = (VkPhysicalDeviceCooperativeMatrixFeaturesKHR){.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_COOPERATIVE_MATRIX_FEATURES_KHR, .cooperativeMatrix = matrix};
    VkPhysicalDevicePipelineProtectedAccessFeaturesEXT pipeline = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_PROTECTED_ACCESS_FEATURES_EXT,
        .pipelineProtectedAccess = protected && matrix};
    f11.pNext = &f12; f12.pNext = &coop; coop.pNext = &pipeline;
    const char *extensions[2]; uint32_t extension_count = 0;
    if (matrix) extensions[extension_count++] = VK_KHR_COOPERATIVE_MATRIX_EXTENSION_NAME;
    if (protected && matrix) extensions[extension_count++] = VK_EXT_PIPELINE_PROTECTED_ACCESS_EXTENSION_NAME;
    if (gpa) extensions[extension_count++] = VK_AMD_GPA_INTERFACE_EXTENSION_NAME;
    for (uint32_t i = 0; i < extension_count; i++) if (!extension(physical, extensions[i])) return 1;
    VkDeviceCreateInfo dci = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .pNext = &f11,
        .queueCreateInfoCount = 1, .pQueueCreateInfos = &qci,
        .enabledExtensionCount = extension_count, .ppEnabledExtensionNames = extensions};
    VkDevice device;
    CHECK(vkCreateDevice(physical, &dci, NULL, &device));
#define LOAD_DEVICE(name) name = (PFN_##name)vkGetDeviceProcAddr(device, #name); if (!name) return 1;
    DEVICE_FUNCS(LOAD_DEVICE)
    if (gpa) { GPA_FUNCS(LOAD_DEVICE) }
    VkPhysicalDeviceMemoryProperties memory;
    vkGetPhysicalDeviceMemoryProperties(physical, &memory);
    printf("heaps=%u memory_types=%u\n", memory.memoryHeapCount, memory.memoryTypeCount);
    const uint64_t expected_heap_size = expected_xclipse_heap_size();
    printf("expected_device_local_heap_size=%llu\n", (unsigned long long)expected_heap_size);
    if (!allocate_only && !(loader && protected) &&
        (memory.memoryHeapCount != (protection_available ? 2u : 1u) + alias_queues ||
         memory.memoryHeaps[0].size != expected_heap_size)) return 1;
    if (alias_queues && (memory.memoryTypeCount < 2 ||
        memory.memoryHeaps[memory.memoryHeapCount - 1].size != (UINT64_C(64) << 20) ||
        memory.memoryTypes[memory.memoryTypeCount - 2].heapIndex != memory.memoryHeapCount - 1 ||
        memory.memoryTypes[memory.memoryTypeCount - 1].heapIndex != memory.memoryHeapCount - 1)) return 1;
    for (uint32_t index = 0; index < queue_count; index++) {
        VkDeviceQueueInfo2 qi = {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_INFO_2, .flags = qci.flags, .queueFamilyIndex = 0, .queueIndex = index};
        VkQueue queue; vkGetDeviceQueue2(device, &qi, &queue);
        if (!queue) return 1;
        VkBufferCreateInfo bi = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
            .flags = protected ? VK_BUFFER_CREATE_PROTECTED_BIT : 0,
            .size = allocate_only || (loader && protected) ? UINT64_C(8388608) : matrix ? 2048 : 1024,
            .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
            .sharingMode = VK_SHARING_MODE_EXCLUSIVE};
        VkBuffer buffer; CHECK(vkCreateBuffer(device, &bi, NULL, &buffer));
        VkMemoryRequirements requirements; vkGetBufferMemoryRequirements(device, buffer, &requirements);
        VkMemoryPropertyFlags wanted = protected ? VK_MEMORY_PROPERTY_PROTECTED_BIT : VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        uint32_t type;
        for (type = alias_queues ? memory.memoryTypeCount - 2 : 0; type < memory.memoryTypeCount; type++)
            if ((requirements.memoryTypeBits & (1u << type)) && (memory.memoryTypes[type].propertyFlags & wanted) == wanted) break;
        if (type == memory.memoryTypeCount) return 1;
        VkMemoryAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = requirements.size, .memoryTypeIndex = type};
        VkDeviceMemory allocation; CHECK(vkAllocateMemory(device, &ai, NULL, &allocation));
        CHECK(vkBindBufferMemory(device, buffer, allocation, 0));
        if (allocate_only) {
            VkPhysicalDeviceMemoryBudgetPropertiesEXT budget = {.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_BUDGET_PROPERTIES_EXT};
            VkPhysicalDeviceMemoryProperties2 properties = {.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_PROPERTIES_2, .pNext=&budget};
            vkGetPhysicalDeviceMemoryProperties2(physical, &properties);
            unsigned heap = memory.memoryTypes[type].heapIndex;
            printf("secure_heap_usage=%llu budget=%llu\n", (unsigned long long)budget.heapUsage[heap], (unsigned long long)budget.heapBudget[heap]);
            if (!loader && (budget.heapUsage[heap] < requirements.size || budget.heapBudget[heap] > memory.memoryHeaps[heap].size)) return 1;
            printf("protected_allocation=PASS type=%u heap=%u flags=%u size=%llu gpu_commands=0\n",
                   type, memory.memoryTypes[type].heapIndex, memory.memoryTypes[type].propertyFlags,
                   (unsigned long long)requirements.size);
            vkDestroyBuffer(device, buffer, NULL);
            vkFreeMemory(device, allocation, NULL);
            continue;
        }
        void *mapped = NULL;
        if (!protected) {
            CHECK(vkMapMemory(device, allocation, 0, VK_WHOLE_SIZE, 0, &mapped));
            memset(mapped, 0xa5, matrix ? 2048 : 1024);
            if (matrix) {
                _Float16 *inputs = mapped;
                for (unsigned row = 0; row < 16; row++) for (unsigned col = 0; col < 16; col++) {
                    inputs[row * 16 + col] = (_Float16)((row % 4 + 1) * (col % 3 + 1));
                    inputs[256 + row * 16 + col] = (_Float16)((col % 5 + 1) * (row % 2 + 1));
                }
            }
        }
        VkCommandPoolCreateInfo pi = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
            .flags = protected ? VK_COMMAND_POOL_CREATE_PROTECTED_BIT : 0, .queueFamilyIndex = 0};
        VkCommandPool pool; CHECK(vkCreateCommandPool(device, &pi, NULL, &pool));
        VkCommandBufferAllocateInfo cai = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = pool, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1};
        VkCommandBuffer cb; CHECK(vkAllocateCommandBuffers(device, &cai, &cb));
        VkCommandBufferBeginInfo begin = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        CHECK(vkBeginCommandBuffer(cb, &begin));
        VkGpaSessionAMD session = VK_NULL_HANDLE, clone = VK_NULL_HANDLE;
        uint32_t sample_id = UINT32_MAX;
        if (gpa) {
            VkGpaSessionCreateInfoAMD session_info={.sType=VK_STRUCTURE_TYPE_GPA_SESSION_CREATE_INFO_AMD};
            CHECK(vkCreateGpaSessionAMD(device, &session_info, NULL, &session));
            if (vkGetGpaSessionStatusAMD(device, session)!=VK_NOT_READY) return 1;
            CHECK(vkCmdBeginGpaSessionAMD(cb, session));
            VkGpaPerfCounterAMD unused_counter={.blockType=VK_GPA_PERF_BLOCK_SQ_AMD};
            VkGpaSampleBeginInfoAMD sample_info={.sType=VK_STRUCTURE_TYPE_GPA_SAMPLE_BEGIN_INFO_AMD,
                .sampleType=VK_GPA_SAMPLE_TYPE_TIMING_AMD, .perfCounterCount=1, .pPerfCounters=&unused_counter,
                .timingPreSample=VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, .timingPostSample=VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT};
            CHECK(vkCmdBeginGpaSampleAMD(cb, session, &sample_info, &sample_id));
        }
        VkDescriptorSetLayout layout = VK_NULL_HANDLE; VkPipelineLayout pl = VK_NULL_HANDLE;
        VkDescriptorPool dp = VK_NULL_HANDLE; VkShaderModule module = VK_NULL_HANDLE; VkPipeline cp = VK_NULL_HANDLE;
        if (matrix) {
            if (protected) {
                _Float16 inputs[512];
                for (unsigned row=0; row<16; row++) for (unsigned col=0; col<16; col++) {
                    inputs[row*16+col]=(_Float16)((row%4+1)*(col%3+1));
                    inputs[256+row*16+col]=(_Float16)((col%5+1)*(row%2+1));
                }
                vkCmdUpdateBuffer(cb, buffer, 0, sizeof(inputs), inputs);
                VkMemoryBarrier ready = {.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT, .dstAccessMask=VK_ACCESS_SHADER_READ_BIT};
                vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &ready, 0, NULL, 0, NULL);
            }
            FILE *file = fopen(argv[3], "rb"); if (!file) return 1;
            uint32_t words[16384]; size_t bytes = fread(words, 1, sizeof(words), file); int extra = fgetc(file); fclose(file);
            if (!bytes || bytes % 4 || extra != EOF) return 1;
            VkShaderModuleCreateInfo si = {.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = bytes, .pCode = words};
            CHECK(vkCreateShaderModule(device, &si, NULL, &module));
            VkDescriptorSetLayoutBinding binding = {.binding = 0, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT};
            VkDescriptorSetLayoutBinding bindings[2] = {binding, binding}; bindings[1].binding = 1;
            VkDescriptorSetLayoutCreateInfo li = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 2, .pBindings = bindings};
            CHECK(vkCreateDescriptorSetLayout(device, &li, NULL, &layout));
            VkPipelineLayoutCreateInfo pli = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1, .pSetLayouts = &layout};
            CHECK(vkCreatePipelineLayout(device, &pli, NULL, &pl));
            VkDescriptorPoolSize size = {.type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .descriptorCount = 2};
            VkDescriptorPoolCreateInfo dpi = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 1, .poolSizeCount = 1, .pPoolSizes = &size};
            CHECK(vkCreateDescriptorPool(device, &dpi, NULL, &dp));
            VkDescriptorSetAllocateInfo dai = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = dp, .descriptorSetCount = 1, .pSetLayouts = &layout};
            VkDescriptorSet set; CHECK(vkAllocateDescriptorSets(device, &dai, &set));
            VkDescriptorBufferInfo infos[2] = {{.buffer = buffer, .offset = 0, .range = 1024},
                {.buffer = buffer, .offset = 1024, .range = 1024}};
            VkWriteDescriptorSet writes[2] = {
                {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = set, .dstBinding = 0,
                 .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &infos[0]},
                {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = set, .dstBinding = 1,
                 .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &infos[1]}};
            vkUpdateDescriptorSets(device, 2, writes, 0, NULL);
            VkComputePipelineCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
                .flags = protected ? VK_PIPELINE_CREATE_PROTECTED_ACCESS_ONLY_BIT_EXT : 0,
                .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = module, .pName = "main"}, .layout = pl};
            CHECK(vkCreateComputePipelines(device, VK_NULL_HANDLE, 1, &ci, NULL, &cp));
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, cp);
            vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pl, 0, 1, &set, 0, NULL);
            vkCmdDispatch(cb, 1, 1, 1);
        } else {
            vkCmdFillBuffer(cb, buffer, 0, 1024, 0x11110000u + index);
        }
        if (!protected) {
            VkMemoryBarrier barrier = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
                .srcAccessMask = matrix ? VK_ACCESS_SHADER_WRITE_BIT : VK_ACCESS_TRANSFER_WRITE_BIT, .dstAccessMask = VK_ACCESS_HOST_READ_BIT};
            vkCmdPipelineBarrier(cb, matrix ? VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT : VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &barrier, 0, NULL, 0, NULL);
        }
        if (gpa) {
            vkCmdEndGpaSampleAMD(cb, session, sample_id);
            CHECK(vkCmdEndGpaSessionAMD(cb, session));
            if (vkGetGpaSessionStatusAMD(device, session)!=VK_NOT_READY) return 1;
        }
        CHECK(vkEndCommandBuffer(cb));
        VkCommandBuffer submitted[2]={cb};
        if (gpa) {
            VkGpaSessionCreateInfoAMD clone_info={.sType=VK_STRUCTURE_TYPE_GPA_SESSION_CREATE_INFO_AMD, .secondaryCopySource=session};
            CHECK(vkCreateGpaSessionAMD(device, &clone_info, NULL, &clone));
            CHECK(vkAllocateCommandBuffers(device, &cai, &submitted[1]));
            CHECK(vkBeginCommandBuffer(submitted[1], &begin));
            vkCmdCopyGpaSessionResultsAMD(submitted[1], clone);
            CHECK(vkEndCommandBuffer(submitted[1]));
        }
        VkFenceCreateInfo fi = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO}; VkFence fence;
        CHECK(vkCreateFence(device, &fi, NULL, &fence));
        VkProtectedSubmitInfo protection = {.sType = VK_STRUCTURE_TYPE_PROTECTED_SUBMIT_INFO, .protectedSubmit = protected};
        VkSubmitInfo submit = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .pNext = protected ? &protection : NULL, .commandBufferCount = gpa ? 2 : 1, .pCommandBuffers = submitted};
        CHECK(vkQueueSubmit(queue, 1, &submit, fence));
        CHECK(vkWaitForFences(device, 1, &fence, VK_TRUE, UINT64_C(10000000000)));
        if (gpa) {
            uint64_t measured[2], copied[2];
            size_t bytes=0;
            CHECK(vkGetGpaSessionStatusAMD(device, session));
            CHECK(vkGetGpaSessionStatusAMD(device, clone));
            CHECK(vkGetGpaSessionResultsAMD(device, session, sample_id, &bytes, NULL));
            if(bytes!=sizeof(measured)) return 1;
            CHECK(vkGetGpaSessionResultsAMD(device, session, sample_id, &bytes, measured));
            bytes=sizeof(copied); CHECK(vkGetGpaSessionResultsAMD(device, clone, sample_id, &bytes, copied));
            if(!measured[0] || measured[1]<measured[0] || memcmp(measured,copied,sizeof(measured))) return 1;
            uint64_t guard=UINT64_C(0x13579bdf2468ace0); bytes=sizeof(guard);
            if(vkGetGpaSessionResultsAMD(device, session, sample_id, &bytes, &guard)!=VK_INCOMPLETE || bytes || guard!=UINT64_C(0x13579bdf2468ace0)) return 1;
            CHECK(vkResetGpaSessionAMD(device, session));
            CHECK(vkResetGpaSessionAMD(device, clone));
            if(vkGetGpaSessionStatusAMD(device, session)!=VK_NOT_READY || vkGetGpaSessionStatusAMD(device, clone)!=VK_NOT_READY) return 1;
            uint64_t first_begin=measured[0];
            vkDestroyFence(device, fence, NULL);
            CHECK(vkCreateFence(device, &fi, NULL, &fence));
            CHECK(vkQueueSubmit(queue, 1, &submit, fence));
            CHECK(vkWaitForFences(device, 1, &fence, VK_TRUE, UINT64_C(10000000000)));
            bytes=sizeof(measured); CHECK(vkGetGpaSessionResultsAMD(device, session, sample_id, &bytes, measured));
            bytes=sizeof(copied); CHECK(vkGetGpaSessionResultsAMD(device, clone, sample_id, &bytes, copied));
            if(measured[0]<=first_begin || measured[1]<measured[0] || memcmp(measured,copied,sizeof(measured))) return 1;
            printf("gpa_timing=PASS begin=%llu end=%llu clone=PASS reset=PASS buffer_guard=PASS\n",
                (unsigned long long)measured[0], (unsigned long long)measured[1]);
            puts("gpa_recorded_command_reuse=PASS");
        }
        if (!protected) {
            for (unsigned i = 0; i < 256; i++) {
                float expected = 4.0f;
                if (matrix) for (unsigned k = 0; k < 16; k++)
                    expected += (float)((i / 16 % 4 + 1) * (k % 3 + 1) * (i % 16 % 5 + 1) * (k % 2 + 1));
                float *output = (float *)mapped + 256;
                if (matrix ? (!isfinite(output[i]) || output[i] != expected) : ((uint32_t *)mapped)[i] != 0x11110000u + index) {
                    printf("FAIL readback queue=%u element=%u expected=%f bits=0x%x\n",
                           index, i, expected, ((uint32_t *)mapped)[i + (matrix ? 256 : 0)]); return 1;
                }
            }
            vkUnmapMemory(device, allocation);
        }
        printf("queue=%u mode=%s submission=PASS readback=%s\n", index, argv[2], protected ? "protected-not-mapped" : "PASS");
        vkDestroyFence(device, fence, NULL); vkDestroyCommandPool(device, pool, NULL);
        if(gpa) { vkDestroyGpaSessionAMD(device, clone, NULL); vkDestroyGpaSessionAMD(device, session, NULL); }
        if (matrix) { vkDestroyPipeline(device, cp, NULL); vkDestroyShaderModule(device, module, NULL);
            vkDestroyDescriptorPool(device, dp, NULL); vkDestroyPipelineLayout(device, pl, NULL); vkDestroyDescriptorSetLayout(device, layout, NULL); }
        vkDestroyBuffer(device, buffer, NULL); vkFreeMemory(device, allocation, NULL);
    }
    vkDestroyDevice(device, NULL); vkDestroyInstance(instance, NULL); dlclose(lib);
    puts("parity_probe=PASS");
    return 0;
}
