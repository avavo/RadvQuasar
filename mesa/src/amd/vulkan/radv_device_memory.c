/*
 * Copyright © 2016 Red Hat.
 * Copyright © 2016 Bas Nieuwenhuizen
 *
 * based in part on anv driver which is:
 * Copyright © 2015 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 */

#include "radv_device_memory.h"
#include "tools/radv_debug.h"
#include "tools/radv_rmv.h"
#include "radv_android.h"
#include "radv_buffer.h"
#include "radv_entrypoints.h"
#include "radv_formats.h"
#include "radv_image.h"
#include "quasar_device_contract.h"
#include "quasar_memory_pressure.h"
#include "quasar_diagnostics.h"
#include "quasar_options.h"

#include "vk_debug_utils.h"
#include "vk_log.h"
#include "vk_enum_to_str.h"
#include "util/os_time.h"
#include "util/u_atomic.h"

#ifdef __ANDROID__
#include <android/log.h>
#define RADV_XCLIPSE_MEM_PRINT(...) __android_log_print(ANDROID_LOG_INFO, "QUASAR_MEM", __VA_ARGS__)
#else
#define RADV_XCLIPSE_MEM_PRINT(...) do { fprintf(stderr, "QUASAR_MEM: " __VA_ARGS__); fputc(10, stderr); } while (0)
#endif

static bool
radv_xclipse_mem_is_bcn(VkFormat format)
{
   return format >= VK_FORMAT_BC1_RGB_UNORM_BLOCK && format <= VK_FORMAT_BC7_SRGB_BLOCK;
}

static void
radv_xclipse_mem_add(struct radv_device *device, enum radv_xclipse_mem_category category, int64_t delta)
{
   p_atomic_add(&device->xclipse_mem[category], (uint64_t)delta);
}

void
radv_xclipse_mem_image_bound(struct radv_device *device, const struct radv_image *image, int64_t sign, uint64_t size)
{
   if (!device->xclipse_mem_log || (image->vk.create_flags & VK_IMAGE_CREATE_2_SPARSE_BINDING_BIT_KHR))
      return;
   const VkFormat format = image->vk.format;
   const enum radv_xclipse_mem_category category =
      format == VK_FORMAT_BC6H_UFLOAT_BLOCK || format == VK_FORMAT_BC6H_SFLOAT_BLOCK ? RADV_XCLIPSE_MEM_BOUND_BC6H
      : radv_xclipse_mem_is_bcn(format)                                               ? RADV_XCLIPSE_MEM_BOUND_BCN
                                                                                       : RADV_XCLIPSE_MEM_BOUND_IMAGE;
   radv_xclipse_mem_add(device, category, sign * (int64_t)size);
   if (radv_xclipse_mem_is_bcn(format)) {
      const uint64_t delta = (uint64_t)(sign * (int64_t)size);
      const uint32_t width = image->vk.extent.width;
      p_atomic_add(&device->xclipse_mem_bcn_format[format - VK_FORMAT_BC1_RGB_UNORM_BLOCK], delta);
      p_atomic_add(&device->xclipse_mem_bcn_width[width >= 4096 ? 0 : width >= 2048 ? 1 : width >= 1024 ? 2 : 3], delta);
      if (width >= 2048 && image->vk.mip_levels == 1)
         p_atomic_add(&device->xclipse_mem_bcn_single_mip, delta);
   }
}

/* Live sparse (reserved) BCn images: their memory is the app's tile heaps, not counted as bound. */
void
radv_xclipse_mem_sparse_image(struct radv_device *device, const struct radv_image *image, int64_t sign)
{
   if (!device->xclipse_mem_log || !(image->vk.create_flags & VK_IMAGE_CREATE_2_SPARSE_BINDING_BIT_KHR) ||
       !radv_xclipse_mem_is_bcn(image->vk.format))
      return;
   p_atomic_add(&device->xclipse_mem_sparse_bcn[0], (uint64_t)sign);
   p_atomic_add(&device->xclipse_mem_sparse_bcn[1], (uint64_t)(sign * (int64_t)image->size));
}

void
radv_xclipse_mem_bo(struct radv_device *device, int64_t delta)
{
   if (device->xclipse_mem_log)
      radv_xclipse_mem_add(device, RADV_XCLIPSE_MEM_ALL_BOS, delta);
}

/* Logs driver-internal BOs of 4 MiB or more with the type of the object that owns them. */
void
radv_xclipse_mem_internal_bo(struct radv_device *device, const struct vk_object_base *object, uint64_t size,
                             uint32_t domain, uint32_t flags)
{
   if (!device->xclipse_mem_verbose || size < (4ull << 20))
      return;
   RADV_XCLIPSE_MEM_PRINT("internal bo %" PRIu64 " MiB owner=%s domain=0x%x flags=0x%x all_bos=%" PRIu64 " MiB",
                          size >> 20, object ? vk_ObjectType_to_str(object->type) : "device", domain, flags,
                          p_atomic_read(&device->xclipse_mem[RADV_XCLIPSE_MEM_ALL_BOS]) >> 20);
}

