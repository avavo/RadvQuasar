/* SPDX-License-Identifier: MIT */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#define QUASAR_IMAGE_MEMORY_NO_MAIN
#include "vk-image-memory-probe.c"
#pragma clang diagnostic pop
#include <pthread.h>
#include <stdatomic.h>
#include "inflight_sample_spv.h"

#define SAMPLE_FUNCTIONS(X) X(vkCreateComputePipelines) X(vkCmdDispatch) X(vkDestroyShaderModule) \
    X(vkDestroyDescriptorPool) X(vkDestroyDescriptorSetLayout) X(vkDestroyPipelineLayout)
#define SAMPLE_DECLARE(name) static PFN_##name name;
SAMPLE_FUNCTIONS(SAMPLE_DECLARE)

static VkDescriptorSetLayout sample_layout;
static VkPipelineLayout sample_pipeline_layout;
static VkPipeline sample_pipeline;
static VkDescriptorPool sample_pool;
static VkSampler sample_sampler;

typedef struct {
    Img image;
    Buf source, readback, sampled;
    VkCommandBuffer command;
    VkFence fence;
    uint8_t *allocation_map;
    uint64_t prefix, payload, source_bytes;
    unsigned block_bytes;
} Job;

static atomic_bool watching_done;
static uint64_t sampled_gpu_peak, sampled_rss_peak, sampled_swap_peak, memory_samples;
static unsigned gpu_samples;

static void create_sampling(void)
{
    VkDescriptorSetLayoutBinding bindings[] = {
        {.binding = 0, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = 1,
         .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT},
        {.binding = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .descriptorCount = 1,
         .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT}};
    VkDescriptorSetLayoutCreateInfo layout_info = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = 2, .pBindings = bindings};
    VKC(vkCreateDescriptorSetLayout(dev, &layout_info, NULL, &sample_layout));
    VkPushConstantRange range = {.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT, .size = 8};
    VkPipelineLayoutCreateInfo pipeline_layout = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1, .pSetLayouts = &sample_layout, .pushConstantRangeCount = 1, .pPushConstantRanges = &range};
    VKC(vkCreatePipelineLayout(dev, &pipeline_layout, NULL, &sample_pipeline_layout));
    VkShaderModuleCreateInfo shader_info = {.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = sizeof(inflight_sample_spv), .pCode = inflight_sample_spv};
    VkShaderModule module;
    VKC(vkCreateShaderModule(dev, &shader_info, NULL, &module));
    VkComputePipelineCreateInfo pipeline_info = {.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = module, .pName = "main"}, .layout = sample_pipeline_layout};
    VKC(vkCreateComputePipelines(dev, VK_NULL_HANDLE, 1, &pipeline_info, NULL, &sample_pipeline));
    vkDestroyShaderModule(dev, module, NULL);
    VkDescriptorPoolSize sizes[] = {{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 12}, {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 12}};
    VkDescriptorPoolCreateInfo pool_info = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets = 12, .poolSizeCount = 2, .pPoolSizes = sizes};
    VKC(vkCreateDescriptorPool(dev, &pool_info, NULL, &sample_pool));
    sample_sampler = smp_simple(VK_FILTER_NEAREST);
}

static uint64_t process_field(const char *field)
{
    FILE *file = fopen("/proc/self/status", "r");
    if (!file) exit(2);
    char line[256], key[64];
    unsigned long long value;
    uint64_t result = 0;
    while (fgets(line, sizeof(line), file))
        if (sscanf(line, "%63s %llu kB", key, &value) == 2 && !strcmp(key, field)) {
            result = value * 1024;
            break;
        }
    fclose(file);
    return result;
}

