/* SPDX-License-Identifier: MIT */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#define QUASAR_IMAGE_MEMORY_NO_MAIN
#include "vk-image-memory-probe.c"
#pragma clang diagnostic pop
#include <math.h>
#include <time.h>

static PFN_vkCreateComputePipelines create_compute;
static PFN_vkCmdDispatch dispatch;
static PFN_vkCmdWriteTimestamp stamp;
static PFN_vkCmdResetQueryPool reset_queries;
static PFN_vkGetQueryPoolResults query_results;
static VkQueryPool queries;

static uint64_t now_ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000ull + t.tv_nsec;
}
typedef struct { float position[4], velocity[4]; } Particle;

static long read_gpu_setting(const char *name)
{
    char path[128];
    snprintf(path, sizeof(path), "/sys/kernel/gpu/%s", name);
    FILE *file = fopen(path, "r");
    long value = -1;
    if (file) { if (fscanf(file, "%ld", &value) != 1) value = -1; fclose(file); }
    return value;
}

static double middle(double *v, unsigned n)
{
    for (unsigned i = 1; i < n; ++i)
        for (unsigned j = i; j && v[j - 1] > v[j]; --j) {
            double t = v[j]; v[j] = v[j - 1]; v[j - 1] = t;
        }
    return v[n / 2];
}

static Particle seed(unsigned i)
{
    Particle p = {{(float)(i % 31) / 8, (float)(i / 31 % 29) / 8,
                   (float)(i / (31 * 29)) / 8, 1.0f}, {0, 0, 0, 0.25f}};
    return p;
}