/* Logs application images and buffers whose memory size is 16 MiB or more. */
void
radv_xclipse_mem_created(struct radv_device *device, const struct radv_image *image, const struct radv_buffer *buffer)
{
   if (!device->xclipse_mem_verbose)
      return;
   if (image && image->size >= (16ull << 20))
      RADV_XCLIPSE_MEM_PRINT("create image %" PRIu64 " MiB fmt=%d %ux%ux%u mips=%u layers=%u usage=0x%" PRIx64
                             " emulated_bcn=%d",
                             image->size >> 20, image->vk.format, image->vk.extent.width, image->vk.extent.height,
                             image->vk.extent.depth, image->vk.mip_levels, image->vk.array_layers,
                             (uint64_t)image->vk.usage, radv_xclipse_mem_is_bcn(image->vk.format));
   if (image && image->size >= (16ull << 20) && radv_xclipse_mem_is_bcn(image->vk.format) &&
       radv_is_format_emulated(radv_device_physical(device), image->vk.format)) {
      RADV_XCLIPSE_MEM_PRINT("BCn backing fmt=%s carrier=%s raw_layout=%" PRIu64 " carrier_layout=%" PRIu64
                             " alternate_layout=%" PRIu64 " allocation=%" PRIu64 " alias=%d carrier_only=%d dual=%d",
                             vk_Format_to_str(image->vk.format), vk_Format_to_str(image->planes[1].format),
                             (uint64_t)image->planes[0].surface.total_size, (uint64_t)image->planes[1].surface.total_size,
                             image->xclipse_bc6h_dual ? (uint64_t)image->planes[2].surface.total_size : 0,
                             (uint64_t)image->size, image->xclipse_bc_alias,
                             image->xclipse_bc7_astc_only, image->xclipse_bc6h_dual);
   }
   if (buffer && buffer->vk.size >= (16ull << 20))
      RADV_XCLIPSE_MEM_PRINT("create buffer %" PRIu64 " MiB usage=0x%" PRIx64, (uint64_t)buffer->vk.size >> 20,
                             (uint64_t)buffer->vk.usage);
}

/* QAS-03 emits opt-in, read-only AMDGPU memory activity samples. The
 * bytes-moved and eviction counters are device-wide cumulative counters;
 * they are not per-process DRAM read/write bandwidth or cache statistics. */
static bool
radv_qas03_bandwidth_trace_enabled(void)
{
   return quasar_cached_integer("RADV_XCLIPSE_BANDWIDTH_TRACE", "debug.radv_xclipse_bandwidth_trace", 10, 0) == 1;
}

static void
radv_qas03_emit_bandwidth_sample(struct radv_device *device, uint64_t timestamp_ns)
{
   struct radeon_winsys *ws = device->ws;
   const uint64_t bytes_moved = ws->query_value(ws, RADEON_NUM_BYTES_MOVED);
   const uint64_t evictions = ws->query_value(ws, RADEON_NUM_EVICTIONS);
   const uint64_t vram_usage = ws->query_value(ws, RADEON_VRAM_USAGE);
   const uint64_t gtt_usage = ws->query_value(ws, RADEON_GTT_USAGE);
   const uint64_t allocated_vram = ws->query_value(ws, RADEON_ALLOCATED_VRAM);
   const uint64_t allocated_gtt = ws->query_value(ws, RADEON_ALLOCATED_GTT);

   RADV_XCLIPSE_MEM_PRINT("QAS03_SAMPLE timestamp_ns=%" PRIu64 " bytes_moved_total=%" PRIu64
                          " evictions_total=%" PRIu64 " vram_usage_bytes=%" PRIu64
                          " gtt_usage_bytes=%" PRIu64 " allocated_vram_bytes=%" PRIu64
                          " allocated_gtt_bytes=%" PRIu64,
                          timestamp_ns, bytes_moved, evictions, vram_usage, gtt_usage,
                          allocated_vram, allocated_gtt);
}