static uint64_t gpu_usage(void)
{
    PFN_vkGetPhysicalDeviceMemoryProperties2 query =
        (PFN_vkGetPhysicalDeviceMemoryProperties2)gipa(inst, "vkGetPhysicalDeviceMemoryProperties2");
    if (!query) exit(2);
    VkPhysicalDeviceMemoryBudgetPropertiesEXT budget = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_BUDGET_PROPERTIES_EXT};
    VkPhysicalDeviceMemoryProperties2 properties = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_PROPERTIES_2, .pNext = &budget};
    query(phys, &properties);
    uint64_t bytes = 0;
    for (unsigned i = 0; i < properties.memoryProperties.memoryHeapCount; i++) bytes += budget.heapUsage[i];
    return bytes;
}

static void *memory_watch(void *unused)
{
    (void)unused;
    do {
        FILE *file = fopen("/sys/kernel/gpu/mem_info", "r");
        if (file) {
            char line[256];
            int pid;
            unsigned long long bytes;
            uint64_t sum = 0;
            bool found = false;
            while (fgets(line, sizeof(line), file))
                if (sscanf(line, "pid: %d %llu", &pid, &bytes) == 2 && pid == getpid()) {
                    sum += bytes;
                    found = true;
                }
            fclose(file);
            if (found) {
                gpu_samples++;
                if (sum > sampled_gpu_peak) sampled_gpu_peak = sum;
            }
        }
        uint64_t rss = process_field("VmRSS:"), swap = process_field("VmSwap:");
        if (rss > sampled_rss_peak) sampled_rss_peak = rss;
        if (swap > sampled_swap_peak) sampled_swap_peak = swap;
        memory_samples++;
        usleep(10000);
    } while (!atomic_load(&watching_done));
    return NULL;
}

static uint32_t random_word(uint32_t *state)
{
    uint32_t value = *state;
    value ^= value << 13; value ^= value >> 17; value ^= value << 5;
    return *state = value;
}

