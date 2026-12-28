#include "quasar_device_contract.h"
#include "quasar_bo_pool.h"
#include "quasar_memory_pressure.h"
#include "quasar_options.h"
/*
 * Copyright © 2016 Red Hat.
 * Copyright © 2016 Bas Nieuwenhuizen
 *
 * based on amdgpu winsys.
 * Copyright © 2011 Marek Olšák <maraeo@gmail.com>
 * Copyright © 2015 Advanced Micro Devices, Inc.
 *
 * SPDX-License-Identifier: MIT
 */

#include <stdio.h>
#include "quasar_diagnostics.h"

#include "radv_amdgpu_bo.h"
#include "ac_cmdbuf.h"

#include <inttypes.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <pthread.h>
#include <unistd.h>
#include <xf86drm.h>
#include "drm-uapi/amdgpu_drm.h"
#include <sys/mman.h>
#include "ac_linux_drm.h"

#include "util/os_drm.h"
#include "util/os_time.h"
#include "util/u_atomic.h"
#include "util/u_math.h"
#include "util/u_memory.h"


static void radv_amdgpu_winsys_bo_destroy(struct radeon_winsys *_ws, struct radeon_winsys_bo *_bo);
static bool radv_amdgpu_winsys_bo_unmap(struct radeon_winsys *_ws, struct radeon_winsys_bo *_bo, bool replace);

static bool
quasar_bo_trace_enabled(const struct radv_amdgpu_winsys *ws)
{
   return (ws->info.xclipse_model == AC_XCLIPSE_940 ||
           ws->info.xclipse_model == AC_XCLIPSE_920) &&
          quasar_cached_integer("QUASAR_BO_TRACE", "debug.quasar_bo_trace", 10, 0) == 1;
}

/* Machlator's shader translator rejects very high buffer addresses. Prefer the
 * ordinary VA manager for unrestricted Xclipse 940, 920 and 530 allocations. Shader code,
 * descriptors and other 32-bit-window allocations must keep the hardware's
 * address32_hi window. Capture/replay must keep its original VA manager too.
 * The high manager remains the fallback if the low manager cannot allocate.
 */
static int
quasar_va_range_alloc(struct radv_amdgpu_winsys *ws, uint64_t size, uint64_t alignment,
                      uint64_t replay_address, uint64_t *va, amdgpu_va_handle *handle,
                      enum radeon_bo_flag bo_flags, uint64_t va_flags)
{
   if ((ws->info.xclipse_model == AC_XCLIPSE_940 || ws->info.xclipse_model == AC_XCLIPSE_530 ||
        ws->info.xclipse_model == AC_XCLIPSE_920) && !replay_address &&
       !(bo_flags & (RADEON_FLAG_32BIT | RADEON_FLAG_REPLAYABLE)) &&
       quasar_cached_integer("QUASAR_LOW_VA", "debug.quasar_low_va", 10, 1)) {
      int r = ac_drm_va_range_alloc(ws->dev, amdgpu_gpu_va_range_general, size, alignment,
                                    0, va, handle, va_flags & ~AMDGPU_VA_RANGE_HIGH);
      if (!r)
         return 0;
   }

   return ac_drm_va_range_alloc(ws->dev, amdgpu_gpu_va_range_general, size, alignment,
                                replay_address, va, handle, va_flags);
}

static int
radv_amdgpu_bo_va_op(struct radv_amdgpu_winsys *ws, uint32_t bo_handle, uint64_t offset, uint64_t size, uint64_t addr,
                     uint32_t bo_flags, uint64_t internal_flags, uint32_t ops)
{
   uint64_t flags = internal_flags;
   int r;

   if (bo_handle) {
      flags = AMDGPU_VM_PAGE_READABLE | AMDGPU_VM_PAGE_EXECUTABLE;

      if ((bo_flags & RADEON_FLAG_GL2_BYPASS) && ws->info.gfx_level >= GFX9)
         flags |= AMDGPU_VM_MTYPE_UC;

      if (!(bo_flags & RADEON_FLAG_READ_ONLY))
         flags |= AMDGPU_VM_PAGE_WRITEABLE;
   }

   size = align64(size, ws->info.virtual_address_alignment);

   if (ws->info.has_vm_timeline_syncobj_out && (bo_flags & RADEON_FLAG_VM_UPDATE_WAIT)) {
      /* Wait for VM MAP updates when requested instead of delaying the updates at submit time.
       * This is a workaround to mitigate application bugs like use-before-alloc. Note that there is
       * still a very short period of time where the submit could start before the VM MAP updates
       * are actually done but this is deep UB territory. Also the BO VA will be only visible to the
       * application after VM updates are done, so it should be safe in most scenarios.
       */
      assert(!ws->info.is_virtio && ops == AMDGPU_VA_OP_MAP);

      simple_mtx_lock(&ws->vm_ioctl_lock);

      uint64_t vm_timeline_point = ++ws->vm_timeline_seq_num;

      r = ac_drm_bo_va_op_raw2(ws->dev, bo_handle, offset, size, addr, flags, ops, ws->vm_timeline_syncobj,
                               vm_timeline_point, 0, 0);

      simple_mtx_unlock(&ws->vm_ioctl_lock);

      if (r)
         return r;

      r = ac_drm_cs_syncobj_timeline_wait(ws->dev, &ws->vm_timeline_syncobj, &vm_timeline_point, 1, INT64_MAX,
                                          DRM_SYNCOBJ_WAIT_FLAGS_WAIT_ALL | DRM_SYNCOBJ_WAIT_FLAGS_WAIT_FOR_SUBMIT,
                                          NULL);
   } else {
      r = ac_drm_bo_va_op_raw(ws->dev, bo_handle, offset, size, addr, flags, ops);
   }

   if (quasar_bo_trace_enabled(ws)) {
      fprintf(stderr, "QUASAR_BO_VM pid=%d ns=%" PRIu64 " op=%u handle=%u va=0x%" PRIx64
                      " size=0x%" PRIx64 " offset=0x%" PRIx64 " flags=0x%" PRIx64 " result=%d\n",
              getpid(), os_time_get_nano(), ops, bo_handle, addr, size, offset, flags, r);
      fflush(stderr);
   }
   return r;
}

static uint64_t
radv_amdgpu_canonicalize_va(uint64_t va)
{
   /* Would be less hardcoded to use addr32_hi (0xffff8000) to generate a mask,
    * but there are confusing differences between page fault reports from kernel where
    * it seems to report the top 48 bits, where addr32_hi has 47-bits. */
   return va & ((1ull << 48) - 1);
}

static uint64_t
radv_amdgpu_bo_va_size(const struct radv_amdgpu_winsys *ws, uint64_t bo_size, uint32_t flags)
{
   if (flags & RADEON_FLAG_VM_PAD_1PAGE) {
      const uint64_t va_padding = ws->info.virtual_address_alignment;
      return align64(bo_size, va_padding) + va_padding;
   }

   return bo_size;
}

static void
radv_amdgpu_log_va_op(struct radv_amdgpu_winsys *ws, struct radv_amdgpu_winsys_bo *bo, uint64_t offset, uint64_t size,
                      uint64_t virtual_va)
{
   const uint64_t timestamp = os_time_get_nano();
   uint64_t mapped_va = bo ? (bo->base.va + offset) : 0;

   if (ws->debug_log_bos) {
      struct radv_amdgpu_winsys_bo_log *bo_log = NULL;

      bo_log = calloc(1, sizeof(*bo_log));
      if (!bo_log)
         return;

      bo_log->va = virtual_va;
      bo_log->size = size;
      bo_log->timestamp = timestamp;
      bo_log->virtual_mapping = 1;
      bo_log->mapped_va = mapped_va;

      u_rwlock_wrlock(&ws->log_bo_list_lock);
      list_addtail(&bo_log->list, &ws->log_bo_list);
      u_rwlock_wrunlock(&ws->log_bo_list_lock);
   }

   if (ws->bo_history_logfile) {
      fprintf(ws->bo_history_logfile, "timestamp=%llu, VA=%.16llx-%.16llx, mapped_to=%.16llx\n", (long long)timestamp,
              (long long)radv_amdgpu_canonicalize_va(virtual_va),
              (long long)radv_amdgpu_canonicalize_va(virtual_va + size),
              (long long)radv_amdgpu_canonicalize_va(mapped_va));
      fflush(ws->bo_history_logfile);
   }
}

static uint64_t
radv_amdgpu_virtual_bo_get_low_addr(struct radv_amdgpu_winsys *ws, struct radv_amdgpu_winsys_bo *bo)
{
   return bo->base.va & ~(1ull << ws->info.address_prt_wa_control_bit);
}

static int
radv_amdgpu_virtual_bo_bind_low_null_prt(struct radv_amdgpu_winsys *ws, struct radv_amdgpu_winsys_bo *bo,
                                         uint64_t bo_offset, uint64_t bo_size, uint32_t ops)
{
   const uint64_t low_va = radv_amdgpu_virtual_bo_get_low_addr(ws, bo);
   struct radv_amdgpu_winsys_bo *wa_bo = (bo->flags & RADEON_FLAG_EMULATE_SPARSE_RESIDENCY_WRITE)
                                            ? radv_amdgpu_winsys_bo(ws->null_prt_bug.wr_bo)
                                            : radv_amdgpu_winsys_bo(ws->null_prt_bug.bo);
   uint64_t offset = 0;

   assert(util_is_aligned(bo_offset, 4096) && util_is_aligned(bo_size, 4096));

   while (bo_size > 0) {
      const uint64_t chunk_size = MIN2(bo_size, wa_bo->base.size);
      int r;

      r = radv_amdgpu_bo_va_op(ws, wa_bo->bo_handle, 0, chunk_size, low_va + bo_offset + offset, 0, 0, ops);
      if (r)
         return r;

      offset += chunk_size;
      bo_size -= chunk_size;
   }

   return 0;
}

static int
radv_amdgpu_virtual_bo_init_mapping(struct radv_amdgpu_winsys *ws, struct radv_amdgpu_winsys_bo *bo, uint64_t size)
{
   int r;

   r = radv_amdgpu_bo_va_op(ws, 0, 0, size, bo->base.va, 0, AMDGPU_VM_PAGE_PRT, AMDGPU_VA_OP_MAP);
   if (r)
      return r;

   if (bo->flags & (RADEON_FLAG_EMULATE_SPARSE_RESIDENCY | RADEON_FLAG_EMULATE_SPARSE_RESIDENCY_WRITE)) {
      /* Bind the "LOW" address space to the zero-initialized BO when it's allocated to emulate
       * residency.
       */
      r = radv_amdgpu_virtual_bo_bind_low_null_prt(ws, bo, 0, size, AMDGPU_VA_OP_MAP);
   }

   return r;
}

static int
radv_amdgpu_virtual_bo_clear_mapping(struct radv_amdgpu_winsys *ws, struct radv_amdgpu_winsys_bo *bo)
{
   int r;

   r = radv_amdgpu_bo_va_op(ws, 0, 0, bo->base.size, bo->base.va, 0, 0, AMDGPU_VA_OP_CLEAR);
   if (r)
      return r;

   if (bo->flags & (RADEON_FLAG_EMULATE_SPARSE_RESIDENCY | RADEON_FLAG_EMULATE_SPARSE_RESIDENCY_WRITE)) {
      /* Clear the "LOW" address space mapping when it's released. */
      const uint64_t low_va = radv_amdgpu_virtual_bo_get_low_addr(ws, bo);

      r = radv_amdgpu_bo_va_op(ws, 0, 0, bo->base.size, low_va, 0, 0, AMDGPU_VA_OP_CLEAR);
   }

   return r;
}