/* Called at submit: one summary/sample interval every 10 s. */
void
radv_xclipse_mem_tick(struct radv_device *device)
{
   const bool qas03_trace = radv_qas03_bandwidth_trace_enabled();
   if (!device->xclipse_mem_log && !qas03_trace)
      return;
   const uint64_t now = os_time_get_nano();
   const uint64_t last = p_atomic_read(&device->xclipse_mem_last_ns);
   if (now - last < 10ull * 1000000000ull || p_atomic_cmpxchg(&device->xclipse_mem_last_ns, last, now) != last)
      return;
   if (qas03_trace)
      radv_qas03_emit_bandwidth_sample(device, now);
   if (!device->xclipse_mem_log)
      return;
   const uint64_t *m = device->xclipse_mem;
   const enum quasar_soc model = radv_device_physical(device)->info.xclipse_model;
   if (!device->xclipse_mem_verbose && (model == AC_XCLIPSE_530 || model == AC_XCLIPSE_920)) {
      const struct quasar_memory_snapshot system = quasar_memory_snapshot();
      RADV_XCLIPSE_MEM_PRINT("quasar: %u memory MiB allocated=%" PRIu64 " peak=%" PRIu64
              " all_bos=%" PRIu64 " bound_bc6=%" PRIu64 " bound_bcn=%" PRIu64 " bound_other=%" PRIu64
              " bc5=%" PRIu64 " bc7=%" PRIu64 " system_available=%" PRIu64 " valid=%d",
              model == AC_XCLIPSE_530 ? 530u : 920u,
              p_atomic_read(&m[RADV_XCLIPSE_MEM_ALLOCATED]) >> 20,
              p_atomic_read(&device->xclipse_mem_peak) >> 20,
              p_atomic_read(&m[RADV_XCLIPSE_MEM_ALL_BOS]) >> 20,
              p_atomic_read(&m[RADV_XCLIPSE_MEM_BOUND_BC6H]) >> 20,
              p_atomic_read(&m[RADV_XCLIPSE_MEM_BOUND_BCN]) >> 20,
              p_atomic_read(&m[RADV_XCLIPSE_MEM_BOUND_IMAGE]) >> 20,
              (p_atomic_read(&device->xclipse_mem_bcn_format[VK_FORMAT_BC5_UNORM_BLOCK - VK_FORMAT_BC1_RGB_UNORM_BLOCK]) +
               p_atomic_read(&device->xclipse_mem_bcn_format[VK_FORMAT_BC5_SNORM_BLOCK - VK_FORMAT_BC1_RGB_UNORM_BLOCK])) >> 20,
              (p_atomic_read(&device->xclipse_mem_bcn_format[VK_FORMAT_BC7_UNORM_BLOCK - VK_FORMAT_BC1_RGB_UNORM_BLOCK]) +
               p_atomic_read(&device->xclipse_mem_bcn_format[VK_FORMAT_BC7_SRGB_BLOCK - VK_FORMAT_BC1_RGB_UNORM_BLOCK])) >> 20,
              system.available >> 20, system.available_valid);
      return;
   }
   RADV_XCLIPSE_MEM_PRINT("summary MiB: allocated=%" PRIu64 " peak=%" PRIu64 " dedicated bcn=%" PRIu64 " image=%" PRIu64
                          " buffer=%" PRIu64 " | bound images bc6h=%" PRIu64 " other_bcn=%" PRIu64 " non_bcn=%" PRIu64,
                          m[RADV_XCLIPSE_MEM_ALLOCATED] >> 20, p_atomic_read(&device->xclipse_mem_peak) >> 20,
                          m[RADV_XCLIPSE_MEM_DEDICATED_BCN] >> 20, m[RADV_XCLIPSE_MEM_DEDICATED_IMAGE] >> 20,
                          m[RADV_XCLIPSE_MEM_DEDICATED_BUFFER] >> 20, m[RADV_XCLIPSE_MEM_BOUND_BC6H] >> 20,
                          m[RADV_XCLIPSE_MEM_BOUND_BCN] >> 20, m[RADV_XCLIPSE_MEM_BOUND_IMAGE] >> 20);
   char formats[256];
   int length = 0;
   static const char *const names[16] = {"bc1rgb", "bc1rgbs", "bc1", "bc1s", "bc2", "bc2s", "bc3", "bc3s",
                                         "bc4", "bc4sn", "bc5", "bc5sn", "bc6u", "bc6s", "bc7", "bc7s"};
   formats[0] = 0;
   for (unsigned i = 0; i < 16 && length < (int)sizeof(formats) - 24; i++) {
      const uint64_t mib = p_atomic_read(&device->xclipse_mem_bcn_format[i]) >> 20;
      if (mib)
         length += snprintf(formats + length, sizeof(formats) - length, " %s=%" PRIu64, names[i], mib);
   }
   RADV_XCLIPSE_MEM_PRINT("summary bound BCn MiB by format:%s", formats);
   RADV_XCLIPSE_MEM_PRINT("summary bound BCn MiB by width: >=4096=%" PRIu64 " 2048=%" PRIu64 " 1024=%" PRIu64
                          " smaller=%" PRIu64 " | >=2048 single-mip=%" PRIu64 " | sparse BCn images=%" PRIu64
                          " size=%" PRIu64 " MiB",
                          p_atomic_read(&device->xclipse_mem_bcn_width[0]) >> 20,
                          p_atomic_read(&device->xclipse_mem_bcn_width[1]) >> 20,
                          p_atomic_read(&device->xclipse_mem_bcn_width[2]) >> 20,
                          p_atomic_read(&device->xclipse_mem_bcn_width[3]) >> 20,
                          p_atomic_read(&device->xclipse_mem_bcn_single_mip) >> 20,
                          p_atomic_read(&device->xclipse_mem_sparse_bcn[0]),
                          p_atomic_read(&device->xclipse_mem_sparse_bcn[1]) >> 20);
   RADV_XCLIPSE_MEM_PRINT("summary MiB: all_bos=%" PRIu64 " driver_internal=%" PRId64,
                          m[RADV_XCLIPSE_MEM_ALL_BOS] >> 20,
                          ((int64_t)m[RADV_XCLIPSE_MEM_ALL_BOS] - (int64_t)m[RADV_XCLIPSE_MEM_ALLOCATED]) >> 20);
}

/* Counts a new application allocation and logs it when it is 16 MiB or more. */
static void
radv_xclipse_mem_allocated(struct radv_device *device, struct radv_device_memory *mem, uint32_t type_index)
{
   if (!device->xclipse_mem_log)
      return;
   enum radv_xclipse_mem_category category = RADV_XCLIPSE_MEM_ALLOCATED;
   if (mem->image)
      category = radv_xclipse_mem_is_bcn(mem->image->vk.format) ? RADV_XCLIPSE_MEM_DEDICATED_BCN
                                                                : RADV_XCLIPSE_MEM_DEDICATED_IMAGE;
   else if (mem->buffer)
      category = RADV_XCLIPSE_MEM_DEDICATED_BUFFER;
   mem->xclipse_mem_category = category + 1;
   radv_xclipse_mem_add(device, RADV_XCLIPSE_MEM_ALLOCATED, mem->alloc_size);
   if (category != RADV_XCLIPSE_MEM_ALLOCATED)
      radv_xclipse_mem_add(device, category, mem->alloc_size);
   const uint64_t total = p_atomic_read(&device->xclipse_mem[RADV_XCLIPSE_MEM_ALLOCATED]);
   uint64_t peak = p_atomic_read(&device->xclipse_mem_peak);
   while (total > peak && p_atomic_cmpxchg(&device->xclipse_mem_peak, peak, total) != peak)
      peak = p_atomic_read(&device->xclipse_mem_peak);

   if (!device->xclipse_mem_verbose || mem->alloc_size < (16ull << 20))
      return;
   if (mem->image) {
      const struct radv_image *image = mem->image;
      RADV_XCLIPSE_MEM_PRINT("alloc %" PRIu64 " MiB type=%u image fmt=%d %ux%ux%u mips=%u layers=%u usage=0x%" PRIx64
                             " emulated_bcn=%d total=%" PRIu64 " MiB",
                             mem->alloc_size >> 20, type_index, image->vk.format, image->vk.extent.width,
                             image->vk.extent.height, image->vk.extent.depth, image->vk.mip_levels,
                             image->vk.array_layers, (uint64_t)image->vk.usage,
                             radv_xclipse_mem_is_bcn(image->vk.format), total >> 20);
   } else {
      RADV_XCLIPSE_MEM_PRINT("alloc %" PRIu64 " MiB type=%u %s size=%" PRIu64 " total=%" PRIu64 " MiB",
                             mem->alloc_size >> 20, type_index, mem->buffer ? "buffer" : "heap",
                             mem->buffer ? (uint64_t)mem->buffer->vk.size : 0, total >> 20);
   }
}

