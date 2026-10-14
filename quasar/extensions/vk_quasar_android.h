/* Copyright 2026 Quasar. SPDX-License-Identifier: MIT */
#ifndef VK_QUASAR_ANDROID_H
#define VK_QUASAR_ANDROID_H
#include "vk_quasar_policy.h"
struct qs_android;
struct qs_android *qs_android_init(void);
void qs_android_finish(struct qs_android *a);
void qs_android_remove(struct qs_android *a, uint64_t id);
VkQuasarFeedbackStatusQUASAR qs_android_apply(struct qs_android *a, const struct qs_job *job,
                                            VkFlags *reasons, uint64_t now);
bool qs_android_thermal(struct qs_android *a, int32_t *status);
bool qs_android_thread_owned(int32_t tid);
int32_t qs_android_current_thread(void);
#endif