static int
radv_amdgpu_virtual_bo_map(struct radv_amdgpu_winsys *ws, struct radv_amdgpu_winsys_bo *parent, uint64_t offset,
                           uint64_t size, struct radv_amdgpu_winsys_bo *bo, uint64_t bo_offset)
{
   int r;

   r = radv_amdgpu_bo_va_op(ws, bo->bo_handle, bo_offset, size, parent->base.va + offset,
                            bo->flags & RADEON_FLAG_GL2_BYPASS, 0, AMDGPU_VA_OP_REPLACE);
   if (r)
      return r;

   if (parent->flags & (RADEON_FLAG_EMULATE_SPARSE_RESIDENCY | RADEON_FLAG_EMULATE_SPARSE_RESIDENCY_WRITE)) {
      /* Bind the "LOW" address space to the same BO. */
      const uint64_t low_va = radv_amdgpu_virtual_bo_get_low_addr(ws, parent);

      r = radv_amdgpu_bo_va_op(ws, bo->bo_handle, bo_offset, size, low_va + offset, bo->flags & RADEON_FLAG_GL2_BYPASS,
                               0, AMDGPU_VA_OP_REPLACE);
      if (r)
         return r;
   }

   radv_amdgpu_log_va_op(ws, bo, bo_offset, size, parent->base.va + offset);
   return r;
}

static int
radv_amdgpu_virtual_bo_unmap(struct radv_amdgpu_winsys *ws, struct radv_amdgpu_winsys_bo *parent, uint64_t offset,
                             uint64_t size)
{
   int r;

   r = radv_amdgpu_bo_va_op(ws, 0, 0, size, parent->base.va + offset, 0, AMDGPU_VM_PAGE_PRT, AMDGPU_VA_OP_REPLACE);
   if (r)
      return r;

   if (parent->flags & (RADEON_FLAG_EMULATE_SPARSE_RESIDENCY | RADEON_FLAG_EMULATE_SPARSE_RESIDENCY_WRITE)) {
      /* Re-bind the "LOW" address space to the zero-initialized BO when it's unmapped to emulate
       * residency.
       */
      r = radv_amdgpu_virtual_bo_bind_low_null_prt(ws, parent, offset, size, AMDGPU_VA_OP_REPLACE);
      if (r)
         return r;
   }

   radv_amdgpu_log_va_op(ws, NULL, 0, size, parent->base.va + offset);
   return r;
}

static VkResult
radv_amdgpu_winsys_bo_virtual_bind(struct radeon_winsys *_ws, struct radeon_winsys_bo *_parent, uint64_t offset,
                                   uint64_t size, struct radeon_winsys_bo *_bo, uint64_t bo_offset)
{
   struct radv_amdgpu_winsys *ws = radv_amdgpu_winsys(_ws);
   struct radv_amdgpu_winsys_bo *parent = (struct radv_amdgpu_winsys_bo *)_parent;
   struct radv_amdgpu_winsys_bo *bo = (struct radv_amdgpu_winsys_bo *)_bo;
   int r;

   assert(parent->base.is_virtual);
   assert(!bo || !bo->base.is_virtual);

   /* When the BO is NULL, AMDGPU will reset the PTE VA range to the initial state. Otherwise, it
    * will first unmap all existing VA that overlap the requested range and then map.
    */
   if (bo) {
      r = radv_amdgpu_virtual_bo_map(ws, parent, offset, size, bo, bo_offset);
   } else {
      r = radv_amdgpu_virtual_bo_unmap(ws, parent, offset, size);
   }

   if (r) {
      fprintf(stderr, "radv/amdgpu: Failed to replace a PRT VA region (%d).\n", r);
      return VK_ERROR_OUT_OF_DEVICE_MEMORY;
   }

   return VK_SUCCESS;
}

static void
radv_amdgpu_log_bo(struct radv_amdgpu_winsys *ws, struct radv_amdgpu_winsys_bo *bo, bool destroyed)
{
   const uint64_t timestamp = os_time_get_nano();

   if (quasar_bo_trace_enabled(ws)) {
      fprintf(stderr, "QUASAR_BO pid=%d ns=%" PRIu64 " event=%s handle=%u va=0x%" PRIx64
                      " size=0x%" PRIx64 " flags=0x%x virtual=%u imported=%u\n",
              getpid(), timestamp, destroyed ? "free" : "alloc", bo->bo_handle, bo->base.va,
              bo->base.size, bo->flags, bo->base.is_virtual, bo->base.imported);
      fflush(stderr);
   }

   if (ws->debug_log_bos) {
      struct radv_amdgpu_winsys_bo_log *bo_log = NULL;

      bo_log = calloc(1, sizeof(*bo_log));
      if (!bo_log)
         return;

      bo_log->va = bo->base.va;
      bo_log->size = bo->base.size;
      bo_log->timestamp = timestamp;
      bo_log->is_virtual = bo->base.is_virtual;
      bo_log->destroyed = destroyed;

      u_rwlock_wrlock(&ws->log_bo_list_lock);
      list_addtail(&bo_log->list, &ws->log_bo_list);
      u_rwlock_wrunlock(&ws->log_bo_list_lock);
   }

   if (ws->bo_history_logfile) {
      fprintf(ws->bo_history_logfile, "timestamp=%llu, VA=%.16llx-%.16llx, destroyed=%d, is_virtual=%d\n",
              (long long)timestamp, (long long)radv_amdgpu_canonicalize_va(bo->base.va),
              (long long)radv_amdgpu_canonicalize_va(bo->base.va + bo->base.size), destroyed, bo->base.is_virtual);
      fflush(ws->bo_history_logfile);
   }
}

static int
radv_amdgpu_global_bo_list_add(struct radv_amdgpu_winsys *ws, struct radv_amdgpu_winsys_bo *bo)
{
   u_rwlock_wrlock(&ws->global_bo_list.lock);
   if (bo->quasar_global_slot) {
      u_rwlock_wrunlock(&ws->global_bo_list.lock);
      return VK_SUCCESS;
   }
   if (ws->global_bo_list.count == ws->global_bo_list.capacity) {
      unsigned capacity = MAX2(4, ws->global_bo_list.capacity * 2);
      void *data = realloc(ws->global_bo_list.bos, capacity * sizeof(struct radv_amdgpu_winsys_bo *));
      if (!data) {
         u_rwlock_wrunlock(&ws->global_bo_list.lock);
         return VK_ERROR_OUT_OF_HOST_MEMORY;
      }

      ws->global_bo_list.bos = (struct radv_amdgpu_winsys_bo **)data;
      ws->global_bo_list.capacity = capacity;
   }

   if (ws->global_bo_list.packed_capacity < ws->global_bo_list.capacity) {
      void *packed = realloc(ws->global_bo_list.packed,
                            ws->global_bo_list.capacity * sizeof(struct drm_amdgpu_bo_list_entry));
      if (packed) {
         ws->global_bo_list.packed = packed;
         ws->global_bo_list.packed_capacity = ws->global_bo_list.capacity;
         for (unsigned i = 0; i < ws->global_bo_list.count; i++) {
            ws->global_bo_list.packed[i].bo_handle = ws->global_bo_list.bos[i]->bo_handle;
            ws->global_bo_list.packed[i].bo_priority = ws->global_bo_list.bos[i]->priority;
         }
      } else {
         free(ws->global_bo_list.packed);
         ws->global_bo_list.packed = NULL;
         ws->global_bo_list.packed_capacity = 0;
      }
   }
   if (ws->global_bo_list.packed) {
      ws->global_bo_list.packed[ws->global_bo_list.count].bo_handle = bo->bo_handle;
      ws->global_bo_list.packed[ws->global_bo_list.count].bo_priority = bo->priority;
   }
   ws->global_bo_list.bos[ws->global_bo_list.count++] = bo;
   bo->quasar_global_slot = ws->global_bo_list.count;
   bo->base.use_global_list = true;
   u_rwlock_wrunlock(&ws->global_bo_list.lock);
   return VK_SUCCESS;
}

static void
radv_amdgpu_global_bo_list_del(struct radv_amdgpu_winsys *ws, struct radv_amdgpu_winsys_bo *bo)
{
   /* Wait out every submission whose BO-list snapshot may name this BO. */
   u_rwlock_wrlock(&ws->quasar_inflight);
   u_rwlock_wrlock(&ws->global_bo_list.lock);
   if (bo->quasar_global_slot) {
      const unsigned i = bo->quasar_global_slot - 1;
      assert(i < ws->global_bo_list.count && ws->global_bo_list.bos[i] == bo);
      const unsigned last = --ws->global_bo_list.count;
      struct radv_amdgpu_winsys_bo *moved = ws->global_bo_list.bos[last];
      ws->global_bo_list.bos[i] = moved;
      moved->quasar_global_slot = i + 1;
      if (ws->global_bo_list.packed)
         ws->global_bo_list.packed[i] = ws->global_bo_list.packed[last];
      bo->quasar_global_slot = 0;
      bo->base.use_global_list = false;
   }
   u_rwlock_wrunlock(&ws->global_bo_list.lock);
   u_rwlock_wrunlock(&ws->quasar_inflight);
}

/* RADEON_FLAG_XCLIPSE_SUBMIT_RESIDENT BOs are kept out of most per-submit lists. */
static bool
quasar_resident_list_add(struct radv_amdgpu_winsys *ws, struct radv_amdgpu_winsys_bo *bo)
{
   u_rwlock_wrlock(&ws->global_bo_list.lock);
   if (ws->quasar_resident.count == ws->quasar_resident.capacity) {
      unsigned capacity = MAX2(16, ws->quasar_resident.capacity * 2);
      void *data = realloc(ws->quasar_resident.bos, capacity * sizeof(struct radv_amdgpu_winsys_bo *));
      if (!data) {
         u_rwlock_wrunlock(&ws->global_bo_list.lock);
         return false;
      }
      ws->quasar_resident.bos = (struct radv_amdgpu_winsys_bo **)data;
      ws->quasar_resident.capacity = capacity;
   }
   ws->quasar_resident.bos[ws->quasar_resident.count++] = bo;
   bo->quasar_resident_slot = ws->quasar_resident.count;
   /* List it in the next submission at least once (see quasar_resident.fresh). If that array cannot
    * grow, force a full re-list on the next submission instead. */
   if (ws->quasar_resident.fresh_count == ws->quasar_resident.fresh_capacity) {
      unsigned capacity = MAX2(16, ws->quasar_resident.fresh_capacity * 2);
      void *data = realloc(ws->quasar_resident.fresh, capacity * sizeof(struct radv_amdgpu_winsys_bo *));
      if (data) {
         ws->quasar_resident.fresh = (struct radv_amdgpu_winsys_bo **)data;
         ws->quasar_resident.fresh_capacity = capacity;
      }
   }
   if (ws->quasar_resident.fresh_count < ws->quasar_resident.fresh_capacity) {
      ws->quasar_resident.fresh[ws->quasar_resident.fresh_count++] = bo;
      bo->quasar_fresh_slot = ws->quasar_resident.fresh_count;
      bo->quasar_fresh_seq = ++ws->quasar_resident.fresh_seq;
   } else {
      ws->quasar_resident.last_submit_ns = 0;
   }
   u_rwlock_wrunlock(&ws->global_bo_list.lock);
   return true;
}