void
radv_free_memory(struct radv_device *device, const VkAllocationCallbacks *pAllocator, struct radv_device_memory *mem)
{
   if (mem == NULL)
      return;

   if (mem->bo) {
      radv_va_validation_update_page(device, radv_buffer_get_va(mem->bo), mem->alloc_size, false);

      if (mem->xclipse_mem_category) {
         if (device->xclipse_mem_verbose && mem->alloc_size >= (16ull << 20))
            RADV_XCLIPSE_MEM_PRINT("free %" PRIu64 " MiB %s total=%" PRIu64 " MiB", mem->alloc_size >> 20,
                                   mem->image ? "image" : mem->buffer ? "buffer" : "heap",
                                   (p_atomic_read(&device->xclipse_mem[RADV_XCLIPSE_MEM_ALLOCATED]) - mem->alloc_size) >> 20);
         radv_xclipse_mem_add(device, RADV_XCLIPSE_MEM_ALLOCATED, -(int64_t)mem->alloc_size);
         if (mem->xclipse_mem_category - 1 != RADV_XCLIPSE_MEM_ALLOCATED)
            radv_xclipse_mem_add(device, mem->xclipse_mem_category - 1, -(int64_t)mem->alloc_size);
      }

      if (device->overallocation_disallowed) {
         mtx_lock(&device->overallocation_mutex);
         device->allocated_memory_size[mem->heap_index] -= mem->alloc_size;
         mtx_unlock(&device->overallocation_mutex);
      }

      device->ws->buffer_make_resident(device->ws, mem->bo, false);
      radv_bo_destroy(device, &mem->vk.base, mem->bo);
      mem->bo = NULL;
   }

   for (unsigned i = 0; i < ARRAY_SIZE(mem->ahb_plane_bo); ++i) {
      if (!mem->ahb_plane_bo[i])
         continue;
      device->ws->buffer_make_resident(device->ws, mem->ahb_plane_bo[i], false);
      radv_bo_destroy(device, &mem->vk.base, mem->ahb_plane_bo[i]);
   }
   radv_rmv_log_resource_destroy(device, (uint64_t)radv_device_memory_to_handle(mem));
   vk_device_memory_destroy(&device->vk, pAllocator, &mem->vk);
}

/* Bit 0 of RADV_XCLIPSE_SUBMIT_RESIDENT / debug.quasar.submit_resident (Xclipse 940 only; the amdgpu
 * winsys reads and logs the knob, radv_amdgpu_winsys_create). OFF by default (default 2): memory
 * exported only as OPAQUE_FD (not WSI, not implicitly synced) is then kept out of the BO lists. That is
 * not safe on sgpu, because these GEM_CREATE BOs are on the sgpu swap list and nothing re-validates a
 * swapped-out BO that no CS lists; it is kept only as a diagnostic.
 *
 * Every Xclipse memory type is host visible, so when Wine uses VK_EXT_map_memory_placed in a WoW64
 * process the Winlator wrapper emulates it for EVERY allocation (OPAQUE_FD export + mmap MAP_FIXED of
 * the fd below 4 GB), and all of that memory is listed and validated on every vkQueueSubmit. */
static bool
radv_xclipse_export_resident(const struct radv_physical_device *pdev, VkExternalMemoryHandleTypeFlags types)
{
   static int mode = -1;

   if (pdev->info.xclipse_model != AC_XCLIPSE_940)
      return false;

   int m = p_atomic_read(&mode);
   if (m < 0) {
      m = quasar_option_integer("RADV_XCLIPSE_SUBMIT_RESIDENT", "debug.quasar.submit_resident", 0, 2, NULL);
      p_atomic_set(&mode, m < 0 ? 2 : m);
      m = p_atomic_read(&mode);
   }

   return (m & 1) && types == VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT;
}

