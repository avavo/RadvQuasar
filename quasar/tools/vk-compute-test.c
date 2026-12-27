/* First real Vulkan compute dispatch through RADV, on the SM-S926B.
 *
 * The operation is deliberately the one already proven on hardware by
 * 2026-09-19-address-01 (B[id] = A[id] + 1, two independent SSBOs, 64 lanes),
 * so a failure here is an integration failure and not a new hardware
 * question.
 *
 * Unrooted device, so the Android Vulkan loader cannot be used: the ICD is
 * dlopen'd and driven through vk_icdGetInstanceProcAddr directly.
 *
 * This program never computes the answer itself. It seeds A, dispatches, waits
 * on the queue and reads B back. Guard words on both buffers are checked, and
 * every VkResult is reported rather than swallowed.
 */
#define VK_NO_PROTOTYPES
#include <dlfcn.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vulkan.h>

enum { LANES = 64, WORDS = 1024, GUARD = 0xcafedeadu };

static PFN_vkGetInstanceProcAddr gipa;
#define IFN(inst, name) ((PFN_##name)gipa((inst), #name))

static const char *rname(VkResult r)
{
    switch (r) {
    case VK_SUCCESS: return "VK_SUCCESS";
    case VK_TIMEOUT: return "VK_TIMEOUT";
    case VK_ERROR_OUT_OF_HOST_MEMORY: return "OUT_OF_HOST_MEMORY";
    case VK_ERROR_OUT_OF_DEVICE_MEMORY: return "OUT_OF_DEVICE_MEMORY";
    case VK_ERROR_INITIALIZATION_FAILED: return "INITIALIZATION_FAILED";
    case VK_ERROR_DEVICE_LOST: return "DEVICE_LOST";
    case VK_ERROR_MEMORY_MAP_FAILED: return "MEMORY_MAP_FAILED";
    case VK_ERROR_INVALID_SHADER_NV: return "INVALID_SHADER";
    default: return "OTHER";
    }
}

#define CHECK(expr, what)                                                        \
    do {                                                                         \
        VkResult _r = (expr);                                                    \
        printf("%s=%s\n", (what), rname(_r));                                    \
        if (_r != VK_SUCCESS) return 1;                                          \
    } while (0)

