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

#ifndef RADV_AMDGPU_BO_H
#define RADV_AMDGPU_BO_H

#include "radv_amdgpu_winsys.h"

struct radv_amdgpu_winsys_bo_log {
   struct list_head list;
   uint64_t va;
   uint64_t size;
   uint64_t timestamp; /* CPU timestamp */
   uint64_t mapped_va;
   uint8_t is_virtual : 1;
   uint8_t destroyed : 1;
   uint8_t virtual_mapping : 1;
};

struct radv_amdgpu_winsys_bo {
   struct radeon_winsys_bo base;
   amdgpu_va_handle va_handle;
   uint32_t flags;
   uint8_t priority;

   ac_drm_bo bo;
   uint32_t bo_handle;

   void *cpu_map;

   bool emulate_sparse_residency;

   unsigned quasar_alignment;
   /* One-based index, protected by global_bo_list.lock. Zero means absent. */
   uint32_t quasar_global_slot;
   uint32_t quasar_resident_slot;
   uint32_t quasar_fresh_slot; /* one-based, cleared on accepted submission */
   uint64_t quasar_fresh_seq;  /* quasar_resident.fresh_seq when queued */

   /* Counted by radv_xclipse_bo_churn() at create? Read back at destroy, so imports (never counted)
    * are not subtracted. */
   bool quasar_tracked_alloc;

   /* QUASAR_BOK_*: what kind of BO this is, for the WoW64 submit trace (live counts). */
   uint8_t quasar_kind;
};

enum quasar_bo_kind {
   QUASAR_BOK_LOCAL,      /* VM_ALWAYS_VALID, never in a BO list */
   QUASAR_BOK_OTHER,      /* own, not exportable, not always-valid */
   QUASAR_BOK_EXPORT,     /* own, exportable: in the global list, so in every submission */
   QUASAR_BOK_EXPORT_RES, /* own, exportable, kept out of BO lists (RADEON_FLAG_XCLIPSE_SUBMIT_RESIDENT) */
   QUASAR_BOK_IMPORT,     /* fd / dma-buf import */
   QUASAR_BOK_USERPTR,    /* host pointer: in the global list, so in every submission */
   QUASAR_BOK_USERPTR_RES, /* host pointer kept out of BO lists (submit_resident bit 1) */
   QUASAR_BOK_VIRTUAL,    /* sparse */
   QUASAR_BOK_COUNT,
};

static inline struct radv_amdgpu_winsys_bo *
radv_amdgpu_winsys_bo(struct radeon_winsys_bo *bo)
{
   return (struct radv_amdgpu_winsys_bo *)bo;
}

void radv_amdgpu_bo_init_functions(struct radv_amdgpu_winsys *ws);

void radv_quasar_release_cached_bo(void *object, void *context);

#endif /* RADV_AMDGPU_BO_H */