static Job create_job(unsigned index, VkFormat format, unsigned side, unsigned levels, unsigned layers)
{
    Job job = {.image = {.fmt = format, .w = side, .h = side, .d = 1, .mips = levels,
        .layers = layers, .samples = VK_SAMPLE_COUNT_1_BIT, .aspect = VK_IMAGE_ASPECT_COLOR_BIT}};
    VkImageCreateInfo image_info = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_2D, .format = format, .extent = {side, side, 1},
        .mipLevels = levels, .arrayLayers = layers, .samples = VK_SAMPLE_COUNT_1_BIT,
        .tiling = VK_IMAGE_TILING_OPTIMAL, .usage = U_TEX | VK_IMAGE_USAGE_TRANSFER_SRC_BIT};
    VKC(vkCreateImage(dev, &image_info, NULL, &job.image.img));
    VkMemoryRequirements requirements;
    vkGetImageMemoryRequirements(dev, job.image.img, &requirements);
    job.prefix = requirements.alignment;
    job.payload = requirements.size;
    requirements.size += job.prefix + 4096;
    job.image.mem = mem_alloc(requirements, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    VKC(vkBindImageMemory(dev, job.image.img, job.image.mem, job.prefix));
    VKC(vkMapMemory(dev, job.image.mem, 0, VK_WHOLE_SIZE, 0, (void **)&job.allocation_map));
    memset(job.allocation_map, 0xa5, job.prefix);
    memset(job.allocation_map + job.prefix + job.payload, 0xa5, 4096);
    job.block_bytes = format == VK_FORMAT_BC4_UNORM_BLOCK ? 8 : 16;
    VkBufferImageCopy regions[16];
    VkDeviceSize bytes = 0;
    for (unsigned level = 0; level < levels; level++) {
        unsigned size = mipdim(side, level);
        regions[level] = (VkBufferImageCopy){.bufferOffset = 256 + bytes,
            .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, level, 0, layers}, .imageExtent = {size, size, 1}};
        bytes += (VkDeviceSize)((size + 3) / 4) * ((size + 3) / 4) * job.block_bytes * layers;
    }
    job.source_bytes = bytes;
    job.source = buf_new(bytes + 512, 0);
    memset(job.source.map, 0xa5, bytes + 512);
    const unsigned modes[] = {0, 1, 2, 6, 10, 14, 18, 22, 26, 30, 3, 7, 11, 15};
    uint32_t seed = 0x9e3779b9u ^ (index * 71 + 1);
    for (uint64_t block = 0; block < bytes / job.block_bytes; block++) {
        uint8_t *data = job.source.map + 256 + block * job.block_bytes;
        for (unsigned word = 0; word < job.block_bytes / 4; word++) {
            uint32_t value = random_word(&seed);
            memcpy(data + word * 4, &value, 4);
        }
        if (format == VK_FORMAT_BC6H_UFLOAT_BLOCK || format == VK_FORMAT_BC6H_SFLOAT_BLOCK)
            data[0] = (data[0] & 0xe0) | modes[block % ARRAY_LEN(modes)];
        if (format == VK_FORMAT_BC7_UNORM_BLOCK || format == VK_FORMAT_BC7_SRGB_BLOCK) {
            unsigned mode = block & 7;
            data[0] = (data[0] & ~((1u << (mode + 1)) - 1)) | (1u << mode);
        }
    }
    job.readback = buf_new(512 + levels * layers * 16, 0);
    memset(job.readback.map, 0xa5, job.readback.size);
    job.command = cb_begin();
    barrier(job.command, &job.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    vkCmdCopyBufferToImage(job.command, job.source.buf, job.image.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, levels, regions);
    barrier(job.command, &job.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    VkBufferImageCopy reads[128];
    for (unsigned level = 0; level < levels; level++) {
        const unsigned size = mipdim(side, level);
        for (unsigned layer = 0; layer < layers; layer++) {
            const unsigned region = level * layers + layer;
            reads[region] = (VkBufferImageCopy){.bufferOffset = 256 + region * 16,
                .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, level, layer, 1},
                .imageExtent = {size < 4 ? size : 4, size < 4 ? size : 4, 1}};
        }
    }
    vkCmdCopyImageToBuffer(job.command, job.image.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
        job.readback.buf, levels * layers, reads);
    barrier(job.command, &job.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    VkImageViewCreateInfo view_info = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = job.image.img, .viewType = VK_IMAGE_VIEW_TYPE_2D_ARRAY, .format = format,
        .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, levels, 0, layers}};
    VKC(vkCreateImageView(dev, &view_info, NULL, &job.image.view));
    const unsigned sample_bytes = levels * layers * 8 * 16;
    job.sampled = buf_new(sample_bytes + 512, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    memset(job.sampled.map, 0xa5, job.sampled.size);
    VkDescriptorSetAllocateInfo set_info = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = sample_pool, .descriptorSetCount = 1, .pSetLayouts = &sample_layout};
    VkDescriptorSet set;
    VKC(vkAllocateDescriptorSets(dev, &set_info, &set));
    VkDescriptorImageInfo image_descriptor = {.sampler = sample_sampler, .imageView = job.image.view,
        .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkDescriptorBufferInfo buffer_descriptor = {.buffer = job.sampled.buf, .offset = 256, .range = sample_bytes};
    VkWriteDescriptorSet writes[] = {
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = set, .dstBinding = 0, .descriptorCount = 1,
         .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &image_descriptor},
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = set, .dstBinding = 1, .descriptorCount = 1,
         .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &buffer_descriptor}};
    vkUpdateDescriptorSets(dev, 2, writes, 0, NULL);
    vkCmdBindPipeline(job.command, VK_PIPELINE_BIND_POINT_COMPUTE, sample_pipeline);
    vkCmdBindDescriptorSets(job.command, VK_PIPELINE_BIND_POINT_COMPUTE, sample_pipeline_layout, 0, 1, &set, 0, NULL);
    const uint32_t parameters[] = {levels, layers};
    vkCmdPushConstants(job.command, sample_pipeline_layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(parameters), parameters);
    vkCmdDispatch(job.command, (levels * layers * 8 + 31) / 32, 1, 1);
    VkMemoryBarrier host = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT, .dstAccessMask = VK_ACCESS_HOST_READ_BIT};
    vkCmdPipelineBarrier(job.command, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_HOST_BIT,
        0, 1, &host, 0, NULL, 0, NULL);
    VKC(vkEndCommandBuffer(job.command));
    VkFenceCreateInfo fence_info = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VKC(vkCreateFence(dev, &fence_info, NULL, &job.fence));
    VkSubmitInfo submit = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
        .commandBufferCount = 1, .pCommandBuffers = &job.command};
    VKC(vkQueueSubmit(queue, 1, &submit, job.fence));
    return job;
}