static uint32_t *read_spirv(const char *path, size_t *bytes)
{
    FILE *f = fopen(path, "rb");
    if (!f) { printf("spirv_open=FAIL path=%s\n", path); return NULL; }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n <= 0 || (n & 3)) { fclose(f); printf("spirv_size=FAIL bytes=%ld\n", n); return NULL; }
    uint32_t *w = malloc((size_t)n);
    if (!w || fread(w, 1, (size_t)n, f) != (size_t)n) {
        fclose(f); free(w); printf("spirv_read=FAIL\n"); return NULL;
    }
    fclose(f);
    *bytes = (size_t)n;
    printf("spirv_loaded bytes=%zu magic=0x%08x\n", *bytes, w[0]);
    return w;
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc != 3) { printf("usage: vk-compute-test <icd.so> <shader.spv>\n"); return 2; }

    void *lib = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!lib) { printf("icd_dlopen=FAIL error=%s\n", dlerror()); return 1; }
    gipa = (PFN_vkGetInstanceProcAddr)dlsym(lib, "vk_icdGetInstanceProcAddr");
    if (!gipa) { printf("icd_entry=FAIL\n"); return 1; }
    printf("icd_dlopen=PASS\n");

    size_t spirv_bytes = 0;
    uint32_t *spirv = read_spirv(argv[2], &spirv_bytes);
    if (!spirv) return 1;

    VkApplicationInfo app = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
                             .pApplicationName = "quasar-vk-compute",
                             .apiVersion = VK_API_VERSION_1_1};
    VkInstanceCreateInfo ici = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
                                .pApplicationInfo = &app};
    VkInstance inst = VK_NULL_HANDLE;
    CHECK(IFN(NULL, vkCreateInstance)(&ici, NULL, &inst), "vkCreateInstance");

    uint32_t n = 0;
    CHECK(IFN(inst, vkEnumeratePhysicalDevices)(inst, &n, NULL), "vkEnumeratePhysicalDevices");
    printf("physical_device_count=%u\n", n);
    if (!n) return 1;
    VkPhysicalDevice phys[4];
    if (n > 4) n = 4;
    CHECK(IFN(inst, vkEnumeratePhysicalDevices)(inst, &n, phys), "vkEnumeratePhysicalDevices2");

    VkPhysicalDeviceProperties props;
    IFN(inst, vkGetPhysicalDeviceProperties)(phys[0], &props);
    printf("device_name=\"%s\" vendor=0x%04x device=0x%04x driver=0x%x\n",
           props.deviceName, props.vendorID, props.deviceID, props.driverVersion);

    uint32_t fams = 0;
    IFN(inst, vkGetPhysicalDeviceQueueFamilyProperties)(phys[0], &fams, NULL);
    VkQueueFamilyProperties qfp[8];
    if (fams > 8) fams = 8;
    IFN(inst, vkGetPhysicalDeviceQueueFamilyProperties)(phys[0], &fams, qfp);
    int qf = -1;
    for (uint32_t i = 0; i < fams; i++)
        if (qfp[i].queueFlags & VK_QUEUE_COMPUTE_BIT) { qf = (int)i; break; }
    printf("compute_queue_family=%d\n", qf);
    if (qf < 0) return 1;

    const float prio = 1.0f;
    VkDeviceQueueCreateInfo dq = {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
                                  .queueFamilyIndex = (uint32_t)qf, .queueCount = 1,
                                  .pQueuePriorities = &prio};
    VkDeviceCreateInfo dci = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
                              .queueCreateInfoCount = 1, .pQueueCreateInfos = &dq};
    const bool raw_access_test = getenv("QUASAR_RAW_ACCESS_TEST") != NULL;
    const bool raw_overflow_test = getenv("QUASAR_RAW_OVERFLOW_TEST") != NULL;
    const char *raw_extension = VK_NV_RAW_ACCESS_CHAINS_EXTENSION_NAME;
    VkPhysicalDeviceRawAccessChainsFeaturesNV raw_features = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAW_ACCESS_CHAINS_FEATURES_NV,
        .shaderRawAccessChains = VK_TRUE};
    VkPhysicalDeviceFeatures enabled_features = {0};
    if (raw_access_test) {
        VkPhysicalDeviceFeatures supported;
        IFN(inst, vkGetPhysicalDeviceFeatures)(phys[0], &supported);
        if (!supported.robustBufferAccess) {
            puts("raw_access=SKIP robustBufferAccess unavailable");
            return 3;
        }
        enabled_features.robustBufferAccess = VK_TRUE;
        dci.pNext = &raw_features;
        dci.enabledExtensionCount = 1;
        dci.ppEnabledExtensionNames = &raw_extension;
        dci.pEnabledFeatures = &enabled_features;
    }
    VkDevice dev = VK_NULL_HANDLE;
    CHECK(IFN(inst, vkCreateDevice)(phys[0], &dci, NULL, &dev), "vkCreateDevice");

    PFN_vkGetDeviceProcAddr gdpa = IFN(inst, vkGetDeviceProcAddr);
