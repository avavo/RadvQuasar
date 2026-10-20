/* SPDX-License-Identifier: MIT */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#define QUASAR_INFLIGHT_NO_MAIN
#include "vk-bcn-inflight-memory-probe.c"
#pragma clang diagnostic pop
#include <time.h>

typedef struct {
    unsigned index;
    VkFormat format;
    VkCommandPool pool;
    VkCommandBuffer command;
    Img image;
    Buf source, readback;
    uint64_t record_ns;
} Prepare;

static pthread_barrier_t start_recording;

static uint64_t now_ns(void)
{
    struct timespec time;
    if (clock_gettime(CLOCK_MONOTONIC, &time)) exit(2);
    return (uint64_t)time.tv_sec * UINT64_C(1000000000) + time.tv_nsec;
}

static void *prepare(void *opaque)
{
    Prepare *job = opaque;
    unsigned block_bytes = job->format == VK_FORMAT_BC4_UNORM_BLOCK ? 8 : 16;
    job->source = buf_new(512 + 32 * 32 * block_bytes, 0);
    memset(job->source.map, 0xa5, job->source.size);
    memset(job->source.map + 256, 0, job->source.size - 512);
    if (job->format == VK_FORMAT_BC7_UNORM_BLOCK || job->format == VK_FORMAT_BC7_SRGB_BLOCK)
        for (unsigned i = 0; i < 32 * 32; i++) job->source.map[256 + i * 16] = 0x40;
    job->readback = buf_new(1024, 0);
    memset(job->readback.map, 0xa5, job->readback.size);
    job->image = img_new(job->format, 128, 128, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_TEX | VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
    VkCommandPoolCreateInfo pool = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .queueFamilyIndex = qfam};
    VKC(vkCreateCommandPool(dev, &pool, NULL, &job->pool));
    VkCommandBufferAllocateInfo allocation = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = job->pool, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1};
    VKC(vkAllocateCommandBuffers(dev, &allocation, &job->command));
    VkCommandBufferBeginInfo begin = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    VKC(vkBeginCommandBuffer(job->command, &begin));
    barrier(job->command, &job->image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    pthread_barrier_wait(&start_recording);
    uint64_t started = now_ns();
    VkBufferImageCopy copy = {.bufferOffset = 256,
        .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {128, 128, 1}};
    vkCmdCopyBufferToImage(job->command, job->source.buf, job->image.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
    barrier(job->command, &job->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    copy.imageExtent = (VkExtent3D){4, 4, 1};
    vkCmdCopyImageToBuffer(job->command, job->image.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, job->readback.buf, 1, &copy);
    VkMemoryBarrier host = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT, .dstAccessMask = VK_ACCESS_HOST_READ_BIT};
    vkCmdPipelineBarrier(job->command, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_HOST_BIT,
        0, 1, &host, 0, NULL, 0, NULL);
    VKC(vkEndCommandBuffer(job->command));
    job->record_ns = now_ns() - started;
    return NULL;
}

int main(int argc, char **argv)
{
    if (argc != 4) return 2;
    unsigned count = strtoul(argv[2], NULL, 10);
    if (!count || count > 8) return 2;
    const VkFormat formats[] = {VK_FORMAT_BC4_UNORM_BLOCK, VK_FORMAT_BC5_UNORM_BLOCK,
        VK_FORMAT_BC6H_UFLOAT_BLOCK, VK_FORMAT_BC6H_SFLOAT_BLOCK, VK_FORMAT_BC7_UNORM_BLOCK, VK_FORMAT_BC7_SRGB_BLOCK};
    VkFormat selected = !strcmp(argv[3], "bc4") ? formats[0] : !strcmp(argv[3], "bc5") ? formats[1] :
        !strcmp(argv[3], "bc6") ? formats[2] : !strcmp(argv[3], "bc7") ? formats[4] : VK_FORMAT_UNDEFINED;
    if (selected == VK_FORMAT_UNDEFINED && strcmp(argv[3], "mixed")) return 2;
    setvbuf(stdout, NULL, _IONBF, 0);
    pthread_t watcher;
    if (pthread_create(&watcher, NULL, memory_watch, NULL)) return 2;
    init_vulkan(argv[1]);
#define LOAD_EXTRA(name) name = (PFN_##name)vkGetDeviceProcAddr(dev, #name); if (!name) return 2;
    EXTRA_FUNCS(LOAD_EXTRA)
#undef LOAD_EXTRA
    PFN_vkDestroyCommandPool destroy_pool = (PFN_vkDestroyCommandPool)vkGetDeviceProcAddr(dev, "vkDestroyCommandPool");
    if (!destroy_pool || pthread_barrier_init(&start_recording, NULL, count)) return 2;
    Prepare jobs[8] = {0};
    pthread_t threads[8];
    uint64_t started = now_ns();
    for (unsigned i = 0; i < count; i++) {
        jobs[i].index = i;
        jobs[i].format = selected == VK_FORMAT_UNDEFINED ? formats[i % ARRAY_LEN(formats)] : selected;
        if (pthread_create(&threads[i], NULL, prepare, &jobs[i])) return 2;
    }
    for (unsigned i = 0; i < count; i++) pthread_join(threads[i], NULL);
    uint64_t record_ns = now_ns() - started;
    VkCommandBuffer commands[8];
    for (unsigned i = 0; i < count; i++) {
        commands[i] = jobs[i].command;
        printf("PREPARE_THREAD index=%u format=%u record_ns=%llu\n", i, jobs[i].format, (unsigned long long)jobs[i].record_ns);
    }
    VkFenceCreateInfo fence_info = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VkFence fence;
    VKC(vkCreateFence(dev, &fence_info, NULL, &fence));
    VkSubmitInfo submit = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = count, .pCommandBuffers = commands};
    VKC(vkQueueSubmit(queue, 1, &submit, fence));
    VKC(vkWaitForFences(dev, 1, &fence, VK_TRUE, UINT64_C(15000000000)));
    vkDestroyFence(dev, fence, NULL);
    uint64_t bad = 0, guard_bytes = 0;
    for (unsigned i = 0; i < count; i++) {
        Prepare *job = &jobs[i];
        unsigned block_bytes = job->format == VK_FORMAT_BC4_UNORM_BLOCK ? 8 : 16;
        unsigned changed = 0;
        uint64_t hash = UINT64_C(14695981039346656037);
        for (unsigned byte = 0; byte < job->readback.size; byte++) {
            if (byte >= 256 && byte < 256 + block_bytes) {
                changed += job->readback.map[byte] != 0xa5;
                hash = (hash ^ job->readback.map[byte]) * UINT64_C(1099511628211);
            }
            else { bad += job->readback.map[byte] != 0xa5; guard_bytes++; }
        }
        printf("PREPARE_READBACK index=%u hash=%016llx\n", i, (unsigned long long)hash);
        if (!changed) { printf("PARALLEL result=FAIL unchanged_readback=1\n"); return 1; }
        for (unsigned byte = 0; byte < 256; byte++) {
            bad += job->source.map[byte] != 0xa5 || job->source.map[job->source.size - 256 + byte] != 0xa5;
            guard_bytes += 2;
        }
        destroy_pool(dev, job->pool, NULL);
        drop_image(&job->image);
        drop_buffer(&job->source);
        drop_buffer(&job->readback);
    }
    pthread_barrier_destroy(&start_recording);
    atomic_store(&watching_done, true);
    pthread_join(watcher, NULL);
    printf("PARALLEL result=%s threads=%u record_ns=%llu guard_bytes=%llu guard_violations=%llu "
        "rss_watch_peak=%llu swap_watch_peak=%llu hwm=%llu rss_after=%llu gpu_after=%llu memory_samples=%llu\n",
        bad ? "FAIL" : "PASS", count, (unsigned long long)record_ns, (unsigned long long)guard_bytes,
        (unsigned long long)bad, (unsigned long long)sampled_rss_peak, (unsigned long long)sampled_swap_peak,
        (unsigned long long)process_field("VmHWM:"), (unsigned long long)process_field("VmRSS:"),
        (unsigned long long)gpu_usage(), (unsigned long long)memory_samples);
    vkDestroyDevice(dev, NULL);
    return bad ? 1 : 0;
}