static uint64_t retire_job(Job *job, uint64_t *guards)
{
    VKC(vkWaitForFences(dev, 1, &job->fence, VK_TRUE, UINT64_C(15000000000)));
    uint64_t bad = 0;
    for (uint64_t i = 0; i < job->prefix; i++) bad += job->allocation_map[i] != 0xa5;
    for (unsigned i = 0; i < 4096; i++) bad += job->allocation_map[job->prefix + job->payload + i] != 0xa5;
    *guards += job->prefix + 4096;
    for (unsigned i = 0; i < 256; i++) {
        bad += job->source.map[i] != 0xa5 || job->source.map[256 + job->source_bytes + i] != 0xa5;
        *guards += 2;
    }
    uint64_t hash = UINT64_C(14695981039346656037);
    const unsigned end = 256 + job->image.mips * job->image.layers * 16;
    for (unsigned i = 0; i < job->readback.size; i++) {
        if (i >= 256 && i < end && ((i - 256) % 16) < job->block_bytes)
            hash = (hash ^ job->readback.map[i]) * UINT64_C(1099511628211);
        else { bad += job->readback.map[i] != 0xa5; ++*guards; }
    }
    for (unsigned i = 0; i < job->sampled.size; i++) {
        if (i >= 256 && i < job->sampled.size - 256)
            hash = (hash ^ job->sampled.map[i]) * UINT64_C(1099511628211);
        else { bad += job->sampled.map[i] != 0xa5; ++*guards; }
    }
    if (bad) { printf("INFLIGHT result=FAIL guard_violations=%llu\n", (unsigned long long)bad); exit(1); }
    vkDestroyFence(dev, job->fence, NULL);
    vkFreeCommandBuffers(dev, cpool, 1, &job->command);
    vkUnmapMemory(dev, job->image.mem);
    drop_image(&job->image);
    drop_buffer(&job->source);
    drop_buffer(&job->readback);
    drop_buffer(&job->sampled);
    return hash;
}

