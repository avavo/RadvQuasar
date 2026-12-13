/* SPDX-License-Identifier: MIT */
#ifndef VK_XCLIPSE_ADPF_QUEUE_H
#define VK_XCLIPSE_ADPF_QUEUE_H

#include <stdbool.h>
#include <stdint.h>

/* A short backlog bounds memory and keeps reports recent if the Android
 * performance service briefly falls behind the presenting thread. */
#define VK_XCLIPSE_ADPF_REPORT_QUEUE_SIZE 16

struct vk_xclipse_adpf_report_queue {
   int64_t duration_ns[VK_XCLIPSE_ADPF_REPORT_QUEUE_SIZE];
   unsigned head;
   unsigned count;
   unsigned dropped;
};

/* The caller serializes access to this queue. When full, discard the oldest
 * report so ADPF receives current frame timings instead of stale backlog. */
static inline void
vk_xclipse_adpf_report_queue_push(struct vk_xclipse_adpf_report_queue *queue, int64_t duration_ns)
{
   if (queue->count == VK_XCLIPSE_ADPF_REPORT_QUEUE_SIZE) {
      queue->head = (queue->head + 1) % VK_XCLIPSE_ADPF_REPORT_QUEUE_SIZE;
      queue->count--;
      queue->dropped++;
   }

   const unsigned tail = (queue->head + queue->count) % VK_XCLIPSE_ADPF_REPORT_QUEUE_SIZE;
   queue->duration_ns[tail] = duration_ns;
   queue->count++;
}

static inline bool
vk_xclipse_adpf_report_queue_pop(struct vk_xclipse_adpf_report_queue *queue, int64_t *duration_ns)
{
   if (!queue->count)
      return false;

   *duration_ns = queue->duration_ns[queue->head];
   queue->head = (queue->head + 1) % VK_XCLIPSE_ADPF_REPORT_QUEUE_SIZE;
   queue->count--;
   return true;
}

#endif /* VK_XCLIPSE_ADPF_QUEUE_H */