static void
quasar_resident_list_del(struct radv_amdgpu_winsys *ws, struct radv_amdgpu_winsys_bo *bo)
{
   u_rwlock_wrlock(&ws->quasar_inflight);
   u_rwlock_wrlock(&ws->global_bo_list.lock);
   if (bo->quasar_resident_slot) {
      const unsigned i = bo->quasar_resident_slot - 1;
      assert(i < ws->quasar_resident.count && ws->quasar_resident.bos[i] == bo);
      struct radv_amdgpu_winsys_bo *moved = ws->quasar_resident.bos[--ws->quasar_resident.count];
      ws->quasar_resident.bos[i] = moved;
      moved->quasar_resident_slot = i + 1;
      bo->quasar_resident_slot = 0;
   }
   if (bo->quasar_fresh_slot) {
      const unsigned i = bo->quasar_fresh_slot - 1;
      assert(i < ws->quasar_resident.fresh_count && ws->quasar_resident.fresh[i] == bo);
      struct radv_amdgpu_winsys_bo *moved = ws->quasar_resident.fresh[--ws->quasar_resident.fresh_count];
      ws->quasar_resident.fresh[i] = moved;
      moved->quasar_fresh_slot = i + 1;
      bo->quasar_fresh_slot = 0;
   }
   u_rwlock_wrunlock(&ws->global_bo_list.lock);
   u_rwlock_wrunlock(&ws->quasar_inflight);
}

static void
radv_amdgpu_winsys_virtual_bo_destroy(struct radeon_winsys *_ws, struct radeon_winsys_bo *_bo)
{
   struct radv_amdgpu_winsys *ws = radv_amdgpu_winsys(_ws);
   struct radv_amdgpu_winsys_bo *bo = radv_amdgpu_winsys_bo(_bo);
   int r;

   r = radv_amdgpu_virtual_bo_clear_mapping(ws, bo);
   if (r) {
      fprintf(stderr, "radv/amdgpu: Failed to clear a PRT VA region (%d).\n", r);
   }

   ac_drm_va_range_free(bo->va_handle);
   FREE(bo);
}

static bool
quasar_park_command_bo(struct radv_amdgpu_winsys *ws, struct radv_amdgpu_winsys_bo *bo)
{
   const uint32_t required = RADEON_FLAG_XCLIPSE_CACHEABLE | RADEON_FLAG_NO_INTERPROCESS_SHARING;
   const uint32_t forbidden = RADEON_FLAG_VIRTUAL | RADEON_FLAG_REPLAYABLE;
   if (bo->quasar_global_slot || bo->quasar_resident_slot ||
       !ws->quasar_pool || !quasar_bo_cache_eligible(bo->flags, required, forbidden,
                                                   bo->base.imported, bo->base.is_virtual,
                                                   bo->emulate_sparse_residency, 0))
      return false;
   uint64_t limit = quasar_memory_cache_limit(quasar_memory_snapshot());
   if (!quasar_bo_cache_fits(bo->base.size, quasar_bo_pool_bytes(ws->quasar_pool), limit))
      return false;
   if (bo->cpu_map) {
      munmap(bo->cpu_map, bo->base.size);
      bo->cpu_map = NULL;
   }
   struct quasar_bo_key key = {bo->base.size, bo->quasar_alignment, bo->flags, bo->base.initial_domain};
   return quasar_bo_pool_put(ws->quasar_pool, key, bo);
}

static bool
quasar_reuse_command_bo(struct radv_amdgpu_winsys *ws, uint64_t bytes, unsigned alignment,
                        enum radeon_bo_domain domain, uint32_t flags, uint64_t replay_address,
                        unsigned priority, struct radeon_winsys_bo **result)
{
   const uint32_t required = RADEON_FLAG_XCLIPSE_CACHEABLE | RADEON_FLAG_NO_INTERPROCESS_SHARING;
   const uint32_t forbidden = RADEON_FLAG_VIRTUAL | RADEON_FLAG_REPLAYABLE;
   if (!ws->quasar_pool || !quasar_bo_cache_eligible(flags, required, forbidden, false, false, false, replay_address))
      return false;
   domain = quasar_memory_domain(domain, ws->info.vram_size_kb != 0, RADEON_DOMAIN_VRAM, RADEON_DOMAIN_GTT);
   struct quasar_bo_key key = {bytes, alignment, flags, domain};
   struct radv_amdgpu_winsys_bo *cached = quasar_bo_pool_take(ws->quasar_pool, key);
   if (!cached)
      return false;
   cached->priority = priority;
   *result = &cached->base;
   return true;
}

static void
quasar_initialize_imported_bo(struct radeon_winsys_bo *resource, bool kernel_resident)
{
   resource->use_global_list = false;
   resource->imported = true;
   resource->is_local |= kernel_resident;
}

/* Live BO accounting by kind for the WoW64 submit trace (radv_amdgpu_cs.c). */
static void
quasar_bo_kind_add(struct radv_amdgpu_winsys *ws, struct radv_amdgpu_winsys_bo *bo, enum quasar_bo_kind kind)
{
   bo->quasar_kind = kind;
   p_atomic_inc(&ws->quasar_live[kind]);
   p_atomic_add(&ws->quasar_live_bytes[kind], bo->base.size);
}

static void
quasar_bo_kind_remove(struct radv_amdgpu_winsys *ws, struct radv_amdgpu_winsys_bo *bo)
{
   p_atomic_dec(&ws->quasar_live[bo->quasar_kind]);
   p_atomic_add(&ws->quasar_live_bytes[bo->quasar_kind], -bo->base.size);
}

void
radv_quasar_release_cached_bo(void *object, void *context)
{
   struct radv_amdgpu_winsys *ws = context;
   struct radv_amdgpu_winsys_bo *bo = object;
   bo->flags &= ~RADEON_FLAG_XCLIPSE_CACHEABLE;
   radv_amdgpu_winsys_bo_destroy(&ws->base, &bo->base);
}

static void
radv_amdgpu_winsys_bo_destroy(struct radeon_winsys *_ws, struct radeon_winsys_bo *_bo)
{
   struct radv_amdgpu_winsys *ws = radv_amdgpu_winsys(_ws);
   struct radv_amdgpu_winsys_bo *bo = radv_amdgpu_winsys_bo(_bo);

   if (quasar_park_command_bo(ws, bo))
      return;

   radv_amdgpu_log_bo(ws, bo, true);
   /* Only un-count what was counted: imports never passed through the allocate path. */
   if (bo->quasar_tracked_alloc)
      quasar_memory_track(bo->base.size, false);
   if (bo->quasar_kind == QUASAR_BOK_EXPORT_RES || bo->quasar_kind == QUASAR_BOK_USERPTR_RES)
      quasar_resident_list_del(ws, bo);
   quasar_bo_kind_remove(ws, bo);
   if (bo->quasar_global_slot)
      radv_amdgpu_global_bo_list_del(ws, bo);

   if (bo->base.is_virtual) {
      radv_amdgpu_winsys_virtual_bo_destroy(_ws, _bo);
      return;
   }

   radv_amdgpu_winsys_bo_unmap(_ws, _bo, false);

   if (ws->debug_all_bos)
      radv_amdgpu_global_bo_list_del(ws, bo);

   const uint64_t va_size = radv_amdgpu_bo_va_size(ws, bo->base.size, bo->flags);

   if (bo->flags & RADEON_FLAG_VM_PAD_1PAGE) {
      const uint64_t va_padding = ws->info.virtual_address_alignment;

      /* Unmap the VM padding separately because the ioctl can only unmap one mapping at a time. */
      radv_amdgpu_bo_va_op(ws, bo->bo_handle, 0, va_padding, bo->base.va + align64(bo->base.size, va_padding), 0, 0,
                           AMDGPU_VA_OP_UNMAP);
   }

   radv_amdgpu_bo_va_op(ws, bo->bo_handle, 0, va_size, bo->base.va, 0, 0, AMDGPU_VA_OP_UNMAP);
   ac_drm_bo_free(ws->dev, bo->bo);

   if (bo->base.initial_domain & RADEON_DOMAIN_VRAM) {
      if (bo->base.vram_no_cpu_access) {
         p_atomic_add(&ws->alloc_tracker->allocated_vram, -align64(bo->base.size, ws->info.gart_page_size));
      } else {
         p_atomic_add(&ws->alloc_tracker->allocated_vram_vis, -align64(bo->base.size, ws->info.gart_page_size));
      }
   }

   if (bo->base.initial_domain & RADEON_DOMAIN_GTT)
      p_atomic_add(&ws->alloc_tracker->allocated_gtt, -align64(bo->base.size, ws->info.gart_page_size));
   if (ws->info.xclipse_model == AC_XCLIPSE_940 && (bo->flags & RADEON_FLAG_ENCRYPTED))
      p_atomic_add(&ws->alloc_tracker->allocated_secure, -align64(bo->base.size, ws->info.gart_page_size));

   ac_drm_va_range_free(bo->va_handle);
   FREE(bo);
}

static VkResult
radv_amdgpu_init_null_prt_bo(struct radv_amdgpu_winsys *ws)
{
   VkResult result = VK_SUCCESS;

   if (p_atomic_read(&ws->null_prt_bug.bo))
      return result;

   simple_mtx_lock(&ws->null_prt_bug.lock);
   if (!ws->null_prt_bug.bo) {
      struct radeon_winsys_bo *bo;

      /* Create a zero-allocated 8MiB BO that will be used to map partially resident sparse buffers
       * at creation or when explicitly unmapped.
       */
      result = ws->base.buffer_create(&ws->base, 8 * 1024 * 1024 /* 8MiB */, 4096, RADEON_DOMAIN_VRAM,
                                      RADEON_FLAG_NO_CPU_ACCESS | RADEON_FLAG_READ_ONLY |
                                         RADEON_FLAG_NO_INTERPROCESS_SHARING | RADEON_FLAG_PREFER_LOCAL_BO,
                                      RADV_BO_PRIORITY_VIRTUAL, 0, &bo);
      if (result != VK_SUCCESS) {
         simple_mtx_unlock(&ws->null_prt_bug.lock);
         return result;
      }

      p_atomic_set(&ws->null_prt_bug.bo, bo);
   }
   simple_mtx_unlock(&ws->null_prt_bug.lock);

   return result;
}

static VkResult
radv_amdgpu_init_null_prt_wr_bo(struct radv_amdgpu_winsys *ws)
{
   VkResult result = VK_SUCCESS;

   if (p_atomic_read(&ws->null_prt_bug.wr_bo))
      return result;

   simple_mtx_lock(&ws->null_prt_bug.lock);
   if (!ws->null_prt_bug.wr_bo) {
      struct radeon_winsys_bo *bo;

      /* Create a 8MiB writeable BO that will be used to map partially resident sparse buffers
       * at creation or when explicitly unmapped.
       */
      result = ws->base.buffer_create(
         &ws->base, 8 * 1024 * 1024 /* 8MiB */, 4096, RADEON_DOMAIN_VRAM,
         RADEON_FLAG_NO_CPU_ACCESS | RADEON_FLAG_NO_INTERPROCESS_SHARING | RADEON_FLAG_PREFER_LOCAL_BO,
         RADV_BO_PRIORITY_VIRTUAL, 0, &bo);
      if (result != VK_SUCCESS) {
         simple_mtx_unlock(&ws->null_prt_bug.lock);
         return result;
      }

      p_atomic_set(&ws->null_prt_bug.wr_bo, bo);
   }
   simple_mtx_unlock(&ws->null_prt_bug.lock);

   return result;
}

