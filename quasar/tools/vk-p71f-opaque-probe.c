#include <stdbool.h>
#define main quasar_legacy_ahb_main
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#include "../docs/level2-20260929/tools/vk_ahb_probe.c"
#pragma clang diagnostic pop
#undef main

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc < 2 || argc > 3) return 2;
    bool roundtrip = argc == 3 && !strcmp(argv[2], "native-dma");
    VkExternalMemoryHandleTypeFlagBits handle_type = roundtrip ?
        VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT : VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT;
    if (load_driver("--lib", argv[1]) || init_vulkan()) return 1;
    if (!have_extfd) return 3;
    const size_t size = 65536, guard = 256;
    VkExternalMemoryBufferCreateInfo external = {
        .sType = VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_BUFFER_CREATE_INFO,
        .handleTypes = handle_type,
    };
    VkBufferCreateInfo bi = {
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .pNext = &external,
        .size = size, .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
    };
    VkBuffer buffer;
    if (vkCreateBuffer(dev, &bi, NULL, &buffer)) return 1;
    VkMemoryRequirements mr;
    vkGetBufferMemoryRequirements(dev, buffer, &mr);
    uint32_t index = find_type(mr.memoryTypeBits,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, 0);
    if (index == UINT32_MAX) return 3;
    VkMemoryDedicatedAllocateInfo dedicated = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO, .buffer = buffer,
    };
    VkExportMemoryAllocateInfo ex = {
        .sType = VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO, .pNext = &dedicated,
        .handleTypes = handle_type,
    };
    VkMemoryAllocateInfo ai = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .pNext = &ex,
        .allocationSize = mr.size, .memoryTypeIndex = index,
    };
    VkDeviceMemory memory;
    if (vkAllocateMemory(dev, &ai, NULL, &memory)) return 1;
    if (vkBindBufferMemory(dev, buffer, memory, 0)) return 1;
    VkMemoryGetFdInfoKHR info = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_GET_FD_INFO_KHR, .memory = memory,
        .handleType = handle_type,
    };
    int fd = -1;
    if (vkGetMemoryFdKHR(dev, &info, &fd) || fd < 0) return 1;
    if (lseek(fd, 0, SEEK_END) < (off_t)mr.size) return 1;
    void *hole = mmap(NULL, mr.size, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (hole == MAP_FAILED) return 1;
    uint32_t *placed = mmap(hole, mr.size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED, fd, 0);
    if ((void *)placed != hole) return 1;
    void *mapped = NULL;
    if (vkMapMemory(dev, memory, 0, mr.size, 0, &mapped)) return 1;
    VkBuffer imported_buffer = VK_NULL_HANDLE;
    VkDeviceMemory imported_memory = VK_NULL_HANDLE;
    VkBuffer gpu_buffer = buffer;
    if (roundtrip) {
        VkMemoryFdPropertiesKHR properties = {.sType = VK_STRUCTURE_TYPE_MEMORY_FD_PROPERTIES_KHR};
        if (vkGetMemoryFdPropertiesKHR(dev, handle_type, fd, &properties)) return 1;
        uint32_t import_index = find_type(properties.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                                         VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_PROTECTED_BIT);
        if (import_index == UINT32_MAX) return 3;
        if (vkCreateBuffer(dev, &bi, NULL, &imported_buffer)) return 1;
        VkMemoryDedicatedAllocateInfo import_dedicated = {
            .sType = VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO, .buffer = imported_buffer,
        };
        int import_fd = dup(fd);
        if (import_fd < 0) return 1;
        VkImportMemoryFdInfoKHR import = {
            .sType = VK_STRUCTURE_TYPE_IMPORT_MEMORY_FD_INFO_KHR, .pNext = &import_dedicated,
            .handleType = handle_type, .fd = import_fd,
        };
        VkMemoryAllocateInfo import_allocate = {
            .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .pNext = &import,
            .allocationSize = mr.size, .memoryTypeIndex = import_index,
        };
        if (vkAllocateMemory(dev, &import_allocate, NULL, &imported_memory)) { close(import_fd); return 1; }
        if (vkBindBufferMemory(dev, imported_buffer, imported_memory, 0)) return 1;
        gpu_buffer = imported_buffer;
        printf("native_dma_import memoryType=%u memoryTypeBits=0x%x\n", import_index, properties.memoryTypeBits);
    }
    memset(mapped, 0xcd, size);
    cb_begin();
    vkCmdFillBuffer(cb, gpu_buffer, guard, size - 2 * guard, 0xa5a5a5a5);
    VkMemoryBarrier barrier = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT, .dstAccessMask = VK_ACCESS_HOST_READ_BIT,
    };
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT,
                         0, 1, &barrier, 0, NULL, 0, NULL);
    double ms;
    if (cb_submit_wait(&ms)) return 1;
    unsigned wrong = 0, guards = 0;
    for (size_t i = 0; i < size / 4; i++) {
        uint32_t want = i < guard / 4 || i >= (size - guard) / 4 ? 0xcdcdcdcd : 0xa5a5a5a5;
        if (placed[i] != want || ((uint32_t *)mapped)[i] != want) {
            if (want == 0xcdcdcdcd) guards++; else wrong++;
        }
    }
    VkBuffer readback;
    VkDeviceMemory readmem;
    void *readmap = NULL;
    if (mk_buffer(size, VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                  VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                  &readback, &readmem, &readmap)) return 1;
    for (size_t i = 0; i < size / 4; i++) placed[i] = (uint32_t)i * 2654435761u;
    cb_begin();
    barrier.srcAccessMask = VK_ACCESS_HOST_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_HOST_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                         0, 1, &barrier, 0, NULL, 0, NULL);
    VkBufferCopy copy = {.size = size};
    vkCmdCopyBuffer(cb, gpu_buffer, readback, 1, &copy);
    barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT,
                         0, 1, &barrier, 0, NULL, 0, NULL);
    if (cb_submit_wait(&ms)) return 1;
    for (size_t i = 0; i < size / 4; i++)
        if (((uint32_t *)readmap)[i] != (uint32_t)i * 2654435761u) wrong++;
    printf("%s=%s wrong=%u guard_violations=%u gpu_completed=1 fps_proven=0 memoryType=%u\n",
           roundtrip ? "native_dma_roundtrip" : "opaque_placed", wrong || guards ? "FAIL" : "PASS", wrong, guards, index);
    vkUnmapMemory(dev, readmem);
    vkDestroyBuffer(dev, readback, NULL);
    vkFreeMemory(dev, readmem, NULL);
    vkUnmapMemory(dev, memory);
    munmap(hole, mr.size);
    close(fd);
    if (imported_buffer) vkDestroyBuffer(dev, imported_buffer, NULL);
    if (imported_memory) vkFreeMemory(dev, imported_memory, NULL);
    vkDestroyBuffer(dev, buffer, NULL);
    vkFreeMemory(dev, memory, NULL);
    return wrong || guards ? 1 : 0;
}
