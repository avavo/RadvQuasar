/* Copyright 2026 Quasar. SPDX-License-Identifier: MIT */
#ifndef VK_QUASAR_POLICY_H
#define VK_QUASAR_POLICY_H
#include "vulkan/vulkan_quasar.h"
#include <stdbool.h>
#define QS_MAX_SESSIONS 16
#define QS_MAX_FRAMES 64
#define QS_MAX_THREADS 8
#define QS_MAX_WORK_NS UINT64_C(2000000000)

struct qs_frame {
   VkFrameTargetInfoQUASAR target;
   uint64_t estimated_gpu_ns;
   bool retired;
};
struct qs_session {
   uint64_t id, highest_frame, sequence, report_sequence;
   VkPerformanceSessionCreateInfoQUASAR config;
   uint32_t thread_count;
   int32_t tids[QS_MAX_THREADS];
   struct qs_frame frames[QS_MAX_FRAMES];
   VkFrameWorkReportQUASAR report;
   uint64_t report_start_ns;
   bool dirty, report_pending;
   VkPerformanceTelemetryQUASAR telemetry;
};
struct qs_policy {
   uint64_t next_id, submit_count;
   struct qs_session sessions[QS_MAX_SESSIONS];
};
struct qs_job {
   uint64_t id, sequence, report_sequence;
   VkPerformanceSessionCreateInfoQUASAR config;
   uint32_t thread_count;
   int32_t tids[QS_MAX_THREADS];
   bool report_pending;
   VkFrameWorkReportQUASAR report;
   uint64_t report_start_ns;
};
void qs_init(struct qs_policy *p);
struct qs_session *qs_find(struct qs_policy *p, uint64_t id);
VkResult qs_create(struct qs_policy *p, const VkPerformanceSessionCreateInfoQUASAR *info,
                   const int32_t *tids, uint32_t count, uint64_t *id, uint64_t now);
VkResult qs_destroy(struct qs_policy *p, uint64_t id);
VkResult qs_set_hint(struct qs_policy *p, uint64_t id, const VkPerformanceHintInfoQUASAR *info, uint64_t now);
VkResult qs_set_target(struct qs_policy *p, uint64_t id, const VkFrameTargetInfoQUASAR *target, uint64_t now);
VkResult qs_report(struct qs_policy *p, uint64_t id, const VkFrameWorkReportQUASAR *report, uint64_t now);
VkResult qs_cancel(struct qs_policy *p, uint64_t id, uint64_t frame_id);
VkResult qs_advice(struct qs_policy *p, uint64_t id, uint64_t frame_id, uint64_t now, VkFramePacingAdviceQUASAR *out);
bool qs_valid_execution(VkQuasarExecutionGoalQUASAR goal, VkFlags flags, uint64_t estimated);
VkResult qs_check_submit(struct qs_policy *p, uint64_t id, uint64_t frame_id);
void qs_record_submit(struct qs_policy *p, uint64_t id, uint64_t frame_id,
                      VkQuasarPerformancePreferenceQUASAR preference,
                      VkQuasarExecutionGoalQUASAR goal, VkFlags flags, uint64_t estimated_gpu_ns, uint64_t now);
bool qs_take_job(struct qs_session *s, struct qs_job *job);
void qs_backend_feedback(struct qs_policy *p, const struct qs_job *job,
                         VkQuasarFeedbackStatusQUASAR status, VkFlags reasons, uint64_t now);
#endif
