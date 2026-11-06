/* SPDX-License-Identifier: MIT
 *
 * vk-wow64-submit-probe: what a 32-bit (WoW64) DXVK game looks like to the driver behind the Winlator
 * Vulkan wrapper. For every HOST_VISIBLE allocation the wrapper emulates VK_EXT_map_memory_placed:
 * VkExportMemoryAllocateInfo{OPAQUE_FD} + vkGetMemoryFdKHR + mmap(MAP_SHARED | MAP_FIXED) of the fd.
 * On Xclipse every memory type is host visible, so all of a game's memory ends up like that.
 *
 * The probe keeps <count> such allocations alive, then
 *   1. times vkQueueSubmit of tiny command buffers that do not touch them ("plain"),
 *   2. times command buffers that each copy from 8 of them ("touch"),
 *   3. checks GPU reads and writes through a sample of them against the placed CPU mapping.
 *
 * Usage: vk-wow64-submit-probe <icd.so> [count=1000] [size_kib=256] [submits=300] [wrapper|host|plain]
 * "host" imports anonymous memory with VK_EXT_external_memory_host instead (what WoW64 winevulkan does when
 * it does not use placed maps: userptr BOs). "plain" allocates the same memory without either (what a
 * 64-bit game gets) for comparison.
 * Exit status: 0 PASS, 1 failure, 2 usage, 3 unsupported.
 */
#include <stdbool.h>
#define main quasar_legacy_ahb_main
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#pragma clang diagnostic ignored "-Wunused-function"
#include "../docs/level2-20260929/tools/vk_ahb_probe.c"
#pragma clang diagnostic pop
#undef main

struct export_alloc {
    VkBuffer buffer;
    VkDeviceMemory memory;
    int fd;
    uint32_t *cpu;
};

static uint64_t
cpu_ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t);
    return (uint64_t)t.tv_sec * 1000000000ull + (uint64_t)t.tv_nsec;
}

static uint64_t
wall_ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000ull + (uint64_t)t.tv_nsec;
}

struct submit_stats {
    double wall_us, cpu_us, max_us;
    unsigned n;
};

static VkResult
timed_submit(struct submit_stats *stats)
{
    vkEndCommandBuffer(cb);
    VkSubmitInfo si = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cb};
    const uint64_t w0 = wall_ns(), c0 = cpu_ns();
    VkResult r = vkQueueSubmit(queue, 1, &si, fence);
    const uint64_t c1 = cpu_ns(), w1 = wall_ns();
    if (r)
        return r;
    const double us = (w1 - w0) / 1000.0;
    stats->wall_us += us;
    stats->cpu_us += (c1 - c0) / 1000.0;
    if (us > stats->max_us)
        stats->max_us = us;
    stats->n++;
    r = vkWaitForFences(dev, 1, &fence, VK_TRUE, 5000000000ull);
    vkResetFences(dev, 1, &fence);
    return r;
}

static void
host_transfer_barrier(VkAccessFlags src, VkAccessFlags dst, VkPipelineStageFlags src_stage, VkPipelineStageFlags dst_stage)
{
    VkMemoryBarrier barrier = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = src, .dstAccessMask = dst};
    vkCmdPipelineBarrier(cb, src_stage, dst_stage, 0, 1, &barrier, 0, NULL, 0, NULL);
}

