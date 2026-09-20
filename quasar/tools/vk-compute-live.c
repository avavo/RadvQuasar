/* Register pressure harness: three storage buffers, several values live at
 * once.
 *
 * vk-compute-matrix.c exercises the workgroup axis with one load and one
 * store. This one exercises the *register* axis: it binds three SSBOs so a
 * shader can keep two loaded values and a byte address live simultaneously,
 * which no one-value-per-role encoder can express. The arithmetic the shader
 * performs is named by the caller (sum / double) instead of assumed, so a
 * mismatch between harness and shader shows up as a harness error rather than
 * being scored against the wrong formula.
 *
 * Derived from vk-compute-matrix.c, which stays unchanged so the workgroup
 * matrix keeps its regression.
 *
 * Unrooted device, so the Android Vulkan loader cannot be used: the ICD is
 * dlopen'd and driven through vk_icdGetInstanceProcAddr directly.
 *
 * The CPU never computes the result during the run. It seeds A and B,
 * dispatches, waits on the queue, and only then compares C. Guard words on
 * all three buffers are checked, both inputs are checked for accidental
 * modification, and every VkResult is reported rather than swallowed.
 */
#define VK_NO_PROTOTYPES
#include <dlfcn.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vulkan.h>

/* Three storage buffers, so the shader has more than one value in flight at
 * a time: C[i] = A[i] + B[i] + 1. Both source loads and the byte address are
 * simultaneously live, which is exactly what a one-value-per-role encoder
 * cannot express. */
#define NBUF 3u
enum { MAX_LANES = 1024, WORDS = 2048, GUARD = 0xcafedeadu };
static unsigned LANES = 64;
static unsigned GROUPS = 1;
static unsigned required_subgroup; /* 0 = let the driver choose */

/* Which arithmetic the shader under test performs. The expected value is
 * named by the caller rather than assumed, so a shader that computes
 * something else fails as a harness mismatch instead of being scored against
 * the wrong formula. */
enum expect_mode {
    /* "+N": expected = a + N. A generic mode so a constant sweep does not
     * need one named entry per value. */
    EXPECT_ADD_K,
    EXPECT_SUM, EXPECT_DOUBLE,
    EXPECT_SUB, EXPECT_AND, EXPECT_OR, EXPECT_XOR,
    EXPECT_MIN, EXPECT_MAX, EXPECT_SHL, EXPECT_LSHR, EXPECT_ASHR,
    EXPECT_LIVE8,
    EXPECT_NOT, EXPECT_CMPLT, EXPECT_SELECT, EXPECT_WGID,
    EXPECT_IF1, EXPECT_NESTED, EXPECT_LOOP4,
};
static enum expect_mode expect_mode = EXPECT_SUM;
static uint32_t add_k;

static const struct { const char *name; enum expect_mode mode; } modes[] = {
    {"sum", EXPECT_SUM}, {"double", EXPECT_DOUBLE},
    {"sub", EXPECT_SUB}, {"and", EXPECT_AND}, {"or", EXPECT_OR},
    {"xor", EXPECT_XOR}, {"min", EXPECT_MIN}, {"max", EXPECT_MAX},
    {"shl", EXPECT_SHL}, {"lshr", EXPECT_LSHR}, {"ashr", EXPECT_ASHR},
    {"live8", EXPECT_LIVE8},
    {"not", EXPECT_NOT}, {"cmplt", EXPECT_CMPLT}, {"select", EXPECT_SELECT},
    {"wgid", EXPECT_WGID},
    {"if1", EXPECT_IF1}, {"nested", EXPECT_NESTED}, {"loop4", EXPECT_LOOP4},
};

