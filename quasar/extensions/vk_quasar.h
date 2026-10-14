/* Copyright 2026 Quasar. SPDX-License-Identifier: MIT */
#ifndef VK_QUASAR_H
#define VK_QUASAR_H
#include "vulkan/vulkan_core.h"
struct vk_device;
struct vk_queue;
VkResult vk_quasar_device_init(struct vk_device *device);
void vk_quasar_device_finish(struct vk_device *device);
struct vk_quasar_submit_snapshot {
   uint64_t session_id, frame_id, estimated;
   VkQuasarPerformancePreferenceQUASAR preference;
   VkQuasarExecutionGoalQUASAR goal;
   VkFlags flags;
};
VkResult vk_quasar_prepare_submits(struct vk_queue *queue, uint32_t count, const VkSubmitInfo2 *submits,
                                   struct vk_quasar_submit_snapshot **snapshot);
void vk_quasar_commit_submits(struct vk_queue *queue, uint32_t count, struct vk_quasar_submit_snapshot *snapshot);
void vk_quasar_discard_submits(struct vk_quasar_submit_snapshot *snapshot);
#endif