static int run_case(unsigned count, unsigned group)
{
    unsigned shared = getenv("QUASAR_NBODY_SHARED") ? (unsigned)strtoul(getenv("QUASAR_NBODY_SHARED"), NULL, 10) : group;
    unsigned batch = getenv("QUASAR_NBODY_BATCH") ? (unsigned)strtoul(getenv("QUASAR_NBODY_BATCH"), NULL, 10) : 1;
    if (shared < group || shared > props.limits.maxComputeSharedMemorySize / 16 || count % shared)
        return 2;
    if (!batch || batch > 64) return 2;
    size_t bytes = (size_t)count * sizeof(Particle);
    Buf ssbo = buf_new(bytes + 512, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    Buf ubo = buf_new(16, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
    struct {float delta; int count;} params = {0.016f, (int)count};
    memcpy(ubo.map, &params, sizeof(params));
    VkDescriptorSet set;
    VkDescriptorSetAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = dpool, .descriptorSetCount = 1, .pSetLayouts = &dsl};
    VKC(vkAllocateDescriptorSets(dev, &ai, &set));
    VkDescriptorBufferInfo infos[2] = {{ssbo.buf, 256, bytes}, {ubo.buf, 0, 16}};
    VkWriteDescriptorSet writes[2];
    for (unsigned i = 0; i < 2; ++i)
        writes[i] = (VkWriteDescriptorSet){.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = set,
            .dstBinding = i, .descriptorCount = 1, .descriptorType = i ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER : VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
            .pBufferInfo = &infos[i]};
    vkUpdateDescriptorSets(dev, 2, writes, 0, NULL);
    uint32_t values[2] = {group, shared};
    VkSpecializationMapEntry entries[2] = {{0, 0, 4}, {1, 4, 4}};
    VkSpecializationInfo spec = {2, entries, sizeof(values), values};
    VkComputePipelineCreateInfo pi = {.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT,
            .module = shader("particle_calculate.comp"), .pName = "main", .pSpecializationInfo = &spec},
        .layout = playout};
    VkPipeline pipeline;
    uint64_t compile_begin = now_ns();
    VKC(create_compute(dev, VK_NULL_HANDLE, 1, &pi, NULL, &pipeline));
    double compile_ms = (now_ns() - compile_begin) / 1e6;
    printf("nbody_pipeline count=%u group=%u shared=%u cpu_ms=%.6f\n", count, group, shared, compile_ms);
    if (getenv("QUASAR_NBODY_COMPILE_ONLY")) {
        printf("nbody_compile=PASS count=%u group=%u shared=%u gpu_work_submitted=0\n", count, group, shared);
        vkDestroyPipeline(dev, pipeline, NULL);
        drop_buffer(&ssbo); drop_buffer(&ubo);
        VKC(vkResetDescriptorPool(dev, dpool, 0));
        return 0;
    }
    float expected[16][3] = {{0}};
    for (unsigned k = 0; k < 16; ++k) {
        Particle p = seed(k * 197u % count);
        for (unsigned j = 0; j < count; ++j) {
            if (j % shared >= group) continue;
            Particle other = seed(j);
            float dx[3], length = 0.05f;
            for (unsigned c = 0; c < 3; ++c) {dx[c] = other.position[c] - p.position[c]; length += dx[c] * dx[c];}
            float scale = 0.002f / powf(length, 0.75f);
            for (unsigned c = 0; c < 3; ++c) expected[k][c] += scale * dx[c];
        }
        for (unsigned c = 0; c < 3; ++c) expected[k][c] *= params.delta * 0.05f;
        for (unsigned c = 0; c < 3; ++c) {
            float delta = expected[k][c];
            for (unsigned iter = 1; iter < batch; ++iter) expected[k][c] += delta;
        }
    }
    double times[7];
    unsigned wrong = 0, guards = 0, modified = 0;
    for (unsigned rep = 0; rep < 8; ++rep) {
        memset(ssbo.map, 0xa5, bytes + 512);
        for (unsigned i = 0; i < count; ++i) {Particle p = seed(i); memcpy(ssbo.map + 256 + i * sizeof(p), &p, sizeof(p));}
        VkCommandBuffer cb = cb_begin();
        reset_queries(cb, queries, 0, 2);
        VkMemoryBarrier host = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_HOST_WRITE_BIT,
            .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT | VK_ACCESS_UNIFORM_READ_BIT};
        vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_HOST_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &host, 0, NULL, 0, NULL);
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
        vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, playout, 0, 1, &set, 0, NULL);
        stamp(cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, queries, 0);
        for (unsigned iter = 0; iter < batch; ++iter) {
            if (iter) {
                VkMemoryBarrier dependency = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
                    .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT,
                    .dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT};
                vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                    VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &dependency, 0, NULL, 0, NULL);
            }
            dispatch(cb, count / group, 1, 1);
        }
        stamp(cb, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, queries, 1);
        host.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT; host.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
        vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &host, 0, NULL, 0, NULL);
        finish(cb);
        uint64_t ts[2];
        VKC(query_results(dev, queries, 0, 2, sizeof(ts), ts, sizeof(uint64_t), VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT));
        double ms = (ts[1] - ts[0]) * props.limits.timestampPeriod / 1e6 / batch;
        if (rep) times[rep - 1] = ms;
        printf("nbody_sample count=%u group=%u shared=%u batch=%u rep=%u gpu_ms=%.6f gpu_clock_raw=%ld gpu_max_clock_raw=%ld\n",
            count, group, shared, batch, rep, ms, read_gpu_setting("gpu_clock"), read_gpu_setting("gpu_max_clock"));
        for (unsigned i = 0; i < count; ++i) {
            Particle initial = seed(i);
            modified += memcmp(ssbo.map + 256 + i * sizeof(Particle), initial.position, sizeof(initial.position)) != 0;
        }
        for (unsigned k = 0; k < 16; ++k) {
            Particle p; memcpy(&p, ssbo.map + 256 + (k * 197u % count) * sizeof(p), sizeof(p));
            for (unsigned c = 0; c < 3; ++c) {
                float error = fabsf(p.velocity[c] - expected[k][c]);
                if (!isfinite(p.velocity[c]) || error > 0.000001f + 0.001f * fabsf(expected[k][c])) {
                    if (!wrong) printf("nbody_mismatch particle=%u channel=%u actual=%.9g expected=%.9g\n", k * 197u % count, c, p.velocity[c], expected[k][c]);
                    ++wrong;
                }
            }
        }
        for (unsigned i = 0; i < 256; ++i) guards += ssbo.map[i] != 0xa5 || ssbo.map[256 + bytes + i] != 0xa5;
        if (wrong || guards || modified) break;
    }
    if (!(wrong || guards || modified))
        printf("nbody_bench=PASS count=%u group=%u shared=%u batch=%u gpu_ms=%.6f samples=7 reference_particles=16 wrong=0 guards=0 modified=0\n", count, group, shared, batch, middle(times, 7));
    else printf("nbody_bench=FAIL wrong=%u guards=%u modified=%u\n", wrong, guards, modified);
    vkDestroyPipeline(dev, pipeline, NULL);
    drop_buffer(&ssbo); drop_buffer(&ubo);
    VKC(vkResetDescriptorPool(dev, dpool, 0));
    return wrong || guards || modified;
}