static VkResult
radv_amdgpu_winsys_virtual_bo_create(struct radeon_winsys *_ws, uint64_t size, unsigned alignment,
                                     enum radeon_bo_flag flags, uint64_t replay_address,
                                     struct radeon_winsys_bo **out_bo)
{
   struct radv_amdgpu_winsys *ws = radv_amdgpu_winsys(_ws);
   struct radv_amdgpu_winsys_bo *bo;
   uint64_t va = 0;
   amdgpu_va_handle va_handle;
   int r;
   VkResult result = VK_SUCCESS;

   /* Just be robust for callers that might use NULL-ness for determining if things should be freed.
    */
   *out_bo = NULL;

   bo = CALLOC_STRUCT(radv_amdgpu_winsys_bo);
   if (!bo) {
      return VK_ERROR_OUT_OF_HOST_MEMORY;
   }

   unsigned virt_alignment = alignment;
   if (size >= ws->info.pte_fragment_size)
      virt_alignment = MAX2(virt_alignment, ws->info.pte_fragment_size);

   assert(!replay_address || (flags & RADEON_FLAG_REPLAYABLE));

   if (flags & (RADEON_FLAG_EMULATE_SPARSE_RESIDENCY | RADEON_FLAG_EMULATE_SPARSE_RESIDENCY_WRITE))
      replay_address &= ~(1ull << ws->info.address_prt_wa_control_bit);

   const uint64_t va_flags = AMDGPU_VA_RANGE_HIGH | (flags & RADEON_FLAG_32BIT ? AMDGPU_VA_RANGE_32_BIT : 0) |
                             (flags & RADEON_FLAG_REPLAYABLE ? AMDGPU_VA_RANGE_REPLAYABLE : 0);
   const uint64_t va_gap_size = ws->debug_vm ? MAX2(4 * virt_alignment, 64 * 1024) : 0;

   r = quasar_va_range_alloc(ws, size + va_gap_size, virt_alignment, replay_address,
                             &va, &va_handle, flags, va_flags);
   if (r) {
      result = replay_address ? VK_ERROR_INVALID_OPAQUE_CAPTURE_ADDRESS : VK_ERROR_OUT_OF_DEVICE_MEMORY;
      goto error_va_alloc;
   }

   if ((flags & RADEON_FLAG_32BIT) && !quasar_va32_contains(va, size, ws->info.address32_hi)) {
      QUASAR_TRACE("address32 allocation rejected va=%llx size=%llu upper=%x",
                   (unsigned long long)va, (unsigned long long)size, ws->info.address32_hi);
      ac_drm_va_range_free(va_handle);
      result = replay_address ? VK_ERROR_INVALID_OPAQUE_CAPTURE_ADDRESS : VK_ERROR_OUT_OF_DEVICE_MEMORY;
      goto error_va_alloc;
   }
   bo->base.va = va;
   bo->base.size = size;
   bo->va_handle = va_handle;
   bo->base.is_virtual = true;
   bo->flags = flags;

   if (flags & RADEON_FLAG_EMULATE_SPARSE_RESIDENCY) {
      result = radv_amdgpu_init_null_prt_bo(ws);
      if (result != VK_SUCCESS) {
         fprintf(stderr, "radv/amdgpu: Failed to allocate the BO for the NULL PRT workaround.\n");
         goto error_ranges_alloc;
      }

      bo->base.va |= 1ull << ws->info.address_prt_wa_control_bit;
   } else if (flags & RADEON_FLAG_EMULATE_SPARSE_RESIDENCY_WRITE) {
      result = radv_amdgpu_init_null_prt_wr_bo(ws);
      if (result != VK_SUCCESS) {
         fprintf(stderr, "radv/amdgpu: Failed to allocate the write BO for the NULL PRT workaround.\n");
         goto error_ranges_alloc;
      }

      bo->base.va |= 1ull << ws->info.address_prt_wa_control_bit;
   }

   /* Reserve a PRT VA region. */
   r = radv_amdgpu_virtual_bo_init_mapping(ws, bo, size);
   if (r) {
      fprintf(stderr, "radv/amdgpu: Failed to reserve a PRT VA region (%d).\n", r);
      result = VK_ERROR_OUT_OF_DEVICE_MEMORY;
      goto error_init_mapping;
   }

   radv_amdgpu_log_bo(ws, bo, false);
   quasar_bo_kind_add(ws, bo, QUASAR_BOK_VIRTUAL);

   *out_bo = (struct radeon_winsys_bo *)bo;
   return VK_SUCCESS;

error_init_mapping:
   radv_amdgpu_virtual_bo_clear_mapping(ws, bo);

error_ranges_alloc:
   ac_drm_va_range_free(va_handle);

error_va_alloc:
   FREE(bo);
   return result;
}

