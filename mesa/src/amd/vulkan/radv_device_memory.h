/*
 * Copyright © 2016 Red Hat.
 * Copyright © 2016 Bas Nieuwenhuizen
 *
 * based in part on anv driver which is:
 * Copyright © 2015 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef RADV_DEVICE_MEMORY_H
#define RADV_DEVICE_MEMORY_H

#include "vk_device_memory.h"

#include "radv_android.h"

struct radv_device;

struct radv_device_memory {
   struct vk_device_memory vk;

   /* QUASAR process-local identity; never used for Vulkan handle semantics. */
   uint64_t quasar_id;
   uint32_t quasar_memory_type_index;
   struct radeon_winsys_bo *bo;
   /* Additional AHardwareBuffer planes in separate dma-bufs. */
   struct radeon_winsys_bo *ahb_plane_bo[2];
   /* for dedicated allocations */
   struct radv_image *image;
   struct radv_buffer *buffer;
   uint32_t heap_index;
   uint64_t alloc_size;
   void *map;
   /* Compatibility for applications that map the same allocation more than once. */
   uint32_t xclipse_map_count;
   /* enum radv_xclipse_mem_category of a dedicated allocation, for RADV_XCLIPSE_MEM_LOG */
   uint8_t xclipse_mem_category;
};

VK_DEFINE_NONDISP_HANDLE_CASTS(radv_device_memory, vk.base, VkDeviceMemory, VK_OBJECT_TYPE_DEVICE_MEMORY)

void radv_free_memory(struct radv_device *device, const VkAllocationCallbacks *pAllocator,
                      struct radv_device_memory *mem);

VkResult radv_alloc_memory(struct radv_device *device, const VkMemoryAllocateInfo *pAllocateInfo,
                           const VkAllocationCallbacks *pAllocator, VkDeviceMemory *pMem, bool is_internal);

struct radv_image;
struct radv_buffer;
void radv_xclipse_mem_image_bound(struct radv_device *device, const struct radv_image *image, int64_t sign,
                                  uint64_t size);
void radv_xclipse_mem_tick(struct radv_device *device);
void radv_xclipse_mem_sparse_image(struct radv_device *device, const struct radv_image *image, int64_t sign);
void radv_xclipse_mem_bo(struct radv_device *device, int64_t delta);
void radv_xclipse_mem_internal_bo(struct radv_device *device, const struct vk_object_base *object, uint64_t size,
                                  uint32_t domain, uint32_t flags);
void radv_xclipse_mem_created(struct radv_device *device, const struct radv_image *image, const struct radv_buffer *buffer);

#endif /* RADV_DEVICE_MEMORY_H */
