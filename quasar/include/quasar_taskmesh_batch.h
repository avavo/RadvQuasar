/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_TASKMESH_BATCH_H
#define QUASAR_TASKMESH_BATCH_H

#include <stdint.h>

/* Vulkan's minimum required maxTaskWorkGroupTotalCount, exposed by RADV. */
#define QUASAR_TASK_MAX_GROUPS (1u << 22)
#define QUASAR_TASK_BATCH_RECORD_BYTES 32u

static inline uint32_t
quasar_task_batch_count(uint32_t total, uint32_t capacity)
{
   return total / capacity + (total % capacity != 0);
}

static inline uint32_t
quasar_task_batch_size(uint32_t total, uint32_t base, uint32_t capacity)
{
   return base >= total ? 0 : (total - base < capacity ? total - base : capacity);
}

#endif
