/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_VK_SYNC_H
#define QUASAR_VK_SYNC_H
#include "quasar_sync_policy.h"
#include "vk_sync.h"

static inline VkResult
quasar_vk_sync_wait_many(struct vk_device *device, uint32_t count, const struct vk_sync_wait *waits,
                         enum vk_sync_wait_flags flags, uint64_t deadline)
{
   const uint64_t started = quasar_profile_span_begin();
   VkResult result = vk_sync_wait_many(device, count, waits, flags, deadline);
   quasar_profile_span_end(started, false);
   return result;
}
#endif