int
main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc < 2 || argc > 6)
        return 2;
    const unsigned count = argc > 2 ? (unsigned)strtoul(argv[2], NULL, 0) : 1000;
    const size_t size = (argc > 3 ? strtoul(argv[3], NULL, 0) : 256) * 1024;
    const unsigned submits = argc > 4 ? (unsigned)strtoul(argv[4], NULL, 0) : 300;
    const char *mode = argc > 5 ? argv[5] : "wrapper";
    const bool wrapper = !strcmp(mode, "wrapper"), host = !strcmp(mode, "host");
    if (!size || !submits)
        return 2;
    if (load_driver("--lib", argv[1]) || init_vulkan())
        return 1;
    if (wrapper && !have_extfd)
        return 3;
    PFN_vkGetMemoryHostPointerPropertiesEXT get_host_props =
        (PFN_vkGetMemoryHostPointerPropertiesEXT)vkGetDeviceProcAddr(dev, "vkGetMemoryHostPointerPropertiesEXT");
    if (host && !get_host_props)
        return 3;

    const VkExternalMemoryHandleTypeFlagBits handle_type = VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT;
    VkExternalMemoryBufferCreateInfo external = {
        .sType = VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_BUFFER_CREATE_INFO,
        .handleTypes = host ? VK_EXTERNAL_MEMORY_HANDLE_TYPE_HOST_ALLOCATION_BIT_EXT : handle_type};
    VkBufferCreateInfo bi = {
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .pNext = wrapper || host ? &external : NULL, .size = size,
        .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT};

    struct export_alloc *allocs = calloc(count ? count : 1, sizeof(*allocs));
    if (!allocs)
        return 1;
    uint8_t *hole = NULL;
    size_t stride = 0;
    uint32_t type_index = UINT32_MAX;
    const uint64_t alloc_start = wall_ns();
    for (unsigned i = 0; i < count; i++) {
        struct export_alloc *a = &allocs[i];
        a->fd = -1;
        if (vkCreateBuffer(dev, &bi, NULL, &a->buffer))
            return 1;
        VkMemoryRequirements mr;
        vkGetBufferMemoryRequirements(dev, a->buffer, &mr);
        if (!hole) {
            type_index = find_type(mr.memoryTypeBits,
                                   VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, 0);
            if (type_index == UINT32_MAX)
                return 3;
            stride = (mr.size + 65535) & ~(size_t)65535;
            hole = mmap(NULL, stride * count, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
            if (hole == MAP_FAILED)
                return 1;
        }
        VkExportMemoryAllocateInfo ex = {
            .sType = VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO, .handleTypes = handle_type};
        VkImportMemoryHostPointerInfoEXT hp = {
            .sType = VK_STRUCTURE_TYPE_IMPORT_MEMORY_HOST_POINTER_INFO_EXT,
            .handleType = VK_EXTERNAL_MEMORY_HANDLE_TYPE_HOST_ALLOCATION_BIT_EXT};
        VkMemoryAllocateInfo ai = {
            .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .pNext = wrapper ? (void *)&ex : host ? (void *)&hp : NULL,
            .allocationSize = mr.size, .memoryTypeIndex = type_index};
        if (host) {
            /* Like winevulkan: anonymous memory, imported as a host pointer, used through that pointer. */
            hp.pHostPointer = hole + (size_t)i * stride;
            if (mmap(hp.pHostPointer, stride, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) !=
                hp.pHostPointer)
                return 1;
            ai.allocationSize = stride;
            VkMemoryHostPointerPropertiesEXT props = {.sType = VK_STRUCTURE_TYPE_MEMORY_HOST_POINTER_PROPERTIES_EXT};
            if (get_host_props(dev, VK_EXTERNAL_MEMORY_HANDLE_TYPE_HOST_ALLOCATION_BIT_EXT, hp.pHostPointer, &props))
                return 1;
            ai.memoryTypeIndex = find_type(props.memoryTypeBits & mr.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT, 0);
            if (ai.memoryTypeIndex == UINT32_MAX)
                return 3;
        }
        VkResult r = vkAllocateMemory(dev, &ai, NULL, &a->memory);
        if (r) {
            printf("vkAllocateMemory #%u -> %d\n", i, r);
            return 1;
        }
        if (vkBindBufferMemory(dev, a->buffer, a->memory, 0))
            return 1;
        if (wrapper) {
            VkMemoryGetFdInfoKHR info = {
                .sType = VK_STRUCTURE_TYPE_MEMORY_GET_FD_INFO_KHR, .memory = a->memory, .handleType = handle_type};
            if (vkGetMemoryFdKHR(dev, &info, &a->fd) || a->fd < 0)
                return 1;
            void *want = hole + (size_t)i * stride;
            a->cpu = mmap(want, mr.size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED, a->fd, 0);
            if ((void *)a->cpu != want)
                return 1;
        } else if (host) {
            a->cpu = (uint32_t *)(hole + (size_t)i * stride);
        } else {
            void *map = NULL;
            if (vkMapMemory(dev, a->memory, 0, VK_WHOLE_SIZE, 0, &map))
                return 1;
            a->cpu = map;
        }
        a->cpu[0] = i;
    }
    const double alloc_ms = (wall_ns() - alloc_start) / 1e6;

    VkBuffer target, readback;
    VkDeviceMemory target_mem, readback_mem;
    void *readback_map = NULL;
    if (mk_buffer(size, VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                  VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT, &target, &target_mem, NULL) ||
        mk_buffer(size, VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                  VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &readback, &readback_mem,
                  &readback_map))
        return 1;

    /* 1. Submissions that reference none of the exported allocations. */
    struct submit_stats plain = {0};
    for (unsigned s = 0; s < submits; s++) {
        cb_begin();
        vkCmdFillBuffer(cb, target, 0, 256, s);
        if (timed_submit(&plain))
            return 1;
    }

    /* 2. Submissions that each copy 64 bytes from 8 of them. */
    struct submit_stats touch = {0};
    for (unsigned s = 0; count && s < submits; s++) {
        cb_begin();
        for (unsigned k = 0; k < 8; k++) {
            VkBufferCopy copy = {.srcOffset = 0, .dstOffset = 64 * k, .size = 64};
            vkCmdCopyBuffer(cb, allocs[(s * 8 + k) % count].buffer, target, 1, &copy);
        }
        if (timed_submit(&touch))
            return 1;
    }

    /* 3. Correctness through the CPU mapping (placed for "wrapper"): CPU pattern -> GPU copy -> readback,
     * then GPU fill -> CPU check. */
    unsigned wrong = 0, checked = 0;
    const unsigned step = count > 64 ? count / 64 : 1;
    const size_t words = size / 4;
    for (unsigned i = 0; i < count; i += step) {
        struct export_alloc *a = &allocs[i];
        for (size_t w = 0; w < words; w++)
            a->cpu[w] = (uint32_t)(w * 2654435761u) ^ i;
        cb_begin();
        host_transfer_barrier(VK_ACCESS_HOST_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT, VK_PIPELINE_STAGE_HOST_BIT,
                              VK_PIPELINE_STAGE_TRANSFER_BIT);
        VkBufferCopy copy = {.size = size};
        vkCmdCopyBuffer(cb, a->buffer, readback, 1, &copy);
        host_transfer_barrier(VK_ACCESS_TRANSFER_READ_BIT | VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_TRANSFER_WRITE_BIT,
                              VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
        vkCmdFillBuffer(cb, a->buffer, 0, size, 0xa5a5a5a5u ^ i);
        host_transfer_barrier(VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_HOST_READ_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                              VK_PIPELINE_STAGE_HOST_BIT);
        if (cb_submit_wait(NULL))
            return 1;
        const uint32_t *rb = readback_map;
        unsigned bad = 0;
        for (size_t w = 0; w < words; w++) {
            if (rb[w] != ((uint32_t)(w * 2654435761u) ^ i))
                bad++;
            if (a->cpu[w] != (0xa5a5a5a5u ^ i))
                bad++;
        }
        if (bad && wrong < 8)
            printf("allocation %u: %u wrong words\n", i, bad);
        wrong += bad != 0;
        checked++;
    }

    const double n_plain = plain.n ? plain.n : 1, n_touch = touch.n ? touch.n : 1;
    printf("wow64_submit mode=%s count=%u size_kib=%zu total_mib=%zu memory_type=%u alloc_ms=%.0f submits=%u"
           " plain_submit_avg_us=%.1f plain_submit_max_us=%.1f plain_cpu_avg_us=%.1f"
           " touch_submit_avg_us=%.1f touch_submit_max_us=%.1f touch_cpu_avg_us=%.1f check=%s bad_allocations=%u checked=%u\n",
           mode, count, size / 1024, (size_t)count * size >> 20, type_index, alloc_ms, submits,
           plain.wall_us / n_plain, plain.max_us, plain.cpu_us / n_plain, touch.wall_us / n_touch, touch.max_us,
           touch.cpu_us / n_touch, wrong ? "FAIL" : "PASS", wrong, checked);

    vkDeviceWaitIdle(dev);
    for (unsigned i = 0; i < count; i++) {
        if (wrapper) {
            if (allocs[i].fd >= 0)
                close(allocs[i].fd);
        } else if (!host) {
            vkUnmapMemory(dev, allocs[i].memory);
        }
        vkDestroyBuffer(dev, allocs[i].buffer, NULL);
        vkFreeMemory(dev, allocs[i].memory, NULL);
    }
    if (hole)
        munmap(hole, stride * count);
    vkUnmapMemory(dev, readback_mem);
    vkDestroyBuffer(dev, readback, NULL);
    vkFreeMemory(dev, readback_mem, NULL);
    vkDestroyBuffer(dev, target, NULL);
    vkFreeMemory(dev, target_mem, NULL);
    free(allocs);
    return wrong ? 1 : 0;
}