#ifndef QUASAR_INFLIGHT_NO_MAIN
int main(int argc, char **argv)
{
    if (argc != 7) return 2;
    const unsigned side = strtoul(argv[2], NULL, 10), rounds = strtoul(argv[3], NULL, 10);
    const unsigned slots = strtoul(argv[4], NULL, 10), levels = strtoul(argv[5], NULL, 10), layers = strtoul(argv[6], NULL, 10);
    if (side < 32 || side > 2048 || rounds < 5 || rounds > 64 || !slots || slots > 12 ||
        !levels || levels > 8 || (side >> (levels - 1)) == 0 || !layers || layers > 4) return 2;
    setvbuf(stdout, NULL, _IONBF, 0);
    pthread_t watcher;
    if (pthread_create(&watcher, NULL, memory_watch, NULL)) return 2;
    init_vulkan(argv[1]);
#define LOAD_EXTRA(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n); if (!n) return 2;
    EXTRA_FUNCS(LOAD_EXTRA)
    SAMPLE_FUNCTIONS(LOAD_EXTRA)
#undef LOAD_EXTRA
    create_sampling();
    const VkFormat formats[] = {VK_FORMAT_BC4_UNORM_BLOCK, VK_FORMAT_BC5_UNORM_BLOCK,
        VK_FORMAT_BC6H_UFLOAT_BLOCK, VK_FORMAT_BC6H_SFLOAT_BLOCK, VK_FORMAT_BC7_UNORM_BLOCK, VK_FORMAT_BC7_SRGB_BLOCK};
    uint64_t reference[12] = {0}, guards = 0, gpu_base = 0, cpu_base = 0, gpu_final = 0, cpu_final = 0;
    uint64_t gpu_live_peak = 0, gpu_tail_peak = 0, cpu_tail_peak = 0;
    for (unsigned round = 0; round < rounds; round++) {
        Job jobs[12];
        for (unsigned i = 0; i < slots; i++) {
            jobs[i] = create_job(i, formats[i % ARRAY_LEN(formats)], side, levels, layers);
            uint64_t live = gpu_usage();
            if (live > gpu_live_peak) gpu_live_peak = live;
        }
        for (unsigned i = 0; i < slots; i++) {
            uint64_t hash = retire_job(&jobs[i], &guards);
            if (round && reference[i] != hash) {
                printf("INFLIGHT result=FAIL unstable_readback=1 round=%u slot=%u\n", round, i);
                return 1;
            }
            reference[i] = hash;
        }
        VKC(vkResetDescriptorPool(dev, sample_pool, 0));
        gpu_final = gpu_usage();
        cpu_final = process_field("VmRSS:") + process_field("VmSwap:");
        if (round == 3) { gpu_base = gpu_final; cpu_base = cpu_final; }
        if (round >= 3) {
            if (gpu_final > gpu_tail_peak) gpu_tail_peak = gpu_final;
            if (cpu_final > cpu_tail_peak) cpu_tail_peak = cpu_final;
        }
        printf("INFLIGHT_CYCLE round=%u gpu_released=%llu cpu_resident_swap=%llu\n", round,
            (unsigned long long)gpu_final, (unsigned long long)cpu_final);
    }
    atomic_store(&watching_done, true);
    pthread_join(watcher, NULL);
    bool bounded = gpu_tail_peak <= gpu_base + (UINT64_C(8) << 20) && cpu_tail_peak <= cpu_base + (UINT64_C(32) << 20);
    printf("INFLIGHT result=%s rounds=%u slots=%u side=%u levels=%u layers=%u textures=%u subresources=%u guard_bytes=%llu "
        "gpu_base=%llu gpu_last=%llu gpu_tail_peak=%llu gpu_live_sampled_peak=%llu gpu_watch_peak=%llu "
        "cpu_base=%llu cpu_last=%llu cpu_tail_peak=%llu rss_watch_peak=%llu swap_watch_peak=%llu "
        "hwm=%llu memory_samples=%llu gpu_samples=%u readback_stable=1 native_sampled_values=%u\n",
        bounded ? "PASS" : "GROWTH", rounds, slots, side, levels, layers, rounds * slots, rounds * slots * levels * layers,
        (unsigned long long)guards, (unsigned long long)gpu_base, (unsigned long long)gpu_final,
        (unsigned long long)gpu_tail_peak, (unsigned long long)gpu_live_peak, (unsigned long long)sampled_gpu_peak,
        (unsigned long long)cpu_base, (unsigned long long)cpu_final, (unsigned long long)cpu_tail_peak,
        (unsigned long long)sampled_rss_peak, (unsigned long long)sampled_swap_peak,
        (unsigned long long)process_field("VmHWM:"), (unsigned long long)memory_samples, gpu_samples,
        rounds * slots * levels * layers * 8);
    vkDestroySampler(dev, sample_sampler, NULL);
    vkDestroyDescriptorPool(dev, sample_pool, NULL);
    vkDestroyPipeline(dev, sample_pipeline, NULL);
    vkDestroyPipelineLayout(dev, sample_pipeline_layout, NULL);
    vkDestroyDescriptorSetLayout(dev, sample_layout, NULL);
    vkDestroyDevice(dev, NULL);
    return bounded ? 0 : 1;
}
#endif
