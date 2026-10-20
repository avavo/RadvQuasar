/* SPDX-License-Identifier: MIT */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#define QUASAR_IMAGE_MEMORY_NO_MAIN
#include "vk-image-memory-probe.c"
#pragma clang diagnostic pop
#include <time.h>

static uint64_t heap_usage(void)
{
    PFN_vkGetPhysicalDeviceMemoryProperties2 query = (PFN_vkGetPhysicalDeviceMemoryProperties2)gipa(inst, "vkGetPhysicalDeviceMemoryProperties2");
    if (!query) exit(2);
    VkPhysicalDeviceMemoryBudgetPropertiesEXT budget = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_BUDGET_PROPERTIES_EXT};
    VkPhysicalDeviceMemoryProperties2 properties = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_PROPERTIES_2, .pNext = &budget};
    query(phys, &properties);
    uint64_t bytes = 0;
    for (unsigned i = 0; i < properties.memoryProperties.memoryHeapCount; ++i) bytes += budget.heapUsage[i];
    return bytes;
}

static uint64_t process_kib(const char *field)
{
    FILE *file = fopen("/proc/self/status", "r");
    if (!file) return 0;
    char line[256], name[64];
    unsigned long long kib;
    uint64_t value = 0;
    while (fgets(line, sizeof(line), file))
        if (sscanf(line, "%63s %llu kB", name, &kib) == 2 && !strcmp(name, field)) { value = kib; break; }
    fclose(file);
    return value;
}

static uint32_t random_word(uint32_t *seed)
{
    uint32_t v = *seed;
    v ^= v << 13; v ^= v >> 17; v ^= v << 5;
    return *seed = v;
}

int main(int argc, char **argv)
{
    if (argc != 5) return 2;
    const unsigned side = strtoul(argv[3], NULL, 10), rounds = strtoul(argv[4], NULL, 10);
    if ((side != 1024 && side != 2048 && side != 4096) || !rounds || rounds > 24) return 2;
    setvbuf(stdout, NULL, _IONBF, 0);
    spv_dir = argv[2];
    init_vulkan(argv[1]);
#define LOAD_EXTRA(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n); if (!n) return 2;
    EXTRA_FUNCS(LOAD_EXTRA)
#undef LOAD_EXTRA
    const VkFormat formats[] = {VK_FORMAT_BC4_UNORM_BLOCK, VK_FORMAT_BC5_UNORM_BLOCK,
        VK_FORMAT_BC6H_UFLOAT_BLOCK, VK_FORMAT_BC6H_SFLOAT_BLOCK, VK_FORMAT_BC7_UNORM_BLOCK, VK_FORMAT_BC7_SRGB_BLOCK};
    const unsigned modes[] = {0,1,2,6,10,14,18,22,26,30,3,7,11,15};
    uint64_t first = 0, last = 0, peak_released = 0, peak_live = 0;
    unsigned textures = 0, uploads = 0;
    const unsigned levels = 6;
    for (unsigned round = 0; round < rounds; ++round) {
        Img images[ARRAY_LEN(formats)];
        for (unsigned f = 0; f < ARRAY_LEN(formats); ++f) {
            const unsigned block_bytes = f == 0 ? 8 : 16;
            VkBufferImageCopy regions[levels];
            VkDeviceSize bytes = 0;
            for (unsigned l = 0; l < levels; ++l) {
                const unsigned size = side >> l;
                regions[l] = (VkBufferImageCopy){.bufferOffset = bytes,
                    .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, l, 0, 1}, .imageExtent = {size, size, 1}};
                bytes += (VkDeviceSize)((size + 3) / 4) * ((size + 3) / 4) * block_bytes;
            }
            Buf source = buf_new(bytes + 512, 0);
            memset(source.map, 0xa5, bytes + 512);
            uint32_t seed = 0x9e3779b9u ^ (round * 71 + f + 1);
            for (unsigned l = 0; l < levels; ++l) {
                const unsigned size = side >> l, blocks = ((size + 3) / 4) * ((size + 3) / 4);
                uint8_t *data = source.map + 256 + regions[l].bufferOffset;
                for (unsigned b = 0; b < blocks; ++b) {
                    for (unsigned w = 0; w < block_bytes / 4; ++w) {
                        uint32_t word = random_word(&seed);
                        memcpy(data + (size_t)b * block_bytes + w * 4, &word, 4);
                    }
                    uint8_t *block = data + (size_t)b * block_bytes;
                    if (f == 2 || f == 3) block[0] = (block[0] & 0xe0) | modes[b % ARRAY_LEN(modes)];
                    if (f >= 4) { unsigned mode = b & 7; block[0] = (block[0] & ~((1u << (mode + 1)) - 1)) | (1u << mode); }
                }
                regions[l].bufferOffset += 256;
            }
            images[f] = img_new(formats[f], side, side, levels, 1, VK_SAMPLE_COUNT_1_BIT, U_TEX);
            uint64_t live = heap_usage();
            if (live > peak_live) peak_live = live;
            VkCommandBuffer cb = cb_begin();
            barrier(cb, &images[f], VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
            vkCmdCopyBufferToImage(cb, source.buf, images[f].img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, levels, regions);
            barrier(cb, &images[f], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            finish(cb);
            live = heap_usage();
            if (live > peak_live) peak_live = live;
            unsigned guard = 0;
            for (unsigned i = 0; i < 256; ++i) guard += source.map[i] != 0xa5 || source.map[256 + bytes + i] != 0xa5;
            if (guard) { printf("texture_stream=FAIL source_guard=%u round=%u format=%u\n", guard, round, formats[f]); return 1; }
            drop_buffer(&source);
            ++textures; uploads += levels;
        }
        for (unsigned f = 0; f < ARRAY_LEN(formats); ++f) drop_image(&images[f]);
        last = heap_usage();
        if (!round) first = last;
        if (last > peak_released) peak_released = last;
        printf("texture_stream_cycle round=%u gpu_released=%llu rss_kib=%llu hwm_kib=%llu\n", round,
            (unsigned long long)last, (unsigned long long)process_kib("VmRSS:"), (unsigned long long)process_kib("VmHWM:"));
    }
    bool bounded = peak_released <= first + (UINT64_C(8) << 20);
    printf("texture_stream=%s rounds=%u textures=%u mip_uploads=%u side=%u gpu_first=%llu gpu_last=%llu gpu_released_peak=%llu gpu_live_sampled_peak=%llu rss_kib=%llu hwm_kib=%llu game_tested=0\n",
        bounded ? "PASS" : "FAIL", rounds, textures, uploads, side,
        (unsigned long long)first, (unsigned long long)last, (unsigned long long)peak_released,
        (unsigned long long)peak_live, (unsigned long long)process_kib("VmRSS:"), (unsigned long long)process_kib("VmHWM:"));
    vkDestroyDevice(dev, NULL);
    return bounded ? 0 : 1;
}