#define DFN(name) ((PFN_##name)gdpa(dev, #name))

    VkQueue queue;
    DFN(vkGetDeviceQueue)(dev, (uint32_t)qf, 0, &queue);

    /* Host-visible coherent memory so the CPU can seed A and read B back. */
    VkPhysicalDeviceMemoryProperties mp;
    IFN(inst, vkGetPhysicalDeviceMemoryProperties)(phys[0], &mp);
    const VkMemoryPropertyFlags want =
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;

    const VkDeviceSize size = WORDS * sizeof(uint32_t);
    VkBuffer buf[2];
    VkDeviceMemory mem[2];
    uint32_t *host[2];
    for (unsigned b = 0; b < 2; b++) {
        VkBufferCreateInfo bci = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
                                  .size = size,
                                  .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                                  .sharingMode = VK_SHARING_MODE_EXCLUSIVE};
        CHECK(DFN(vkCreateBuffer)(dev, &bci, NULL, &buf[b]), "vkCreateBuffer");
        VkMemoryRequirements req;
        DFN(vkGetBufferMemoryRequirements)(dev, buf[b], &req);
        int type = -1;
        for (uint32_t i = 0; i < mp.memoryTypeCount; i++)
            if ((req.memoryTypeBits & (1u << i)) &&
                (mp.memoryTypes[i].propertyFlags & want) == want) { type = (int)i; break; }
        printf("buffer[%u] size=%llu memory_type=%d\n", b, (unsigned long long)req.size, type);
        if (type < 0) { printf("memory_type=NONE\n"); return 1; }
        VkMemoryAllocateInfo mai = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
                                    .allocationSize = req.size,
                                    .memoryTypeIndex = (uint32_t)type};
        CHECK(DFN(vkAllocateMemory)(dev, &mai, NULL, &mem[b]), "vkAllocateMemory");
        CHECK(DFN(vkBindBufferMemory)(dev, buf[b], mem[b], 0), "vkBindBufferMemory");
        void *p = NULL;
        CHECK(DFN(vkMapMemory)(dev, mem[b], 0, size, 0, &p), "vkMapMemory");
        host[b] = p;
    }

    /* Seed A with a distinct value per lane and fill both buffers' guards. */
    for (unsigned i = 0; i < WORDS; i++) { host[0][i] = GUARD; host[1][i] = GUARD; }
    for (unsigned i = 0; i < LANES; i++) host[0][i] = 0x1000u + i * 0x11u;

    VkDescriptorSetLayoutBinding bind[2] = {
        {.binding = 0, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
         .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT},
        {.binding = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
         .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT}};
    VkDescriptorSetLayoutCreateInfo dslci = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 2, .pBindings = bind};
    VkDescriptorSetLayout dsl;
    CHECK(DFN(vkCreateDescriptorSetLayout)(dev, &dslci, NULL, &dsl),
          "vkCreateDescriptorSetLayout");

    VkPipelineLayoutCreateInfo plci = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
                                       .setLayoutCount = 1, .pSetLayouts = &dsl};
    VkPipelineLayout pl;
    CHECK(DFN(vkCreatePipelineLayout)(dev, &plci, NULL, &pl), "vkCreatePipelineLayout");

    VkShaderModuleCreateInfo smci = {.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
                                     .codeSize = spirv_bytes, .pCode = spirv};
    VkShaderModule sm;
    CHECK(DFN(vkCreateShaderModule)(dev, &smci, NULL, &sm), "vkCreateShaderModule");

    VkComputePipelineCreateInfo cpci = {
        .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                  .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = sm, .pName = "main"},
        .layout = pl};
    VkPipeline pipe;
    /* This is the call that must reach the Quasar compiler. */
    CHECK(DFN(vkCreateComputePipelines)(dev, VK_NULL_HANDLE, 1, &cpci, NULL, &pipe),
          "vkCreateComputePipelines");

    VkDescriptorPoolSize ps = {.type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .descriptorCount = 2};
    VkDescriptorPoolCreateInfo dpci = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
                                       .maxSets = 1, .poolSizeCount = 1, .pPoolSizes = &ps};
    VkDescriptorPool dp;
    CHECK(DFN(vkCreateDescriptorPool)(dev, &dpci, NULL, &dp), "vkCreateDescriptorPool");
    VkDescriptorSetAllocateInfo dsai = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
                                        .descriptorPool = dp, .descriptorSetCount = 1,
                                        .pSetLayouts = &dsl};
    VkDescriptorSet ds;
    CHECK(DFN(vkAllocateDescriptorSets)(dev, &dsai, &ds), "vkAllocateDescriptorSets");

    VkDescriptorBufferInfo dbi[2] = {{.buffer = buf[0], .offset = 0, .range = size},
                                     {.buffer = buf[1], .offset = 0, .range = size}};
    if (raw_access_test)
        dbi[0].range = (LANES / 2) * sizeof(uint32_t);
    VkWriteDescriptorSet w[2];
    for (unsigned i = 0; i < 2; i++)
        w[i] = (VkWriteDescriptorSet){.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                                      .dstSet = ds, .dstBinding = i, .descriptorCount = 1,
                                      .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                                      .pBufferInfo = &dbi[i]};
    DFN(vkUpdateDescriptorSets)(dev, 2, w, 0, NULL);
    printf("descriptors_written bindings=2\n");

    VkCommandPoolCreateInfo cpci2 = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
                                     .queueFamilyIndex = (uint32_t)qf};
    VkCommandPool pool;
    CHECK(DFN(vkCreateCommandPool)(dev, &cpci2, NULL, &pool), "vkCreateCommandPool");
    VkCommandBufferAllocateInfo cbai = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
                                        .commandPool = pool,
                                        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
                                        .commandBufferCount = 1};
    VkCommandBuffer cb;
    CHECK(DFN(vkAllocateCommandBuffers)(dev, &cbai, &cb), "vkAllocateCommandBuffers");

    VkCommandBufferBeginInfo bi = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
                                   .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    CHECK(DFN(vkBeginCommandBuffer)(cb, &bi), "vkBeginCommandBuffer");
    DFN(vkCmdBindPipeline)(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pipe);
    DFN(vkCmdBindDescriptorSets)(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pl, 0, 1, &ds, 0, NULL);
    /* local_size_x is 64, so one workgroup is exactly the 64 lanes proven. */
    DFN(vkCmdDispatch)(cb, 1, 1, 1);
    CHECK(DFN(vkEndCommandBuffer)(cb), "vkEndCommandBuffer");
    printf("command_buffer_recorded dispatch=1x1x1 local_size_x=%u\n", LANES);

    VkSubmitInfo si = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1,
                       .pCommandBuffers = &cb};
    CHECK(DFN(vkQueueSubmit)(queue, 1, &si, VK_NULL_HANDLE), "vkQueueSubmit");
    CHECK(DFN(vkQueueWaitIdle)(queue), "vkQueueWaitIdle");

    /* Readback. The CPU never computes the result, only compares. */
    unsigned wrong = 0, guards = 0;
    for (unsigned i = 0; i < LANES; i++) {
        const uint32_t want = raw_overflow_test || (raw_access_test && i >= LANES / 2) ? 1u : host[0][i] + 1u;
        if (host[1][i] != want) {
            if (wrong < 6)
                printf("lane=%u got=%08x want=%08x\n", i, host[1][i], want);
            wrong++;
        }
    }
    for (unsigned i = LANES; i < WORDS; i++) {
        if (host[1][i] != GUARD) { if (guards < 4) printf("guard_b index=%u=%08x\n", i, host[1][i]); guards++; }
        if (host[0][i] != GUARD) { if (guards < 4) printf("guard_a index=%u=%08x\n", i, host[0][i]); guards++; }
    }
    for (unsigned i = 0; i < LANES; i++)
        if (host[0][i] != 0x1000u + i * 0x11u) { guards++; }
    printf("readback lanes=%u wrong=%u guard_violations=%u first=%08x last=%08x\n",
           LANES, wrong, guards, host[1][0], host[1][LANES - 1]);

    DFN(vkDestroyCommandPool)(dev, pool, NULL);
    DFN(vkDestroyDescriptorPool)(dev, dp, NULL);
    DFN(vkDestroyPipeline)(dev, pipe, NULL);
    DFN(vkDestroyShaderModule)(dev, sm, NULL);
    DFN(vkDestroyPipelineLayout)(dev, pl, NULL);
    DFN(vkDestroyDescriptorSetLayout)(dev, dsl, NULL);
    for (unsigned b = 0; b < 2; b++) {
        DFN(vkUnmapMemory)(dev, mem[b]);
        DFN(vkDestroyBuffer)(dev, buf[b], NULL);
        DFN(vkFreeMemory)(dev, mem[b], NULL);
    }
    DFN(vkDestroyDevice)(dev, NULL);
    IFN(inst, vkDestroyInstance)(inst, NULL);
    free(spirv);

    if (wrong || guards) { printf("vk_compute=FAIL\n"); return 1; }
    puts("vk_compute=PASS");
    return 0;
}