static VkResult
radv_amdgpu_winsys_bo_create(struct radeon_winsys *_ws, uint64_t size, unsigned alignment,
                             enum radeon_bo_domain initial_domain, enum radeon_bo_flag flags, unsigned priority,
                             uint64_t replay_address, struct radeon_winsys_bo **out_bo)
{
   struct radv_amdgpu_winsys *ws = radv_amdgpu_winsys(_ws);
   struct radv_amdgpu_winsys_bo *bo;
   struct amdgpu_bo_alloc_request request = {0};
   ac_drm_bo buf_handle;
   uint64_t va = 0;
   amdgpu_va_handle va_handle;
   int r;
   VkResult result = VK_SUCCESS;

   if (flags & RADEON_FLAG_VIRTUAL)
      return radv_amdgpu_winsys_virtual_bo_create(_ws, size, alignment, flags, replay_address, out_bo);

#ifdef __ANDROID__
   if (ws->info.xclipse_model == AC_XCLIPSE_940 && (flags & RADEON_FLAG_ENCRYPTED)) {
      /* The stock Vulkan driver allocates protected resources from this heap
       * and submits secure IBs on GFX. The heap denies CPU mmap/vmap and
       * protects its pages with Samsung's protection ID 9. Do not fall back
       * to ordinary GEM memory if allocation or import fails. */
      struct radv_xclipse_dma_heap_allocation_data {
         uint64_t len;
         uint32_t fd;
         uint32_t fd_flags;
         uint64_t heap_flags;
      } data = {.len = align64(size, MAX2(alignment, 4096)), .fd_flags = O_RDWR | O_CLOEXEC};
      int heap_fd = open("/dev/dma_heap/system-secure-gpu_buffer-secure", O_RDONLY | O_CLOEXEC);
      *out_bo = NULL;
      if (heap_fd < 0)
         return VK_ERROR_OUT_OF_DEVICE_MEMORY;
      int ret = ioctl(heap_fd, _IOWR('H', 0, struct radv_xclipse_dma_heap_allocation_data), &data);
      close(heap_fd);
      if (ret)
         return VK_ERROR_OUT_OF_DEVICE_MEMORY;
      VkResult secure_result = _ws->buffer_from_fd(_ws, data.fd,
                                                  flags & (RADEON_FLAG_ENCRYPTED | RADEON_FLAG_NO_CPU_ACCESS |
                                                           RADEON_FLAG_32BIT | RADEON_FLAG_GL2_BYPASS),
                                                  priority, out_bo, NULL);
      close(data.fd);
      return secure_result;
   }
#endif

   /* Just be robust for callers that might use NULL-ness for determining if things should be freed.
    */
   *out_bo = NULL;

   if (ws->info.gfx11_shader_core)
      quasar_bo_pool_trim(ws->quasar_pool, quasar_memory_cache_limit(quasar_memory_snapshot()),
                          radv_quasar_release_cached_bo, ws);

   /* A parked BO is already included in allocated_gtt. Reuse it before
    * checking the allocation limit, which only applies to new kernel BOs. */
   if (quasar_reuse_command_bo(ws, size, alignment, initial_domain, flags, replay_address, priority, out_bo))
      return VK_SUCCESS;

   if (ws->info.gfx11_shader_core &&
       (ws->info.xclipse_model != AC_XCLIPSE_940 || quasar_memory_limits_enabled())) {
      uint64_t used = p_atomic_read(&ws->alloc_tracker->allocated_gtt);
      /* Parked BOs still count against the guard. Release them before a
       * rejection, and use the updated counter rather than assuming the
       * kernel has already reclaimed the memory. */
      if (size >= (UINT64_C(2) << 20)) {
         const uint64_t cached = quasar_bo_pool_bytes(ws->quasar_pool);
         if (cached && quasar_memory_trim_before_reject(quasar_memory_snapshot(), used, size, cached)) {
            quasar_bo_pool_trim(ws->quasar_pool, 0, radv_quasar_release_cached_bo, ws);
            used = p_atomic_read(&ws->alloc_tracker->allocated_gtt);
         }
      }
      if (quasar_memory_guard(used, size))
         return VK_ERROR_OUT_OF_DEVICE_MEMORY;
   }

   bo = CALLOC_STRUCT(radv_amdgpu_winsys_bo);
   if (!bo) {
      return VK_ERROR_OUT_OF_HOST_MEMORY;
   }

   unsigned virt_alignment = alignment;
   if (size >= ws->info.pte_fragment_size)
      virt_alignment = MAX2(virt_alignment, ws->info.pte_fragment_size);

   assert(!replay_address || (flags & RADEON_FLAG_REPLAYABLE));

   const uint64_t va_size = radv_amdgpu_bo_va_size(ws, size, flags);
   const uint64_t va_flags = AMDGPU_VA_RANGE_HIGH | (flags & RADEON_FLAG_32BIT ? AMDGPU_VA_RANGE_32_BIT : 0) |
                             (flags & RADEON_FLAG_REPLAYABLE ? AMDGPU_VA_RANGE_REPLAYABLE : 0);
   uint64_t va_gap_size = ws->debug_vm ? MAX2(4 * virt_alignment, 64 * 1024) : 0;

   r = quasar_va_range_alloc(ws, va_size + va_gap_size, virt_alignment, replay_address,
                             &va, &va_handle, flags, va_flags);
   if (r) {
      result = replay_address ? VK_ERROR_INVALID_OPAQUE_CAPTURE_ADDRESS : VK_ERROR_OUT_OF_DEVICE_MEMORY;
      goto error_va_alloc;
   }

   if ((flags & RADEON_FLAG_32BIT) && !quasar_va32_contains(va, size, ws->info.address32_hi)) {
      QUASAR_TRACE("address32 allocation rejected va=%llx size=%llu upper=%x",
                   (unsigned long long)va, (unsigned long long)size, ws->info.address32_hi);
      ac_drm_va_range_free(va_handle);
      result = replay_address ? VK_ERROR_INVALID_OPAQUE_CAPTURE_ADDRESS : VK_ERROR_OUT_OF_DEVICE_MEMORY;
      goto error_va_alloc;
   }
   bo->base.va = va;
   bo->base.size = size;
   bo->va_handle = va_handle;

   request.alloc_size = size;
   request.phys_alignment = alignment;
   bool main_mapped = false;
   bool padding_mapped = false;

   initial_domain = (enum radeon_bo_domain)quasar_memory_domain(initial_domain, ws->info.vram_size_kb != 0,
                                                               RADEON_DOMAIN_VRAM, RADEON_DOMAIN_GTT);

   if (initial_domain & RADEON_DOMAIN_VRAM) {
      request.preferred_heap |= AMDGPU_GEM_DOMAIN_VRAM;
      request.flags |= AMDGPU_GEM_CREATE_CPU_GTT_USWC;

      /* Since VRAM and GTT have almost the same performance on
       * APUs, we could just set GTT. However, in order to decrease
       * GTT(RAM) usage, which is shared with the OS, allow VRAM
       * placements too. The idea is not to use VRAM usefully, but
       * to use it so that it's not unused and wasted.
       *
       * Furthermore, even on discrete GPUs this is beneficial. If
       * both GTT and VRAM are set then AMDGPU still prefers VRAM
       * for the initial placement, but it makes the buffers
       * spillable. Otherwise AMDGPU tries to place the buffers in
       * VRAM really hard to the extent that we are getting a lot
       * of unnecessary movement. This helps significantly when
       * e.g. Horizon Zero Dawn allocates more memory than we have
       * VRAM.
       */
      if (ws->gtt_spill)
         request.preferred_heap |= AMDGPU_GEM_DOMAIN_GTT;
   }

   if (initial_domain & RADEON_DOMAIN_GTT)
      request.preferred_heap |= AMDGPU_GEM_DOMAIN_GTT;
   if (initial_domain & RADEON_DOMAIN_GDS)
      request.preferred_heap |= AMDGPU_GEM_DOMAIN_GDS;
   if (initial_domain & RADEON_DOMAIN_OA)
      request.preferred_heap |= AMDGPU_GEM_DOMAIN_OA;

   if (flags & RADEON_FLAG_CPU_ACCESS)
      request.flags |= AMDGPU_GEM_CREATE_CPU_ACCESS_REQUIRED;
   if (flags & RADEON_FLAG_NO_CPU_ACCESS) {
      bo->base.vram_no_cpu_access = initial_domain & RADEON_DOMAIN_VRAM;
      request.flags |= AMDGPU_GEM_CREATE_NO_CPU_ACCESS;
   }
   if (flags & RADEON_FLAG_GTT_WC)
      request.flags |= AMDGPU_GEM_CREATE_CPU_GTT_USWC;
   if (!(flags & RADEON_FLAG_IMPLICIT_SYNC))
      request.flags |= AMDGPU_GEM_CREATE_EXPLICIT_SYNC;
   if ((initial_domain & RADEON_DOMAIN_VRAM_GTT) && (flags & RADEON_FLAG_NO_INTERPROCESS_SHARING) &&
       (ws->always_valid_bos || (flags & RADEON_FLAG_PREFER_LOCAL_BO))) {
      bo->base.is_local = true;
      request.flags |= AMDGPU_GEM_CREATE_VM_ALWAYS_VALID;
   }
   /* Xclipse WoW64: the Winlator wrapper exports every host-visible allocation (opaque fd + mmap
    * MAP_FIXED below 4 GB). The kernel refuses to export VM_ALWAYS_VALID BOs, so these stay
    * ordinary BOs, but like 940 fd imports (quasar_import_kernel_resident) they are kept out of
    * the global and per-CS BO lists; the kernel otherwise reserves and validates every one of
    * them on every submission. */
   if (flags & RADEON_FLAG_XCLIPSE_SUBMIT_RESIDENT)
      bo->base.is_local = true;
   /* Set AMDGPU_GEM_CREATE_VIRTIO_SHARED if the driver didn't disable buffer sharing. */
   if (ws->info.is_virtio && (initial_domain & RADEON_DOMAIN_VRAM_GTT) &&
       (flags & RADEON_FLAG_NO_INTERPROCESS_SHARING) == 0)
      request.flags |= AMDGPU_GEM_CREATE_VIRTIO_SHARED;

   if (flags & RADEON_FLAG_DISCARDABLE)
      request.flags |= AMDGPU_GEM_CREATE_DISCARDABLE;

   if (flags & RADEON_FLAG_GFX12_ALLOW_DCC) {
      assert(ws->info.gfx_level >= GFX12 && (initial_domain & RADEON_DOMAIN_VRAM) &&
             (flags & RADEON_FLAG_NO_CPU_ACCESS));
      bo->base.gfx12_allow_dcc = true;
      request.flags |= AMDGPU_GEM_CREATE_GFX12_DCC;
   }

   if (flags & RADEON_FLAG_ENCRYPTED) {
      assert(ws->info.has_tmz_support);
      request.flags |= AMDGPU_GEM_CREATE_ENCRYPTED;
   }

   r = ac_drm_bo_alloc(ws->dev, &request, &buf_handle);
   if ((r == -ENOMEM || r == -ENOSPC) && ws->info.gfx11_shader_core && quasar_bo_pool_bytes(ws->quasar_pool)) {
      quasar_bo_pool_trim(ws->quasar_pool, 0, radv_quasar_release_cached_bo, ws);
      r = ac_drm_bo_alloc(ws->dev, &request, &buf_handle);
   }
   if (r) {
      fprintf(stderr, "radv/amdgpu: Failed to allocate a buffer:\n");
      fprintf(stderr, "radv/amdgpu:    size      : %" PRIu64 " bytes\n", size);
      fprintf(stderr, "radv/amdgpu:    alignment : %u bytes\n", alignment);
      fprintf(stderr, "radv/amdgpu:    domains   : %u\n", initial_domain);
      result = VK_ERROR_OUT_OF_DEVICE_MEMORY;
      goto error_bo_alloc;
   }

   uint32_t kms_handle = 0;
   r = ac_drm_bo_export(ws->dev, buf_handle, amdgpu_bo_handle_type_kms, &kms_handle);
   assert(!r);

   r = radv_amdgpu_bo_va_op(ws, kms_handle, 0, size, va, flags, 0, AMDGPU_VA_OP_MAP);
   if (r) {
      result = VK_ERROR_OUT_OF_DEVICE_MEMORY;
      goto error_va_map;
   }
   main_mapped = true;

   if (flags & RADEON_FLAG_VM_PAD_1PAGE) {
      const uint64_t va_padding = ws->info.virtual_address_alignment;

      /* Map the first page of the same BO as read-only after the BO itself. */
      r = radv_amdgpu_bo_va_op(ws, kms_handle, 0, va_padding, va + align64(size, va_padding),
                               flags | RADEON_FLAG_READ_ONLY, 0, AMDGPU_VA_OP_MAP);
      if (r) {
         result = VK_ERROR_OUT_OF_DEVICE_MEMORY;
         goto error_pad_map;
      }
      padding_mapped = true;
   }

   quasar_memory_track(size, true);
   bo->quasar_tracked_alloc = true;

   bo->bo = buf_handle;
   bo->bo_handle = kms_handle;
   bo->base.initial_domain = initial_domain;
   bo->base.use_global_list = false;
   bo->priority = priority;
   bo->cpu_map = NULL;
   bo->base.obj_id = (uintptr_t)(buf_handle.abo);
   bo->flags = flags;
   bo->quasar_alignment = alignment; /* matched by the IB reuse cache */

   if (ws->debug_all_bos) {
      result = radv_amdgpu_global_bo_list_add(ws, bo);
      if (result != VK_SUCCESS)
         goto error_global_list;
   }

   if (initial_domain & RADEON_DOMAIN_VRAM) {
      /* Buffers allocated in VRAM with the NO_CPU_ACCESS flag
       * aren't mappable and they are counted as part of the VRAM
       * counter.
       *
       * Otherwise, buffers with the CPU_ACCESS flag or without any
       * of both (imported buffers) are counted as part of the VRAM
       * visible counter because they can be mapped.
       */
      if (bo->base.vram_no_cpu_access) {
         p_atomic_add(&ws->alloc_tracker->allocated_vram, align64(bo->base.size, ws->info.gart_page_size));
      } else {
         p_atomic_add(&ws->alloc_tracker->allocated_vram_vis, align64(bo->base.size, ws->info.gart_page_size));
      }
   }

   if (initial_domain & RADEON_DOMAIN_GTT)
      p_atomic_add(&ws->alloc_tracker->allocated_gtt, align64(bo->base.size, ws->info.gart_page_size));

   radv_amdgpu_log_bo(ws, bo, false);
   quasar_bo_kind_add(ws, bo,
                      (flags & RADEON_FLAG_XCLIPSE_SUBMIT_RESIDENT)            ? QUASAR_BOK_EXPORT_RES
                      : (request.flags & AMDGPU_GEM_CREATE_VM_ALWAYS_VALID)     ? QUASAR_BOK_LOCAL
                      : !(flags & RADEON_FLAG_NO_INTERPROCESS_SHARING)          ? QUASAR_BOK_EXPORT
                                                                                : QUASAR_BOK_OTHER);
   if ((flags & RADEON_FLAG_XCLIPSE_SUBMIT_RESIDENT) && !quasar_resident_list_add(ws, bo)) {
      radv_amdgpu_winsys_bo_destroy(_ws, &bo->base);
      return VK_ERROR_OUT_OF_HOST_MEMORY;
   }

   *out_bo = (struct radeon_winsys_bo *)bo;
   return VK_SUCCESS;

error_global_list:
   if (flags & RADEON_FLAG_VM_PAD_1PAGE) {
      const uint64_t va_padding = ws->info.virtual_address_alignment;

      radv_amdgpu_bo_va_op(ws, kms_handle, 0, va_padding, va + align64(size, va_padding), 0, 0,
                           AMDGPU_VA_OP_UNMAP);
   }

error_pad_map:
   radv_amdgpu_bo_va_op(ws, kms_handle, 0, size, va, 0, 0, AMDGPU_VA_OP_UNMAP);

error_va_map:
   if (padding_mapped)
      radv_amdgpu_bo_va_op(ws, kms_handle, 0, 4096, va + align64(size, 4096), 0, 0, AMDGPU_VA_OP_UNMAP);
   if (main_mapped)
      radv_amdgpu_bo_va_op(ws, kms_handle, 0, size, va, 0, 0, AMDGPU_VA_OP_UNMAP);
   ac_drm_bo_free(ws->dev, buf_handle);

error_bo_alloc:
   ac_drm_va_range_free(va_handle);

error_va_alloc:
   FREE(bo);
   return result;
}