static uint32_t expected(uint32_t a, uint32_t b)
{
    switch (expect_mode) {
    case EXPECT_DOUBLE: return 2u * a + 2u * b + 1u;
    case EXPECT_SUB:    return a - b;
    case EXPECT_AND:    return a & b;
    case EXPECT_OR:     return a | b;
    case EXPECT_XOR:    return a ^ b;
    case EXPECT_MIN:    return a < b ? a : b;
    case EXPECT_MAX:    return a > b ? a : b;
    case EXPECT_SHL:    return a << (b & 31u);
    case EXPECT_LSHR:   return a >> (b & 31u);
    /* Arithmetic shift: the shader casts through int, so the sign bit of a
     * is what replicates. Computed here the same way rather than assumed. */
    case EXPECT_ASHR:   return (uint32_t)(((int32_t)a) >> (int)(b & 31u));
    /* vk_live8.comp: eight independent values reduced at the end. Written out
     * term by term so the expectation is the shader, not a restatement of it. */
    case EXPECT_LIVE8:  return (a ^ b) + (a & b) + (a | b) +
                               (a < b ? a : b) + (a > b ? a : b) +
                               (a >> 3u) + (b << 2u) + (a - b);
    case EXPECT_NOT:    return ~a;
    case EXPECT_CMPLT:  return a < b ? 1u : 0u;
    case EXPECT_SELECT: return a < b ? a : (a ^ b);
    /* Control flow the NIR flattens before Quasar sees it: if/else becomes
     * bcsel, and a constant-trip loop is unrolled. The expectation is written
     * as the source reads, not as the flattened form. */
    case EXPECT_IF1:    return a < b ? a + 1u : (b ^ 3u);
    case EXPECT_NESTED: return a < b ? (a < 0x8000u ? a + 1u : a + 2u) : (b ^ 3u);
    case EXPECT_LOOP4:  return a + 4u * b;
    case EXPECT_WGID:   return 0; /* checked against the output slot index */
    case EXPECT_ADD_K:  return a + add_k;
    case EXPECT_SUM:
    default:            return a + b + 1u;
    }
}

static uint32_t input_a(unsigned i)
{
    const bool mixed = expect_mode == EXPECT_CMPLT || expect_mode == EXPECT_SELECT;
    return mixed && (i & 1u) ? 0x30000u + i * 0x11u : 0x1000u + i * 0x11u;
}