VkResult
radv_alloc_memory(struct radv_device *device, const VkMemoryAllocateInfo *pAllocateInfo,
                  const VkAllocationCallbacks *pAllocator, VkDeviceMemory *pMem, bool is_internal)
{
   const struct radv_physical_device *pdev = radv_device_physical(device);
   struct radv_device_memory *mem;
   VkResult result;
   enum radeon_bo_domain domain;
   uint32_t flags = 0;

   assert(pAllocateInfo->sType == VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO);

   const VkImportMemoryFdInfoKHR *import_info = vk_find_struct_const(pAllocateInfo->pNext, IMPORT_MEMORY_FD_INFO_KHR);
   const VkMemoryDedicatedAllocateInfo *dedicate_info =
      vk_find_struct_const(pAllocateInfo->pNext, MEMORY_DEDICATED_ALLOCATE_INFO);
   const VkDedicatedAllocationMemoryAllocateInfoNV *dedicate_nv =
      vk_find_struct_const(pAllocateInfo->pNext, DEDICATED_ALLOCATION_MEMORY_ALLOCATE_INFO_NV);
   const VkExportMemoryAllocateInfo *export_info =
      vk_find_struct_const(pAllocateInfo->pNext, EXPORT_MEMORY_ALLOCATE_INFO);
   const struct VkImportAndroidHardwareBufferInfoANDROID *ahb_import_info =
      vk_find_struct_const(pAllocateInfo->pNext, IMPORT_ANDROID_HARDWARE_BUFFER_INFO_ANDROID);

   const struct wsi_memory_allocate_info *wsi_info =
      vk_find_struct_const(pAllocateInfo->pNext, WSI_MEMORY_ALLOCATE_INFO_MESA);

   const VkBufferDeviceAddressAlignmentAllocateInfoVALVE *alignment_info =
      vk_find_struct_const(pAllocateInfo->pNext, BUFFER_DEVICE_ADDRESS_ALIGNMENT_ALLOCATE_INFO_VALVE);
   const VkMemoryAllocateFlagsInfo *flags_info =
      vk_find_struct_const(pAllocateInfo->pNext, MEMORY_ALLOCATE_FLAGS_INFO);
   const uint32_t requested_alignment = alignment_info ? alignment_info->alignment : 0;
   if (requested_alignment &&
       (!device->vk.enabled_features.bufferDeviceAddressAllocationAlignment ||
        !util_is_power_of_two_or_zero(requested_alignment) || requested_alignment > 65536 ||
        !flags_info || !(flags_info->flags & VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT)))
      return vk_error(device, VK_ERROR_UNKNOWN);
   if (!(pdev->memory_types_import & BITFIELD_BIT(pAllocateInfo->memoryTypeIndex))) {
      if (ahb_import_info || (import_info && import_info->handleType == VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT))
         return vk_error(device, VK_ERROR_INVALID_EXTERNAL_HANDLE);
      if (export_info &&
          (export_info->handleTypes & VK_EXTERNAL_MEMORY_HANDLE_TYPE_ANDROID_HARDWARE_BUFFER_BIT_ANDROID))
         return vk_error(device, VK_ERROR_OUT_OF_DEVICE_MEMORY);
   }

   if (pAllocateInfo->allocationSize == 0 && !ahb_import_info &&
       !(export_info &&
         (export_info->handleTypes & VK_EXTERNAL_MEMORY_HANDLE_TYPE_ANDROID_HARDWARE_BUFFER_BIT_ANDROID))) {
      /* Apparently, this is allowed */
      *pMem = VK_NULL_HANDLE;
      return VK_SUCCESS;
   }

   if (pAllocateInfo->allocationSize > radv_max_bo_size(pdev))
      return vk_error(device, VK_ERROR_OUT_OF_DEVICE_MEMORY);

   mem = vk_device_memory_create(&device->vk, pAllocateInfo, pAllocator, sizeof(*mem));
   if (mem == NULL)
      return vk_error(device, VK_ERROR_OUT_OF_HOST_MEMORY);

   mem->quasar_id = quasar_resource_id_next();
   mem->quasar_memory_type_index = pAllocateInfo->memoryTypeIndex;

   if (dedicate_info) {
      mem->image = radv_image_from_handle(dedicate_info->image);
      mem->buffer = radv_buffer_from_handle(dedicate_info->buffer);
   } else if (dedicate_nv) {
      mem->image = radv_image_from_handle(dedicate_nv->image);
      mem->buffer = radv_buffer_from_handle(dedicate_nv->buffer);
   } else {
      mem->image = NULL;
      mem->buffer = NULL;
   }

   if (wsi_info) {
      /* Even if the WSI is managing implicit-sync fencing on the dma-buf with
       * dma-buf fence import/export, RADEON_FLAG_IMPLICIT_SYNC also controls
       * whether other users of the BO (such as an X server using an
       * implicit-syncing GL driver for rendering) will respect the BO's
       * implicit sync.
       */
      if (wsi_info->implicit_sync || wsi_info->dma_buf_sync_file)
         flags |= RADEON_FLAG_IMPLICIT_SYNC;

      /* Mark the linear prime buffer (aka the destination of the prime blit
       * as uncached.
       */
      if (mem->buffer)
         flags |= RADEON_FLAG_GL2_BYPASS;
   }

   float priority_float = 0.5;
   const struct VkMemoryPriorityAllocateInfoEXT *priority_ext =
      vk_find_struct_const(pAllocateInfo->pNext, MEMORY_PRIORITY_ALLOCATE_INFO_EXT);
   if (priority_ext)
      priority_float = priority_ext->priority;

   uint64_t replay_address = 0;
   const VkMemoryOpaqueCaptureAddressAllocateInfo *replay_info =
      vk_find_struct_const(pAllocateInfo->pNext, MEMORY_OPAQUE_CAPTURE_ADDRESS_ALLOCATE_INFO);
   if (replay_info && replay_info->opaqueCaptureAddress)
      replay_address = replay_info->opaqueCaptureAddress;

   unsigned priority =
      MIN2(RADV_BO_PRIORITY_APPLICATION_MAX - 1, (int)(priority_float * RADV_BO_PRIORITY_APPLICATION_MAX));

   if (mem->vk.ahardware_buffer) {
      result = radv_import_ahb_memory(device, mem, priority);
      if (result != VK_SUCCESS)
         goto fail;
   } else if (import_info) {
      assert(import_info->handleType == VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT ||
             import_info->handleType == VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT);
      flags |= pdev->memory_flags[pAllocateInfo->memoryTypeIndex];

      result = radv_bo_from_fd(device, import_info->fd, flags, priority, mem, NULL);
      if (result != VK_SUCCESS) {
         goto fail;
      }

      /* TODO: Remove this in a few Mesa releases, once clients without modifiers support on GFX6-8
       * (Mesa < 26.3) are no longer common.
       */
      if (mem->image && mem->image->plane_count == 1 && !vk_format_is_depth_or_stencil(mem->image->vk.format) &&
          mem->image->vk.samples == 1 && mem->image->vk.tiling != VK_IMAGE_TILING_DRM_FORMAT_MODIFIER_EXT) {
         struct radeon_bo_metadata metadata;
         if (!device->ws->buffer_get_metadata(device->ws, mem->bo, &metadata)) {
            result = VK_ERROR_INVALID_EXTERNAL_HANDLE;
            goto fail;
         }

         struct radv_image_create_info create_info = {.no_metadata_planes = true, .bo_metadata = &metadata};

         /* This gives a basic ability to import radeonsi images
          * that don't have DCC. This is not guaranteed by any
          * spec and can be removed after we support modifiers. */
         result = radv_image_create_layout(device, create_info, NULL, NULL, mem->image);
         if (result != VK_SUCCESS) {
            /* The common failure path owns the imported BO. */
            goto fail;
         }
      }
   } else if (mem->vk.host_ptr) {
      result = radv_bo_from_ptr(device, mem->vk.host_ptr, pAllocateInfo->allocationSize, priority, mem, requested_alignment);
      if (result != VK_SUCCESS)
         goto fail;
   } else {
      uint64_t alloc_size = align64(pAllocateInfo->allocationSize, 4096);
      uint32_t heap_index;

      heap_index = pdev->memory_properties.memoryTypes[pAllocateInfo->memoryTypeIndex].heapIndex;
      domain = pdev->memory_domains[pAllocateInfo->memoryTypeIndex];
      flags |= pdev->memory_flags[pAllocateInfo->memoryTypeIndex];

      if (mem->vk.export_handle_types) {
         /* Setting RADEON_FLAG_GTT_WC in case the bo is spilled to GTT.  This is important when the
          * foreign queue is the display engine of iGPU.  The carveout of iGPU can be tiny and the
          * kernel driver refuses to spill without the flag.
          *
          * This covers any external memory user, including WSI.
          */
         if (domain == RADEON_DOMAIN_VRAM)
            flags |= RADEON_FLAG_GTT_WC;
         if (!wsi_info && !(flags & RADEON_FLAG_IMPLICIT_SYNC) &&
             radv_xclipse_export_resident(pdev, mem->vk.export_handle_types))
            flags |= RADEON_FLAG_XCLIPSE_SUBMIT_RESIDENT;
      } else if (!import_info) {
         /* neither export nor import */
         flags |= RADEON_FLAG_NO_INTERPROCESS_SHARING | RADEON_FLAG_PREFER_LOCAL_BO;
      }

      if (mem->vk.alloc_flags & VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_CAPTURE_REPLAY_BIT)
         flags |= RADEON_FLAG_REPLAYABLE;

      /* Only apply the workaround for BOs created by the application, not by the driver. */
      if (pdev->drirc.debug.wait_for_vm_map_updates) {
         if (pdev->info.is_virtio) {
            fprintf(stderr, "radv: Waiting for VM MAP updates isn't supported on virtio.\n");
         } else {
            flags |= RADEON_FLAG_VM_UPDATE_WAIT;
         }
      }

      /* On GFX12, DCC is transparent to the userspace driver and PTE.DCC is
       * set per buffer allocation. Only VRAM can have DCC. When the kernel
       * moves a buffer from VRAM->GTT it decompresses. When the kernel moves
       * it from GTT->VRAM it recompresses but only if WRITE_COMPRESS_DISABLE=0
       * (see DCC tiling flags).
       */
      if (pdev->info.gfx_level >= GFX12 && pdev->info.gfx12_supports_dcc_write_compress_disable &&
          domain == RADEON_DOMAIN_VRAM && (flags & RADEON_FLAG_NO_CPU_ACCESS) && !radv_is_dcc_disabled(pdev) &&
          (!mem->image || mem->image->planes[0].surface.u.gfx9.gfx12_enable_dcc)) {
         flags |= RADEON_FLAG_GFX12_ALLOW_DCC;
      }

      if (device->overallocation_disallowed) {
         uint64_t total_size = pdev->memory_properties.memoryHeaps[heap_index].size;

         mtx_lock(&device->overallocation_mutex);
         if (device->allocated_memory_size[heap_index] + alloc_size > total_size) {
            mtx_unlock(&device->overallocation_mutex);
            result = VK_ERROR_OUT_OF_DEVICE_MEMORY;
            goto fail;
         }
         device->allocated_memory_size[heap_index] += alloc_size;
         mtx_unlock(&device->overallocation_mutex);
      }

      result = radv_bo_create(device, &mem->vk.base, alloc_size, MAX2(pdev->info.max_alignment, requested_alignment), domain, flags, priority,
                              replay_address, is_internal, &mem->bo);

      if (result != VK_SUCCESS) {
         if (device->overallocation_disallowed) {
            mtx_lock(&device->overallocation_mutex);
            device->allocated_memory_size[heap_index] -= alloc_size;
            mtx_unlock(&device->overallocation_mutex);
         }
         goto fail;
      }

      mem->heap_index = heap_index;
      mem->alloc_size = alloc_size;

      if (flags & RADEON_FLAG_GFX12_ALLOW_DCC) {
         if (mem->image) {
            /* Set BO metadata (including DCC tiling flags) for dedicated
             * allocations because compressed writes are enabled and the kernel
             * requires a DCC view for recompression.
             */
            if (!radv_image_bo_set_metadata(device, mem->image, mem->bo)) {
               result = VK_ERROR_OUT_OF_HOST_MEMORY;
               goto fail;
            }
         } else {
            /* Otherwise, disable compressed writes to prevent recompression
             * when the BO is moved back to VRAM because it's not yet possible
             * to set DCC tiling flags per range for suballocations. The only
             * problem is that we will loose DCC after migration but that
             * should happen rarely.
             */
            struct radeon_bo_metadata md = {0};

            /* dcc_write_compress_disable acts like dcc_data_format=0 but it's more explicit. */
            md.u.gfx12.dcc_write_compress_disable = true;

            if (!device->ws->buffer_set_metadata(device->ws, mem->bo, &md)) {
               result = VK_ERROR_OUT_OF_HOST_MEMORY;
               goto fail;
            }
         }
      }

      if (!is_internal)
         radv_xclipse_mem_allocated(device, mem, pAllocateInfo->memoryTypeIndex);
      radv_va_validation_update_page(device, radv_buffer_get_va(mem->bo), alloc_size, true);

      /* RADV_XCLIPSE_ZERO_MEMORY (1: check and zero, 2: check only): D3D12 heaps must start zeroed and vkd3d
       * relies on the kernel for that. Reports new allocations that are not zero and clears them through a
       * CPU mapping (all Xclipse memory types are host visible).
       */
      static int zero_memory = -1;
      if (zero_memory < 0)
         zero_memory = debug_get_num_option("RADV_XCLIPSE_ZERO_MEMORY", 0);
      if (zero_memory && !is_internal && !import_info) {
         uint32_t *map = radv_buffer_map(device->ws, mem->bo);
         if (map) {
            const uint64_t words = alloc_size / 4;
            uint64_t dirty = 0, first = ~0ull;
            for (uint64_t w = 0; w < words; w += 1024) {
               if (map[w]) {
                  dirty++;
                  if (first == ~0ull)
                     first = w * 4;
               }
            }
            if (dirty)
               QUASAR_DIAG(4, "QUASAR", "memory not zeroed: size=%" PRIu64 " dirty_samples=%" PRIu64 "/%" PRIu64
                           " first=0x%" PRIx64 " value=0x%08x va=0x%" PRIx64, alloc_size, dirty, (words + 1023) / 1024,
                           first, map[first / 4], radv_buffer_get_va(mem->bo));
            if (zero_memory == 1 && dirty)
               memset(map, 0, alloc_size);
            device->ws->buffer_unmap(device->ws, mem->bo, false);
         } else {
            QUASAR_DIAG(4, "QUASAR", "memory zero check: cannot map size=%" PRIu64, alloc_size);
         }
      }
   }

   if (!wsi_info) {
      result = device->ws->buffer_make_resident(device->ws, mem->bo, true);
      if (result != VK_SUCCESS)
         goto fail;
      for (unsigned i = 0; i < ARRAY_SIZE(mem->ahb_plane_bo); ++i) {
         if (!mem->ahb_plane_bo[i])
            continue;
         result = device->ws->buffer_make_resident(device->ws, mem->ahb_plane_bo[i], true);
         if (result != VK_SUCCESS)
            goto fail;
      }
   }

   *pMem = radv_device_memory_to_handle(mem);
   QUASAR_DIAG(5, "QAS07_RESOURCE",
               "memory_alloc_success size=%" PRIu64 " bo_size=%" PRIu64 " type=%u heap=%u internal=%u resource_id=%" PRIu64,
               pAllocateInfo->allocationSize, mem->bo->size, mem->quasar_memory_type_index, mem->heap_index,
               is_internal, mem->quasar_id);
   quasar_native_resource_alloc(&device->quasar_native, mem->quasar_id, pAllocateInfo->allocationSize, mem->quasar_memory_type_index);
   radv_rmv_log_heap_create(device, *pMem, is_internal, mem->vk.alloc_flags);

   vk_device_memory_report_emit(&device->vk, result, /* is_alloc */ true, mem->vk.import_handle_type != 0,
                                result == VK_SUCCESS ? mem->bo->obj_id : 0, result == VK_SUCCESS ? mem->bo->size : 0,
                                VK_OBJECT_TYPE_DEVICE_MEMORY, (uintptr_t)mem, mem->heap_index);

   if (import_info)
      close(import_info->fd);

#if DETECT_OS_ANDROID
   if (pdev->xclipse_memory_trace && !is_internal)
      radv_xclipse_memory_trace_log(pdev,
                          "allocate memory=%p size=%llu bo_size=%llu type=%u dedicated_image=%p\n",
                          (void *)mem, (unsigned long long)pAllocateInfo->allocationSize,
                          (unsigned long long)mem->bo->size, pAllocateInfo->memoryTypeIndex,
                          (void *)mem->image);
#endif
   return VK_SUCCESS;

fail:
   vk_device_memory_report_emit(&device->vk, result, /* is_alloc */ true, mem->vk.import_handle_type != 0,
                                0 /* obj_id */, 0 /* obj_size */, VK_OBJECT_TYPE_DEVICE_MEMORY, (uintptr_t)mem,
                                mem->heap_index);
   radv_free_memory(device, pAllocator, mem);
   return result;
}