static void *
radv_amdgpu_winsys_bo_map(struct radeon_winsys *_ws, struct radeon_winsys_bo *_bo, bool use_fixed_addr,
                          void *fixed_addr)
{
   struct radv_amdgpu_winsys_bo *bo = radv_amdgpu_winsys_bo(_bo);

   if (bo->flags & RADEON_FLAG_ENCRYPTED)
      return NULL;

   /* Never replace an existing mapping with MAP_FIXED: doing so loses the
    * original address and can unmap unrelated application memory. */
   if (bo->cpu_map)
      return use_fixed_addr ? NULL : bo->cpu_map;

#if HAVE_AMDGPU_VIRTIO
   struct radv_amdgpu_winsys *ws = radv_amdgpu_winsys(_ws);
   if (ws->info.is_virtio) {
      /* We can't use DRM_AMDGPU_GEM_MMAP directly on virtio. Instead use bo_cpu_map since
       * the virtio version will map the buffer at the given address (if not NULL).
       */
      void *data = NULL;
      if (use_fixed_addr)
         data = fixed_addr;

      if (ac_drm_bo_cpu_map(ws->dev, bo->bo, &data))
         return NULL;

      bo->cpu_map = data;
      return data;
   }
#endif

   union drm_amdgpu_gem_mmap args;
   memset(&args, 0, sizeof(args));
   args.in.handle = bo->bo_handle;

   int ret = drm_ioctl_write_read(radv_amdgpu_winsys(_ws)->fd, DRM_AMDGPU_GEM_MMAP, &args, sizeof(args));
   if (ret)
      return NULL;

   void *data = mmap(fixed_addr, bo->base.size, PROT_READ | PROT_WRITE, MAP_SHARED | (use_fixed_addr ? MAP_FIXED : 0),
                     radv_amdgpu_winsys(_ws)->fd, args.out.addr_ptr);
   if (data == MAP_FAILED)
      return NULL;

   bo->cpu_map = data;
   return data;
}

