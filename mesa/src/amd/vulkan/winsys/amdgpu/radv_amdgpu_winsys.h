#include "quasar_bo_pool.h"
/*
 * Copyright © 2016 Red Hat.
 * Copyright © 2016 Bas Nieuwenhuizen
 * based on amdgpu winsys.
 * Copyright © 2011 Marek Olšák <maraeo@gmail.com>
 * Copyright © 2015 Advanced Micro Devices, Inc.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef RADV_AMDGPU_WINSYS_H
#define RADV_AMDGPU_WINSYS_H

#include <pthread.h>
#include "util/list.h"
#include "util/rwlock.h"
#include "util/simple_mtx.h"
#include "ac_gpu_info.h"
#include "ac_linux_drm.h"
#include "radv_radeon_winsys.h"
#include "radv_amdgpu_winsys_public.h"

#include "vk_sync.h"
#include "vk_sync_timeline.h"

/**
 * Process-global per-GPU allocation tracker.
 *
 * Tracks userspace BO allocation counters across all winsys instances for
 * the same GPU within this process. This ensures VK_EXT_memory_budget
 * reports correct process-wide usage even with multiple VkInstance objects.
 */
struct radv_amdgpu_alloc_tracker {
   uintptr_t cookie;
   alignas(8) uint64_t allocated_vram;
   alignas(8) uint64_t allocated_vram_vis;
   alignas(8) uint64_t allocated_gtt;
   alignas(8) uint64_t allocated_secure;
   uint32_t refcount;
};

struct radv_amdgpu_winsys {
   struct radeon_winsys base;
   ac_drm_device *dev;
   struct quasar_bo_pool *quasar_pool;
   int fd;

   struct radeon_info info;

   bool debug_all_bos;
   bool debug_log_bos;
   bool dump_ibs;
   FILE *bo_history_logfile;
   bool debug_vm;
   bool gtt_spill;
   bool always_valid_bos;
   bool vm_pad_1page;
   enum radv_amdgpu_cs_domain_mode cs_domain_mode;

   struct radv_amdgpu_alloc_tracker *alloc_tracker;

   /* Global BO list */
   struct {
      struct radv_amdgpu_winsys_bo **bos;
      uint32_t count;
      uint32_t capacity;
      /* Packed mirror of bos[] as kernel entries, kept in sync under the
       * write lock (add/remove) so submit copies one memcpy instead of a
       * pointer-chasing gather. NULL after a failed realloc: submit then
       * falls back to the gather. bo->priority is immutable while listed
       * (only set at create/reuse, before listing), so the mirror cannot
       * go stale. */
      struct drm_amdgpu_bo_list_entry *packed;
      uint32_t packed_capacity;
      struct u_rwlock lock;
   } global_bo_list;

   /* Held for reading by a submission from its BO-list snapshot until the CS ioctls return, and for
    * writing to remove a BO from global_bo_list/quasar_resident. Additions do not take it.
    * Lock order: quasar_inflight, global_bo_list.lock, quasar_resident.lock. */
   struct u_rwlock quasar_inflight;


   /* BO log */
   struct u_rwlock log_bo_list_lock;
   struct list_head log_bo_list;

   simple_mtx_t vm_ioctl_lock;
   uint32_t vm_timeline_syncobj;
   uint64_t vm_timeline_seq_num;

   struct {
      /* A zero-allocated BO used to map the LOW address space of virtual allocations. */
      struct radeon_winsys_bo *bo;
      /* BO used to map the LOW address space of virtual allocations for write. */
      struct radeon_winsys_bo *wr_bo;
      simple_mtx_t lock;
   } null_prt_bug;

   /* Live BOs by kind (QUASAR_BOK_* in radv_amdgpu_bo.h), for the WoW64 submit trace. */
   uint32_t quasar_live[8];
   uint64_t quasar_live_bytes[8];

   /* Opaque-fd exports and host-pointer BOs kept out of BO lists (submit_resident). All of them are listed
    * again on the first submission after an idle gap, and with refresh_ns set also in slices about once
    * per refresh_ns each (quasar_resident_refresh_slice). The array is protected by global_bo_list.lock,
    * the refresh state by lock. */
   struct {
      uint32_t mode; /* RADV_XCLIPSE_SUBMIT_RESIDENT: bit 0 opaque-fd exports, bit 1 host-pointer imports */
      struct radv_amdgpu_winsys_bo **bos;
      uint32_t count;
      uint32_t capacity;
      uint64_t refresh_ns; /* 0 = only after an idle gap */
      uint64_t last_refresh_ns;
      uint64_t last_submit_ns;
      uint32_t cursor;
      uint32_t refreshes; /* full re-lists (p_atomic) */
      /* Resident BOs created or imported since the last submission: each is listed in at least the
       * first CS after its creation, because the kernel only writes the PTEs of a mapping made while
       * the VM was not ready (amdgpu_gem_va_update_vm) for BOs that a CS lists. Added and removed
       * under global_bo_list.lock held for writing; taken (and cleared) by submissions under the
       * read lock plus lock. */
      struct radv_amdgpu_winsys_bo **fresh;
      uint32_t fresh_count;
      uint32_t fresh_capacity;
      uint64_t fresh_seq; /* last fresh BO queued; written under global_bo_list.lock */
      simple_mtx_t lock;
   } quasar_resident;
};

static inline struct radv_amdgpu_winsys *
radv_amdgpu_winsys(struct radeon_winsys *base)
{
   return (struct radv_amdgpu_winsys *)base;
}

static inline uint32_t
radeon_to_amdgpu_priority(enum radeon_ctx_priority priority)
{
   switch (priority) {
   case RADEON_CTX_PRIORITY_REALTIME:
      return AMDGPU_CTX_PRIORITY_VERY_HIGH;
   case RADEON_CTX_PRIORITY_HIGH:
      return AMDGPU_CTX_PRIORITY_HIGH;
   case RADEON_CTX_PRIORITY_MEDIUM:
      return AMDGPU_CTX_PRIORITY_NORMAL;
   case RADEON_CTX_PRIORITY_LOW:
      return AMDGPU_CTX_PRIORITY_LOW;
   default:
      UNREACHABLE("Invalid context priority");
   }
}

#endif /* RADV_AMDGPU_WINSYS_H */