VKAPI_ATTR VkResult VKAPI_CALL
radv_AllocateMemory(VkDevice _device, const VkMemoryAllocateInfo *pAllocateInfo,
                    const VkAllocationCallbacks *pAllocator, VkDeviceMemory *pMem)
{
   VK_FROM_HANDLE(radv_device, device, _device);
   return radv_alloc_memory(device, pAllocateInfo, pAllocator, pMem, false);
}

VKAPI_ATTR void VKAPI_CALL
radv_FreeMemory(VkDevice _device, VkDeviceMemory _mem, const VkAllocationCallbacks *pAllocator)
{
   VK_FROM_HANDLE(radv_device, device, _device);
   VK_FROM_HANDLE(radv_device_memory, mem, _mem);

#if DETECT_OS_ANDROID
   if (mem && radv_device_physical(device)->xclipse_memory_trace)
      radv_xclipse_memory_trace_log(radv_device_physical(device), "free memory=%p\n", (void *)mem);
#endif
   if (mem) {
      quasar_native_resource_free(&device->quasar_native, mem->quasar_id, mem->alloc_size);
      QUASAR_DIAG(5, "QAS07_RESOURCE", "memory_free size=%" PRIu64 " bo_size=%" PRIu64 " heap=%u resource_id=%" PRIu64,
                  mem->alloc_size, mem->bo->size, mem->heap_index, mem->quasar_id);
      vk_device_memory_report_emit(&device->vk, VK_SUCCESS, /* is_alloc */ false, mem->vk.import_handle_type != 0,
                                   mem->bo->obj_id, mem->bo->size, VK_OBJECT_TYPE_DEVICE_MEMORY, (uintptr_t)mem,
                                   mem->heap_index);
   }

   radv_free_memory(device, pAllocator, mem);
}