int main(int argc, char **argv)
{
    if (argc != 3) return 2;
    setvbuf(stdout, NULL, _IONBF, 0); spv_dir = argv[2]; init_vulkan(argv[1]);
#define LOAD(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n); if (!n) return 1;
    EXTRA_FUNCS(LOAD)
    create_compute = (PFN_vkCreateComputePipelines)vkGetDeviceProcAddr(dev, "vkCreateComputePipelines");
    dispatch = (PFN_vkCmdDispatch)vkGetDeviceProcAddr(dev, "vkCmdDispatch");
    stamp = (PFN_vkCmdWriteTimestamp)vkGetDeviceProcAddr(dev, "vkCmdWriteTimestamp");
    reset_queries = (PFN_vkCmdResetQueryPool)vkGetDeviceProcAddr(dev, "vkCmdResetQueryPool");
    query_results = (PFN_vkGetQueryPoolResults)vkGetDeviceProcAddr(dev, "vkGetQueryPoolResults");
    PFN_vkCreateQueryPool create = (PFN_vkCreateQueryPool)vkGetDeviceProcAddr(dev, "vkCreateQueryPool");
    PFN_vkDestroyQueryPool destroy = (PFN_vkDestroyQueryPool)vkGetDeviceProcAddr(dev, "vkDestroyQueryPool");
    if (!create_compute || !dispatch || !stamp || !reset_queries || !query_results || !create || !destroy) return 1;
    VkQueryPoolCreateInfo qi = {.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO, .queryType = VK_QUERY_TYPE_TIMESTAMP, .queryCount = 2};
    VKC(create(dev, &qi, NULL, &queries));
    VkDescriptorSetLayoutBinding bindings[2] = {{0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL},
                                               {1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL}};
    VkDescriptorSetLayoutCreateInfo dl = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 2, .pBindings = bindings};
    VKC(vkCreateDescriptorSetLayout(dev, &dl, NULL, &dsl));
    VkPipelineLayoutCreateInfo pl = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1, .pSetLayouts = &dsl};
    VKC(vkCreatePipelineLayout(dev, &pl, NULL, &playout));
    VkDescriptorPoolSize sizes[2] = {{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 4}, {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 4}};
    VkDescriptorPoolCreateInfo dp = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 4, .poolSizeCount = 2, .pPoolSizes = sizes};
    VKC(vkCreateDescriptorPool(dev, &dp, NULL, &dpool));
    bool heavy = getenv("QUASAR_NBODY_HEAVY") != NULL;
    bool only_heavy = getenv("QUASAR_NBODY_ONLY_HEAVY") != NULL;
    int failed = 0;
    if (!only_heavy) failed = run_case(heavy ? 18432 : 4096, 128);
    if (!failed && !only_heavy) failed = run_case(heavy ? 18432 : 4096, 256);
    if (!failed) failed = run_case(heavy || only_heavy ? 36864 : 8192, 256);
    destroy(dev, queries, NULL); vkDestroyDevice(dev, NULL);
    printf("%s=%s game_tested=0\n", getenv("QUASAR_NBODY_COMPILE_ONLY") ? "nbody_compile_probe" : "nbody_throughput_probe",
           failed ? "FAIL" : "PASS");
    return failed;
}