static uint32_t input_b(unsigned i)
{
    const bool mixed = expect_mode == EXPECT_CMPLT || expect_mode == EXPECT_SELECT;
    return mixed && (i & 1u) ? 0x2000u + i * 0x7u : 0x20000u + i * 0x7u;
}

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
    if (argc < 4 || argc > 7) {
        printf("usage: vk-compute-live <icd.so> <shader.spv> <local_size_x>"
               " [mode] [required_subgroup_size] [workgroups_x]\n");
        return 2;
    }
    if (argc >= 5 && argv[4][0] == 0x2b) {   /* "+N" */
        expect_mode = EXPECT_ADD_K;
        add_k = (uint32_t)strtoul(argv[4] + 1, NULL, 0);
    } else if (argc >= 5) {
        unsigned m;
        bool found = false;
        for (m = 0; m < sizeof(modes) / sizeof(modes[0]); m++)
            if (!strcmp(argv[4], modes[m].name)) { expect_mode = modes[m].mode; found = true; break; }
        if (!found) { printf("unknown expect mode %s\n", argv[4]); return 2; }
    }
    LANES = (unsigned)strtoul(argv[3], NULL, 0);
    if (!LANES || LANES > MAX_LANES) { printf("lanes=%u out_of_range\n", LANES); return 2; }
    if (argc >= 7) GROUPS = (unsigned)strtoul(argv[6], NULL, 0);
    if (!GROUPS || GROUPS > WORDS) { printf("groups=%u out_of_range\n", GROUPS); return 2; }
    /* Optional: pin the subgroup size. Without it RADV picks wave32 for a
     * workgroup of 32 invocations or fewer, which is a legitimate driver
     * choice and one the Quasar emitter cannot honour. Passing 64 here is
     * what separates "the workgroup is small" from "the wave is 32 lanes":
     * they are different questions and the matrix has to ask them apart. */
    if (argc >= 6) required_subgroup = (unsigned)strtoul(argv[5], NULL, 0);
    printf("live_local_size_x=%u required_subgroup=%u workgroups_x=%u expect=%s\n",
           LANES, required_subgroup, GROUPS, argc >= 5 ? argv[4] : "sum");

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
    /* Pinning the subgroup size needs VK_EXT_subgroup_size_control and its
     * feature bit. Only requested when the caller asked for a specific size,
     * so the default path stays exactly the one already proven. */
    const char *dev_exts[] = {VK_EXT_SUBGROUP_SIZE_CONTROL_EXTENSION_NAME};
    VkPhysicalDeviceSubgroupSizeControlFeaturesEXT ssc = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_SIZE_CONTROL_FEATURES_EXT,
        .subgroupSizeControl = VK_TRUE, .computeFullSubgroups = VK_FALSE};
    VkDeviceCreateInfo dci = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
                              .queueCreateInfoCount = 1, .pQueueCreateInfos = &dq};
    if (required_subgroup) {
        dci.pNext = &ssc;
        dci.enabledExtensionCount = 1;
        dci.ppEnabledExtensionNames = dev_exts;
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
    VkBuffer buf[NBUF];
    VkDeviceMemory mem[NBUF];
    uint32_t *host[NBUF];
    for (unsigned b = 0; b < NBUF; b++) {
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

    /* Seed A and B with distinct per-lane values from different ranges, so a
     * program that mixed up the two loads, or reused one register for both,
     * produces a visibly wrong sum rather than a plausible one. */
    for (unsigned i = 0; i < WORDS; i++)
        for (unsigned b = 0; b < NBUF; b++) host[b][i] = GUARD;
    for (unsigned i = 0; i < LANES; i++) {
        host[0][i] = input_a(i);
        host[1][i] = input_b(i);
    }

    VkDescriptorSetLayoutBinding bind[NBUF];
    for (unsigned i = 0; i < NBUF; i++)
        bind[i] = (VkDescriptorSetLayoutBinding){
            .binding = i, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
            .descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT};
    VkDescriptorSetLayoutCreateInfo dslci = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = NBUF, .pBindings = bind};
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

    VkPipelineShaderStageRequiredSubgroupSizeCreateInfoEXT rss = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_REQUIRED_SUBGROUP_SIZE_CREATE_INFO_EXT,
        .requiredSubgroupSize = required_subgroup};
    VkComputePipelineCreateInfo cpci = {
        .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                  .pNext = required_subgroup ? (const void *)&rss : NULL,
                  .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = sm, .pName = "main"},
        .layout = pl};
    VkPipeline pipe;
    /* This is the call that must reach the Quasar compiler. */
    CHECK(DFN(vkCreateComputePipelines)(dev, VK_NULL_HANDLE, 1, &cpci, NULL, &pipe),
          "vkCreateComputePipelines");

    VkDescriptorPoolSize ps = {.type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .descriptorCount = NBUF};
    VkDescriptorPoolCreateInfo dpci = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
                                       .maxSets = 1, .poolSizeCount = 1, .pPoolSizes = &ps};
    VkDescriptorPool dp;
    CHECK(DFN(vkCreateDescriptorPool)(dev, &dpci, NULL, &dp), "vkCreateDescriptorPool");
    VkDescriptorSetAllocateInfo dsai = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
                                        .descriptorPool = dp, .descriptorSetCount = 1,
                                        .pSetLayouts = &dsl};
    VkDescriptorSet ds;
    CHECK(DFN(vkAllocateDescriptorSets)(dev, &dsai, &ds), "vkAllocateDescriptorSets");

    VkDescriptorBufferInfo dbi[NBUF];
    for (unsigned i = 0; i < NBUF; i++)
        dbi[i] = (VkDescriptorBufferInfo){.buffer = buf[i], .offset = 0, .range = size};
    VkWriteDescriptorSet w[NBUF];
    for (unsigned i = 0; i < NBUF; i++)
        w[i] = (VkWriteDescriptorSet){.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                                      .dstSet = ds, .dstBinding = i, .descriptorCount = 1,
                                      .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                                      .pBufferInfo = &dbi[i]};
    DFN(vkUpdateDescriptorSets)(dev, NBUF, w, 0, NULL);
    printf("descriptors_written bindings=%u\n", NBUF);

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
    DFN(vkCmdDispatch)(cb, GROUPS, 1, 1);
    CHECK(DFN(vkEndCommandBuffer)(cb), "vkEndCommandBuffer");
    printf("command_buffer_recorded dispatch=%ux1x1 local_size_x=%u\n", GROUPS, LANES);

    VkSubmitInfo si = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1,
                       .pCommandBuffers = &cb};
    CHECK(DFN(vkQueueSubmit)(queue, 1, &si, VK_NULL_HANDLE), "vkQueueSubmit");
    CHECK(DFN(vkQueueWaitIdle)(queue), "vkQueueWaitIdle");

    /* Readback. The CPU never computes the result during the run, only
     * compares afterwards: C[i] must be A[i] + B[i] + 1. */
    unsigned wrong = 0, guards = 0;
    const unsigned outputs = expect_mode == EXPECT_WGID ? GROUPS : LANES;
    for (unsigned i = 0; i < outputs; i++) {
        const uint32_t want = expect_mode == EXPECT_WGID ? i + 1u :
                              expected(host[0][i], host[1][i]);
        if (host[2][i] != want) {
            if (wrong < 6)
                printf("lane=%u got=%08x want=%08x a=%08x b=%08x\n",
                       i, host[2][i], want, host[0][i], host[1][i]);
            wrong++;
        }
    }
    /* Guards past the seeded inputs and past the output range. */
    for (unsigned i = LANES; i < WORDS; i++)
        for (unsigned b = 0; b < 2; b++)
            if (host[b][i] != GUARD) {
                if (guards < 4)
                    printf("guard buf=%u index=%u=%08x\n", b, i, host[b][i]);
                guards++;
            }
    for (unsigned i = outputs; i < WORDS; i++)
        if (host[2][i] != GUARD) {
            if (guards < 4) printf("guard buf=2 index=%u=%08x\n", i, host[2][i]);
            guards++;
        }
    /* Both inputs must come back unmodified. */
    for (unsigned i = 0; i < LANES; i++) {
        if (host[0][i] != input_a(i)) guards++;
        if (host[1][i] != input_b(i)) guards++;
    }
    printf("readback lanes=%u wrong=%u guard_violations=%u out_first=%08x out_last=%08x\n",
           outputs, wrong, guards, host[2][0], host[2][outputs - 1]);

    DFN(vkDestroyCommandPool)(dev, pool, NULL);
    DFN(vkDestroyDescriptorPool)(dev, dp, NULL);
    DFN(vkDestroyPipeline)(dev, pipe, NULL);
    DFN(vkDestroyShaderModule)(dev, sm, NULL);
    DFN(vkDestroyPipelineLayout)(dev, pl, NULL);
    DFN(vkDestroyDescriptorSetLayout)(dev, dsl, NULL);
    for (unsigned b = 0; b < NBUF; b++) {
        DFN(vkUnmapMemory)(dev, mem[b]);
        DFN(vkDestroyBuffer)(dev, buf[b], NULL);
        DFN(vkFreeMemory)(dev, mem[b], NULL);
    }
    DFN(vkDestroyDevice)(dev, NULL);
    IFN(inst, vkDestroyInstance)(inst, NULL);
    free(spirv);

    if (wrong || guards) {
        printf("vk_compute_live=FAIL local_size_x=%u wrong=%u guards=%u\n",
               LANES, wrong, guards);
        return 1;
    }
    printf("vk_compute_live=PASS local_size_x=%u outputs_checked=%u\n", LANES, outputs);
    return 0;
}