VKAPI_ATTR VkResult VKAPI_CALL
radv_MapMemory2(VkDevice _device, const VkMemoryMapInfo *pMemoryMapInfo, void **ppData)
{
   VK_FROM_HANDLE(radv_device, device, _device);
   VK_FROM_HANDLE(radv_device_memory, mem, pMemoryMapInfo->memory);
   void *fixed_address = NULL;
   bool use_fixed_address = false;

   if (device->vk.enabled_features.memoryMapPlaced && (pMemoryMapInfo->flags & VK_MEMORY_MAP_PLACED_BIT_EXT)) {
      const VkMemoryMapPlacedInfoEXT *placed_info =
         vk_find_struct_const(pMemoryMapInfo->pNext, MEMORY_MAP_PLACED_INFO_EXT);
      if (placed_info) {
         fixed_address = placed_info->pPlacedAddress;
         use_fixed_address = true;
      }
   }

   if (mem->vk.host_ptr)
      *ppData = mem->vk.host_ptr;
   else
      *ppData = device->ws->buffer_map(device->ws, mem->bo, use_fixed_address, fixed_address);

   if (*ppData) {
      if (quasar_soc_is_supported_xclipse(radv_device_physical(device)->info.xclipse_model))
         ++mem->xclipse_map_count;
      vk_rmv_log_cpu_map(&device->vk, radv_buffer_get_va(mem->bo), false);
      *ppData = (uint8_t *)*ppData + pMemoryMapInfo->offset;
      QUASAR_DIAG(5, "QAS07_RESOURCE",
                  "memory_map_success offset=%" PRIu64 " size=%" PRIu64 " heap=%u flags=%u resource_id=%" PRIu64,
                  pMemoryMapInfo->offset, pMemoryMapInfo->size, mem->heap_index, pMemoryMapInfo->flags, mem->quasar_id);
      return VK_SUCCESS;
   }

   return vk_error(device, VK_ERROR_MEMORY_MAP_FAILED);
}

