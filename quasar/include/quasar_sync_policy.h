/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_SYNC_POLICY_H
#define QUASAR_SYNC_POLICY_H
#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef int (*quasar_fence_wait)(void *context, uint32_t handle, uint64_t deadline, bool availability);
int quasar_sync_prepare_export(void *context, uint32_t handle, uint64_t deadline,
                               bool has_availability, quasar_fence_wait wait);
int quasar_sync_wait_fd(int fd, unsigned timeout_ms);
uint64_t quasar_profile_span_begin(void);
void quasar_profile_span_end(uint64_t started, bool submission);
#ifdef __cplusplus
}
#endif
#endif