static bool
radv_amdgpu_winsys_bo_unmap(struct radeon_winsys *_ws, struct radeon_winsys_bo *_bo, bool replace)
{
   struct radv_amdgpu_winsys_bo *bo = radv_amdgpu_winsys_bo(_bo);

   /* Defense in depth against buggy apps. */
   if (!bo->cpu_map && !replace)
      return true;

   assert(bo->cpu_map);
   if (replace) {
      void *data = mmap(bo->cpu_map, bo->base.size, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
      if (data == MAP_FAILED)
         return false;
   } else {
#if HAVE_AMDGPU_VIRTIO
      struct radv_amdgpu_winsys *ws = radv_amdgpu_winsys(_ws);
      if (ws->info.is_virtio)
         ac_drm_bo_cpu_unmap(ws->dev, bo->bo);
      else
#endif
         munmap(bo->cpu_map, bo->base.size);
   }
   bo->cpu_map = NULL;

   return true;
}

static uint64_t
radv_amdgpu_get_optimal_vm_alignment(struct radv_amdgpu_winsys *ws, uint64_t size, unsigned alignment)
{
   uint64_t vm_alignment = alignment;

   /* Increase the VM alignment for faster address translation. */
   if (size >= ws->info.pte_fragment_size)
      vm_alignment = MAX2(vm_alignment, ws->info.pte_fragment_size);

   /* Gfx9: Increase the VM alignment to the most significant bit set
    * in the size for faster address translation.
    */
   if (ws->info.gfx_level >= GFX9) {
      unsigned msb = util_last_bit64(size); /* 0 = no bit is set */
      uint64_t msb_alignment = msb ? 1ull << (msb - 1) : 0;

      vm_alignment = MAX2(vm_alignment, msb_alignment);
   }
   return vm_alignment;
}

static VkResult
radv_amdgpu_winsys_bo_from_ptr(struct radeon_winsys *_ws, void *pointer, uint64_t size, unsigned priority,
                               struct radeon_winsys_bo **out_bo, unsigned alignment)
{
   struct radv_amdgpu_winsys *ws = radv_amdgpu_winsys(_ws);
   ac_drm_bo buf_handle;
   struct radv_amdgpu_winsys_bo *bo;
   uint64_t va;
   amdgpu_va_handle va_handle;
   uint64_t vm_alignment;
   VkResult result = VK_SUCCESS;
   enum radeon_bo_flag flags = 0;
   int ret;

   /* Just be robust for callers that might use NULL-ness for determining if things should be freed.
    */
   *out_bo = NULL;

   bo = CALLOC_STRUCT(radv_amdgpu_winsys_bo);
   if (!bo)
      return VK_ERROR_OUT_OF_HOST_MEMORY;

   ret = ac_drm_create_bo_from_user_mem(ws->dev, pointer, size, &buf_handle);
   if (ret) {
      result = VK_ERROR_INVALID_EXTERNAL_HANDLE;
      goto error;
   }

   if (ws->vm_pad_1page)
      flags |= RADEON_FLAG_VM_PAD_1PAGE;

   const uint64_t va_size = radv_amdgpu_bo_va_size(ws, size, flags);

   /* Using the optimal VM alignment also fixes GPU hangs for buffers that
    * are imported.
    */
   vm_alignment = radv_amdgpu_get_optimal_vm_alignment(ws, size, MAX2(ws->info.gart_page_size, alignment));

   if (ac_drm_va_range_alloc(ws->dev, amdgpu_gpu_va_range_general, va_size, vm_alignment, 0, &va, &va_handle,
                             AMDGPU_VA_RANGE_HIGH)) {
      result = VK_ERROR_OUT_OF_DEVICE_MEMORY;
      goto error_va_alloc;
   }

   uint32_t kms_handle = 0;
   ASSERTED int r = ac_drm_bo_export(ws->dev, buf_handle, amdgpu_bo_handle_type_kms, &kms_handle);
   assert(!r);

   if (radv_amdgpu_bo_va_op(ws, kms_handle, 0, size, va, 0, 0, AMDGPU_VA_OP_MAP)) {
      result = VK_ERROR_OUT_OF_DEVICE_MEMORY;
      goto error_va_map;
   }

   if (flags & RADEON_FLAG_VM_PAD_1PAGE) {
      const uint64_t va_padding = ws->info.virtual_address_alignment;

      /* Map the first page of the same BO as read-only after the BO itself. */
      r = radv_amdgpu_bo_va_op(ws, kms_handle, 0, va_padding, va + align64(size, va_padding), RADEON_FLAG_READ_ONLY, 0,
                               AMDGPU_VA_OP_MAP);
      if (r) {
         result = VK_ERROR_OUT_OF_DEVICE_MEMORY;
         goto error_pad_map;
      }
   }

   /* Initialize it */
   bo->base.va = va;
   bo->va_handle = va_handle;
   bo->base.size = size;
   bo->bo = buf_handle;
   bo->bo_handle = kms_handle;
   bo->base.initial_domain = RADEON_DOMAIN_GTT;
   /* Xclipse 940, submit_resident bit 1 (radv_amdgpu_winsys_create): keep host-pointer BOs out of the BO
    * lists except the periodic refresh submissions; their pages stay pinned for the BO's lifetime. */
   const bool resident = ws->quasar_resident.mode & 2;
   quasar_initialize_imported_bo(&bo->base, resident);
   bo->priority = priority;
   bo->cpu_map = NULL;
   bo->base.obj_id = (uintptr_t)(buf_handle.abo);
   bo->flags = flags;

   if (ws->debug_all_bos) {
      result = radv_amdgpu_global_bo_list_add(ws, bo);
      if (result != VK_SUCCESS)
         goto error_global_list;
   }

   p_atomic_add(&ws->alloc_tracker->allocated_gtt, align64(bo->base.size, ws->info.gart_page_size));

   radv_amdgpu_log_bo(ws, bo, false);
   quasar_bo_kind_add(ws, bo, resident ? QUASAR_BOK_USERPTR_RES : QUASAR_BOK_USERPTR);
   if (resident && !quasar_resident_list_add(ws, bo)) {
      radv_amdgpu_winsys_bo_destroy(_ws, &bo->base);
      return VK_ERROR_OUT_OF_HOST_MEMORY;
   }

   *out_bo = (struct radeon_winsys_bo *)bo;
   return VK_SUCCESS;

error_global_list:
   if (flags & RADEON_FLAG_VM_PAD_1PAGE) {
      const uint64_t va_padding = ws->info.virtual_address_alignment;

      radv_amdgpu_bo_va_op(ws, kms_handle, 0, va_padding, va + align64(size, va_padding), 0, 0,
                           AMDGPU_VA_OP_UNMAP);
   }

error_pad_map:
   radv_amdgpu_bo_va_op(ws, kms_handle, 0, size, va, 0, 0, AMDGPU_VA_OP_UNMAP);

error_va_map:
   ac_drm_va_range_free(va_handle);

error_va_alloc:
   ac_drm_bo_free(ws->dev, buf_handle);

error:
   FREE(bo);
   return result;
}

static VkResult
radv_amdgpu_winsys_bo_from_fd(struct radeon_winsys *_ws, int fd, enum radeon_bo_flag flags, unsigned priority,
                              struct radeon_winsys_bo **out_bo, uint64_t *alloc_size)
{
   struct radv_amdgpu_winsys *ws = radv_amdgpu_winsys(_ws);
   struct radv_amdgpu_winsys_bo *bo;
   uint64_t va;
   amdgpu_va_handle va_handle;
   enum amdgpu_bo_handle_type type = amdgpu_bo_handle_type_dma_buf_fd;
   struct ac_drm_bo_import_result result;
   struct amdgpu_bo_info info;
   enum radeon_bo_domain initial = 0;
   int r;
   VkResult vk_result = VK_SUCCESS;

   /* Just be robust for callers that might use NULL-ness for determining if things should be freed.
    */
   *out_bo = NULL;

   bo = CALLOC_STRUCT(radv_amdgpu_winsys_bo);
   if (!bo)
      return VK_ERROR_OUT_OF_HOST_MEMORY;

   r = ac_drm_bo_import(ws->dev, type, fd, &result);
   if (r) {
      vk_result = VK_ERROR_INVALID_EXTERNAL_HANDLE;
      goto error;
   }

   uint32_t kms_handle = 0;
   r = ac_drm_bo_export(ws->dev, result.bo, amdgpu_bo_handle_type_kms, &kms_handle);
   assert(!r);

   r = ac_drm_bo_query_info(ws->dev, kms_handle, &info);
   if (r) {
      vk_result = VK_ERROR_INVALID_EXTERNAL_HANDLE;
      goto error_query;
   }

   if (alloc_size) {
      *alloc_size = info.alloc_size;
   }

   if (ws->vm_pad_1page)
      flags |= RADEON_FLAG_VM_PAD_1PAGE;

   const uint64_t va_size = radv_amdgpu_bo_va_size(ws, result.alloc_size, flags);
   const uint64_t va_flags = AMDGPU_VA_RANGE_HIGH | (flags & RADEON_FLAG_32BIT ? AMDGPU_VA_RANGE_32_BIT : 0);

   r = quasar_va_range_alloc(ws, va_size, 1 << 20, 0, &va, &va_handle, flags, va_flags);
   if (r) {
      vk_result = VK_ERROR_OUT_OF_DEVICE_MEMORY;
      goto error_query;
   }

   if ((flags & RADEON_FLAG_32BIT) && (uint32_t)(va >> 32) != ws->info.address32_hi) {
      vk_result = VK_ERROR_INVALID_EXTERNAL_HANDLE;
      goto error_va_map;
   }

   r = radv_amdgpu_bo_va_op(ws, kms_handle, 0, result.alloc_size, va, flags, 0, AMDGPU_VA_OP_MAP);
   if (r) {
      vk_result = VK_ERROR_OUT_OF_DEVICE_MEMORY;
      goto error_va_map;
   }

   if (flags & RADEON_FLAG_VM_PAD_1PAGE) {
      const uint64_t va_padding = ws->info.virtual_address_alignment;

      /* Map the first page of the same BO as read-only after the BO itself. */
      r = radv_amdgpu_bo_va_op(ws, kms_handle, 0, va_padding, va + align64(result.alloc_size, va_padding),
                               RADEON_FLAG_READ_ONLY, 0, AMDGPU_VA_OP_MAP);
      if (r) {
         vk_result = VK_ERROR_OUT_OF_DEVICE_MEMORY;
         goto error_pad_map;
      }
   }

   /* VRAM BOs can also have GTT in their preferred heaps (eg. GTT spilling), but they are
    * VRAM allocations and they must only be accounted once, like in bo_create().
    */
   if (info.preferred_heap & AMDGPU_GEM_DOMAIN_VRAM) {
      bo->base.vram_no_cpu_access = !!(info.alloc_flags & AMDGPU_GEM_CREATE_NO_CPU_ACCESS);
      bo->base.gfx12_allow_dcc = !!(info.alloc_flags & AMDGPU_GEM_CREATE_GFX12_DCC);
      initial |= RADEON_DOMAIN_VRAM;
   } else if (info.preferred_heap & AMDGPU_GEM_DOMAIN_GTT) {
      initial |= RADEON_DOMAIN_GTT;
   }

   bo->bo = result.bo;
   bo->bo_handle = kms_handle;
   bo->base.va = va;
   bo->va_handle = va_handle;
   bo->base.initial_domain = initial;
   bo->base.size = result.alloc_size;
   quasar_initialize_imported_bo(&bo->base,
                                 quasar_import_kernel_resident(ws->info.xclipse_model, bo->base.is_local));
   bo->priority = priority;
   bo->flags = flags;

   if (ws->info.xclipse_model == AC_XCLIPSE_940 && (flags & RADEON_FLAG_ENCRYPTED))
      p_atomic_add(&ws->alloc_tracker->allocated_secure, align64(bo->base.size, ws->info.gart_page_size));

   bo->cpu_map = NULL;
   bo->base.obj_id = (uintptr_t)(result.bo.abo);
   bo->flags = flags;

   if (ws->debug_all_bos) {
      vk_result = radv_amdgpu_global_bo_list_add(ws, bo);
      if (vk_result != VK_SUCCESS)
         goto error_global_list;
   }

   if (bo->base.initial_domain & RADEON_DOMAIN_VRAM) {
      if (bo->base.vram_no_cpu_access) {
         p_atomic_add(&ws->alloc_tracker->allocated_vram, align64(bo->base.size, ws->info.gart_page_size));
      } else {
         p_atomic_add(&ws->alloc_tracker->allocated_vram_vis, align64(bo->base.size, ws->info.gart_page_size));
      }
   }

   if (bo->base.initial_domain & RADEON_DOMAIN_GTT)
      p_atomic_add(&ws->alloc_tracker->allocated_gtt, align64(bo->base.size, ws->info.gart_page_size));

   radv_amdgpu_log_bo(ws, bo, false);
   quasar_bo_kind_add(ws, bo, QUASAR_BOK_IMPORT);

   *out_bo = (struct radeon_winsys_bo *)bo;
   return VK_SUCCESS;

error_global_list:
   if (flags & RADEON_FLAG_VM_PAD_1PAGE) {
      const uint64_t va_padding = ws->info.virtual_address_alignment;

      radv_amdgpu_bo_va_op(ws, kms_handle, 0, va_padding, va + align64(result.alloc_size, va_padding), 0, 0,
                           AMDGPU_VA_OP_UNMAP);
   }

error_pad_map:
   radv_amdgpu_bo_va_op(ws, kms_handle, 0, result.alloc_size, va, 0, 0, AMDGPU_VA_OP_UNMAP);

error_va_map:
   ac_drm_va_range_free(va_handle);

error_query:
   ac_drm_bo_free(ws->dev, result.bo);

error:
   FREE(bo);
   return vk_result;
}

static bool
radv_amdgpu_winsys_get_fd(struct radeon_winsys *_ws, struct radeon_winsys_bo *_bo, int *fd)
{
   struct radv_amdgpu_winsys *ws = radv_amdgpu_winsys(_ws);
   struct radv_amdgpu_winsys_bo *bo = radv_amdgpu_winsys_bo(_bo);
   enum amdgpu_bo_handle_type type = amdgpu_bo_handle_type_dma_buf_fd;
   int r;
   unsigned handle;
   r = ac_drm_bo_export(ws->dev, bo->bo, type, &handle);
   if (r)
      return false;

   *fd = (int)handle;
   return true;
}

static bool
radv_amdgpu_bo_get_flags_from_fd(struct radeon_winsys *_ws, int fd, enum radeon_bo_domain *domains,
                                 enum radeon_bo_flag *flags)
{
   struct radv_amdgpu_winsys *ws = radv_amdgpu_winsys(_ws);
   struct ac_drm_bo_import_result result = {0};
   struct amdgpu_bo_info info = {0};
   int r;

   *domains = 0;
   *flags = 0;

   r = ac_drm_bo_import(ws->dev, amdgpu_bo_handle_type_dma_buf_fd, fd, &result);
   if (r)
      return false;

   uint32_t kms_handle = 0;
   r = ac_drm_bo_export(ws->dev, result.bo, amdgpu_bo_handle_type_kms, &kms_handle);
   assert(!r);

   r = ac_drm_bo_query_info(ws->dev, kms_handle, &info);
   ac_drm_bo_free(ws->dev, result.bo);
   if (r)
      return false;

   if (info.preferred_heap & AMDGPU_GEM_DOMAIN_VRAM)
      *domains |= RADEON_DOMAIN_VRAM;
   if (info.preferred_heap & AMDGPU_GEM_DOMAIN_GTT)
      *domains |= RADEON_DOMAIN_GTT;
   if (info.preferred_heap & AMDGPU_GEM_DOMAIN_GDS)
      *domains |= RADEON_DOMAIN_GDS;
   if (info.preferred_heap & AMDGPU_GEM_DOMAIN_OA)
      *domains |= RADEON_DOMAIN_OA;

   if (info.alloc_flags & AMDGPU_GEM_CREATE_CPU_ACCESS_REQUIRED)
      *flags |= RADEON_FLAG_CPU_ACCESS;
   if (info.alloc_flags & AMDGPU_GEM_CREATE_NO_CPU_ACCESS)
      *flags |= RADEON_FLAG_NO_CPU_ACCESS;
   if (!(info.alloc_flags & AMDGPU_GEM_CREATE_EXPLICIT_SYNC))
      *flags |= RADEON_FLAG_IMPLICIT_SYNC;
   if (info.alloc_flags & AMDGPU_GEM_CREATE_CPU_GTT_USWC)
      *flags |= RADEON_FLAG_GTT_WC;
   if (info.alloc_flags & AMDGPU_GEM_CREATE_VM_ALWAYS_VALID)
      *flags |= RADEON_FLAG_NO_INTERPROCESS_SHARING | RADEON_FLAG_PREFER_LOCAL_BO;
   if (info.alloc_flags & AMDGPU_GEM_CREATE_DISCARDABLE)
      *flags |= RADEON_FLAG_DISCARDABLE;
   if (info.alloc_flags & AMDGPU_GEM_CREATE_GFX12_DCC)
      *flags |= RADEON_FLAG_GFX12_ALLOW_DCC;
   if (info.alloc_flags & AMDGPU_GEM_CREATE_ENCRYPTED)
      *flags |= RADEON_FLAG_ENCRYPTED;
   return true;
}

static unsigned
eg_tile_split(unsigned tile_split)
{
   switch (tile_split) {
   case 0:
      tile_split = 64;
      break;
   case 1:
      tile_split = 128;
      break;
   case 2:
      tile_split = 256;
      break;
   case 3:
      tile_split = 512;
      break;
   default:
   case 4:
      tile_split = 1024;
      break;
   case 5:
      tile_split = 2048;
      break;
   case 6:
      tile_split = 4096;
      break;
   }
   return tile_split;
}

static unsigned
radv_eg_tile_split_rev(unsigned eg_tile_split)
{
   switch (eg_tile_split) {
   case 64:
      return 0;
   case 128:
      return 1;
   case 256:
      return 2;
   case 512:
      return 3;
   default:
   case 1024:
      return 4;
   case 2048:
      return 5;
   case 4096:
      return 6;
   }
}

#define AMDGPU_TILING_DCC_MAX_COMPRESSED_BLOCK_SIZE_SHIFT 45
#define AMDGPU_TILING_DCC_MAX_COMPRESSED_BLOCK_SIZE_MASK  0x3

static bool
radv_amdgpu_winsys_bo_set_metadata(struct radeon_winsys *_ws, struct radeon_winsys_bo *_bo,
                                   struct radeon_bo_metadata *md)
{
   struct radv_amdgpu_winsys *ws = radv_amdgpu_winsys(_ws);
   struct radv_amdgpu_winsys_bo *bo = radv_amdgpu_winsys_bo(_bo);
   struct amdgpu_bo_metadata metadata = {0};
   uint64_t tiling_flags = 0;

   if (ws->info.gfx_level >= GFX12) {
      tiling_flags |= AMDGPU_TILING_SET(GFX12_SWIZZLE_MODE, md->u.gfx12.swizzle_mode);
      tiling_flags |= AMDGPU_TILING_SET(GFX12_DCC_MAX_COMPRESSED_BLOCK, md->u.gfx12.dcc_max_compressed_block);
      tiling_flags |= AMDGPU_TILING_SET(GFX12_DCC_NUMBER_TYPE, md->u.gfx12.dcc_number_type);
      tiling_flags |= AMDGPU_TILING_SET(GFX12_DCC_DATA_FORMAT, md->u.gfx12.dcc_data_format);
      tiling_flags |= AMDGPU_TILING_SET(GFX12_DCC_WRITE_COMPRESS_DISABLE, md->u.gfx12.dcc_write_compress_disable);
      tiling_flags |= AMDGPU_TILING_SET(GFX12_SCANOUT, md->u.gfx12.scanout);
   } else if (ws->info.gfx_level >= GFX9) {
      tiling_flags |= AMDGPU_TILING_SET(SWIZZLE_MODE, md->u.gfx9.swizzle_mode);
      tiling_flags |= AMDGPU_TILING_SET(DCC_OFFSET_256B, md->u.gfx9.dcc_offset_256b);
      tiling_flags |= AMDGPU_TILING_SET(DCC_PITCH_MAX, md->u.gfx9.dcc_pitch_max);
      tiling_flags |= AMDGPU_TILING_SET(DCC_INDEPENDENT_64B, md->u.gfx9.dcc_independent_64b_blocks);
      tiling_flags |= AMDGPU_TILING_SET(DCC_INDEPENDENT_128B, md->u.gfx9.dcc_independent_128b_blocks);
      tiling_flags |= AMDGPU_TILING_SET(DCC_MAX_COMPRESSED_BLOCK_SIZE, md->u.gfx9.dcc_max_compressed_block_size);
      tiling_flags |= AMDGPU_TILING_SET(SCANOUT, md->u.gfx9.scanout);
   } else {
      if (md->u.legacy.macrotile == RADEON_LAYOUT_TILED)
         tiling_flags |= AMDGPU_TILING_SET(ARRAY_MODE, 4); /* 2D_TILED_THIN1 */
      else if (md->u.legacy.microtile == RADEON_LAYOUT_TILED)
         tiling_flags |= AMDGPU_TILING_SET(ARRAY_MODE, 2); /* 1D_TILED_THIN1 */
      else
         tiling_flags |= AMDGPU_TILING_SET(ARRAY_MODE, 1); /* LINEAR_ALIGNED */

      tiling_flags |= AMDGPU_TILING_SET(PIPE_CONFIG, md->u.legacy.pipe_config);
      tiling_flags |= AMDGPU_TILING_SET(BANK_WIDTH, util_logbase2(md->u.legacy.bankw));
      tiling_flags |= AMDGPU_TILING_SET(BANK_HEIGHT, util_logbase2(md->u.legacy.bankh));
      if (md->u.legacy.tile_split)
         tiling_flags |= AMDGPU_TILING_SET(TILE_SPLIT, radv_eg_tile_split_rev(md->u.legacy.tile_split));
      tiling_flags |= AMDGPU_TILING_SET(MACRO_TILE_ASPECT, util_logbase2(md->u.legacy.mtilea));
      tiling_flags |= AMDGPU_TILING_SET(NUM_BANKS, util_logbase2(md->u.legacy.num_banks) - 1);

      if (md->u.legacy.scanout)
         tiling_flags |= AMDGPU_TILING_SET(MICRO_TILE_MODE, 0); /* DISPLAY_MICRO_TILING */
      else
         tiling_flags |= AMDGPU_TILING_SET(MICRO_TILE_MODE, 1); /* THIN_MICRO_TILING */
   }

   metadata.tiling_info = tiling_flags;
   metadata.size_metadata = md->size_metadata;
   memcpy(metadata.umd_metadata, md->metadata, sizeof(md->metadata));

   return !ac_drm_bo_set_metadata(ws->dev, bo->bo_handle, &metadata);
}

static bool
radv_amdgpu_winsys_bo_get_metadata(struct radeon_winsys *_ws, struct radeon_winsys_bo *_bo,
                                   struct radeon_bo_metadata *md)
{
   struct radv_amdgpu_winsys *ws = radv_amdgpu_winsys(_ws);
   struct radv_amdgpu_winsys_bo *bo = radv_amdgpu_winsys_bo(_bo);
   struct amdgpu_bo_info info = {0};

   int r = ac_drm_bo_query_info(ws->dev, bo->bo_handle, &info);
   if (r)
      return false;

   uint64_t tiling_flags = info.metadata.tiling_info;

   if (ws->info.gfx_level >= GFX12) {
      md->u.gfx12.swizzle_mode = AMDGPU_TILING_GET(tiling_flags, GFX12_SWIZZLE_MODE);
      md->u.gfx12.dcc_max_compressed_block = AMDGPU_TILING_GET(tiling_flags, GFX12_DCC_MAX_COMPRESSED_BLOCK);
      md->u.gfx12.dcc_data_format = AMDGPU_TILING_GET(tiling_flags, GFX12_DCC_DATA_FORMAT);
      md->u.gfx12.dcc_number_type = AMDGPU_TILING_GET(tiling_flags, GFX12_DCC_NUMBER_TYPE);
      md->u.gfx12.dcc_write_compress_disable = AMDGPU_TILING_GET(tiling_flags, GFX12_DCC_WRITE_COMPRESS_DISABLE);
      md->u.gfx12.scanout = AMDGPU_TILING_GET(tiling_flags, GFX12_SCANOUT);
   } else if (ws->info.gfx_level >= GFX9) {
      md->u.gfx9.swizzle_mode = AMDGPU_TILING_GET(tiling_flags, SWIZZLE_MODE);
      md->u.gfx9.scanout = AMDGPU_TILING_GET(tiling_flags, SCANOUT);
   } else {
      md->u.legacy.microtile = RADEON_LAYOUT_LINEAR;
      md->u.legacy.macrotile = RADEON_LAYOUT_LINEAR;

      if (AMDGPU_TILING_GET(tiling_flags, ARRAY_MODE) == 4) /* 2D_TILED_THIN1 */
         md->u.legacy.macrotile = RADEON_LAYOUT_TILED;
      else if (AMDGPU_TILING_GET(tiling_flags, ARRAY_MODE) == 2) /* 1D_TILED_THIN1 */
         md->u.legacy.microtile = RADEON_LAYOUT_TILED;

      md->u.legacy.pipe_config = AMDGPU_TILING_GET(tiling_flags, PIPE_CONFIG);
      md->u.legacy.bankw = 1 << AMDGPU_TILING_GET(tiling_flags, BANK_WIDTH);
      md->u.legacy.bankh = 1 << AMDGPU_TILING_GET(tiling_flags, BANK_HEIGHT);
      md->u.legacy.tile_split = eg_tile_split(AMDGPU_TILING_GET(tiling_flags, TILE_SPLIT));
      md->u.legacy.mtilea = 1 << AMDGPU_TILING_GET(tiling_flags, MACRO_TILE_ASPECT);
      md->u.legacy.num_banks = 2 << AMDGPU_TILING_GET(tiling_flags, NUM_BANKS);
      md->u.legacy.scanout = AMDGPU_TILING_GET(tiling_flags, MICRO_TILE_MODE) == 0; /* DISPLAY */
   }

   md->size_metadata = info.metadata.size_metadata;
   memcpy(md->metadata, info.metadata.umd_metadata, sizeof(md->metadata));

   return true;
}

static VkResult
radv_amdgpu_winsys_bo_make_resident(struct radeon_winsys *_ws, struct radeon_winsys_bo *_bo, bool resident)
{
   struct radv_amdgpu_winsys *ws = radv_amdgpu_winsys(_ws);
   struct radv_amdgpu_winsys_bo *bo = radv_amdgpu_winsys_bo(_bo);
   if (bo->base.is_local || ws->debug_all_bos)
      return VK_SUCCESS;
   if (resident)
      return radv_amdgpu_global_bo_list_add(ws, bo);
   radv_amdgpu_global_bo_list_del(ws, bo);
   return VK_SUCCESS;
}

static int
radv_amdgpu_bo_va_compare(const void *a, const void *b)
{
   const struct radv_amdgpu_winsys_bo *bo_a = *(const struct radv_amdgpu_winsys_bo *const *)a;
   const struct radv_amdgpu_winsys_bo *bo_b = *(const struct radv_amdgpu_winsys_bo *const *)b;
   return bo_a->base.va < bo_b->base.va ? -1 : bo_a->base.va > bo_b->base.va ? 1 : 0;
}

static void
radv_amdgpu_dump_bo_log(struct radeon_winsys *_ws, FILE *file)
{
   struct radv_amdgpu_winsys *ws = radv_amdgpu_winsys(_ws);
   struct radv_amdgpu_winsys_bo_log *bo_log;

   if (!ws->debug_log_bos)
      return;

   u_rwlock_rdlock(&ws->log_bo_list_lock);
   LIST_FOR_EACH_ENTRY (bo_log, &ws->log_bo_list, list) {
      if (bo_log->virtual_mapping) {
         fprintf(file, "timestamp=%llu, VA=%.16llx-%.16llx, mapped_to=%.16llx\n", (long long)bo_log->timestamp,
                 (long long)radv_amdgpu_canonicalize_va(bo_log->va),
                 (long long)radv_amdgpu_canonicalize_va(bo_log->va + bo_log->size),
                 (long long)radv_amdgpu_canonicalize_va(bo_log->mapped_va));
      } else {
         fprintf(file, "timestamp=%llu, VA=%.16llx-%.16llx, destroyed=%d, is_virtual=%d\n",
                 (long long)bo_log->timestamp, (long long)radv_amdgpu_canonicalize_va(bo_log->va),
                 (long long)radv_amdgpu_canonicalize_va(bo_log->va + bo_log->size), bo_log->destroyed,
                 bo_log->is_virtual);
      }
   }
   u_rwlock_rdunlock(&ws->log_bo_list_lock);
}

static void
radv_amdgpu_dump_bo_ranges(struct radeon_winsys *_ws, FILE *file)
{
   struct radv_amdgpu_winsys *ws = radv_amdgpu_winsys(_ws);
   if (ws->debug_all_bos) {
      struct radv_amdgpu_winsys_bo **bos = NULL;
      int i = 0;

      u_rwlock_rdlock(&ws->global_bo_list.lock);
      bos = malloc(sizeof(*bos) * ws->global_bo_list.count);
      if (!bos) {
         u_rwlock_rdunlock(&ws->global_bo_list.lock);
         fprintf(file, "  Failed to allocate memory to sort VA ranges for dumping\n");
         return;
      }

      for (i = 0; i < ws->global_bo_list.count; i++) {
         bos[i] = ws->global_bo_list.bos[i];
      }
      qsort(bos, ws->global_bo_list.count, sizeof(bos[0]), radv_amdgpu_bo_va_compare);

      for (i = 0; i < ws->global_bo_list.count; ++i) {
         fprintf(file, "  VA=%.16llx-%.16llx, handle=%d\n", (long long)radv_amdgpu_canonicalize_va(bos[i]->base.va),
                 (long long)radv_amdgpu_canonicalize_va(bos[i]->base.va + bos[i]->base.size), bos[i]->bo_handle);
      }
      free(bos);
      u_rwlock_rdunlock(&ws->global_bo_list.lock);
   } else
      fprintf(file, "  To get BO VA ranges, please specify RADV_DEBUG=allbos\n");
}

static bool
radv_amdgpu_bo_wait_for_idle(struct radeon_winsys *_ws, struct radeon_winsys_bo *_bo)
{
   struct radv_amdgpu_winsys *ws = radv_amdgpu_winsys(_ws);
   struct radv_amdgpu_winsys_bo *bo = radv_amdgpu_winsys_bo(_bo);
   bool buffer_busy = true;

   int r = ac_drm_bo_wait_for_idle(ws->dev, bo->bo, OS_TIMEOUT_INFINITE, &buffer_busy);
   if (r)
      fprintf(stderr, "radv/amdgpu: amdgpu_bo_wait_for_idle failed: %d\n", r);

   return !r && !buffer_busy;
}

void
radv_amdgpu_bo_init_functions(struct radv_amdgpu_winsys *ws)
{
   ws->base.buffer_create = radv_amdgpu_winsys_bo_create;
   ws->base.buffer_destroy = radv_amdgpu_winsys_bo_destroy;
   ws->base.buffer_map = radv_amdgpu_winsys_bo_map;
   ws->base.buffer_unmap = radv_amdgpu_winsys_bo_unmap;
   ws->base.buffer_from_ptr = radv_amdgpu_winsys_bo_from_ptr;
   ws->base.buffer_from_fd = radv_amdgpu_winsys_bo_from_fd;
   ws->base.buffer_get_fd = radv_amdgpu_winsys_get_fd;
   ws->base.buffer_set_metadata = radv_amdgpu_winsys_bo_set_metadata;
   ws->base.buffer_get_metadata = radv_amdgpu_winsys_bo_get_metadata;
   ws->base.buffer_virtual_bind = radv_amdgpu_winsys_bo_virtual_bind;
   ws->base.buffer_get_flags_from_fd = radv_amdgpu_bo_get_flags_from_fd;
   ws->base.buffer_make_resident = radv_amdgpu_winsys_bo_make_resident;
   ws->base.dump_bo_ranges = radv_amdgpu_dump_bo_ranges;
   ws->base.dump_bo_log = radv_amdgpu_dump_bo_log;
   ws->base.bo_wait_for_idle = radv_amdgpu_bo_wait_for_idle;
}