VKAPI_ATTR VkResult VKAPI_CALL
radv_UnmapMemory2(VkDevice _device, const VkMemoryUnmapInfo *pMemoryUnmapInfo)
{
   VK_FROM_HANDLE(radv_device, device, _device);
   VK_FROM_HANDLE(radv_device_memory, mem, pMemoryUnmapInfo->memory);

   if (!quasar_xclipse_map_release(radv_device_physical(device)->info.xclipse_model, &mem->xclipse_map_count)) {
      QUASAR_DIAG(5, "QAS07_RESOURCE", "memory_unmap_success heap=%u nested_map=1 resource_id=%" PRIu64,
                  mem->heap_index, mem->quasar_id);
      return VK_SUCCESS;
   }
   vk_rmv_log_cpu_map(&device->vk, radv_buffer_get_va(mem->bo), true);
   if (mem->vk.host_ptr == NULL) {
      if (!device->ws->buffer_unmap(device->ws, mem->bo, (pMemoryUnmapInfo->flags & VK_MEMORY_UNMAP_RESERVE_BIT_EXT)))
         return vk_error(device, VK_ERROR_MEMORY_MAP_FAILED);
   }

   QUASAR_DIAG(5, "QAS07_RESOURCE", "memory_unmap_success heap=%u nested_map=0 resource_id=%" PRIu64,
               mem->heap_index, mem->quasar_id);
   return VK_SUCCESS;
}

VKAPI_ATTR VkResult VKAPI_CALL
radv_FlushMappedMemoryRanges(VkDevice _device, uint32_t memoryRangeCount, const VkMappedMemoryRange *pMemoryRanges)
{
   return VK_SUCCESS;
}

VKAPI_ATTR VkResult VKAPI_CALL
radv_InvalidateMappedMemoryRanges(VkDevice _device, uint32_t memoryRangeCount, const VkMappedMemoryRange *pMemoryRanges)
{
   return VK_SUCCESS;
}

VKAPI_ATTR uint64_t VKAPI_CALL
radv_GetDeviceMemoryOpaqueCaptureAddress(VkDevice device, const VkDeviceMemoryOpaqueCaptureAddressInfo *pInfo)
{
   VK_FROM_HANDLE(radv_device_memory, mem, pInfo->memory);
   return radv_buffer_get_va(mem->bo);
}

VKAPI_ATTR void VKAPI_CALL
radv_GetDeviceMemoryCommitment(VkDevice device, VkDeviceMemory memory, VkDeviceSize *pCommittedMemoryInBytes)
{
   *pCommittedMemoryInBytes = 0;
}
