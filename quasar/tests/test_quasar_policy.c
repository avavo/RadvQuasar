/* Copyright 2026 Quasar. SPDX-License-Identifier: MIT */
/* Behavioral tests with injected time; do not claim GPU or ADPF execution. */
#include "vk_quasar_policy.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static VkPerformanceSessionCreateInfoQUASAR config(void)
{
   return (VkPerformanceSessionCreateInfoQUASAR){
      .sType = VK_STRUCTURE_TYPE_PERFORMANCE_SESSION_CREATE_INFO_QUASAR,
      .preference = VK_QUASAR_PERFORMANCE_HIGH,
      .energyGoal = VK_QUASAR_ENERGY_SUSTAINED,
      .targetWorkDurationNs = 14666667,
   };
}
static VkFrameTargetInfoQUASAR target(uint64_t id)
{
   return (VkFrameTargetInfoQUASAR){
      .sType = VK_STRUCTURE_TYPE_FRAME_TARGET_INFO_QUASAR,
      .frameId = id, .timeDomain = VK_TIME_DOMAIN_CLOCK_MONOTONIC_KHR,
      .validMask = 15, .productionStartNs = 1000000000,
      .targetPeriodNs = 16666667, .targetWorkDurationNs = 14666667,
      .renderDeadlineNs = 1014666667, .lowLatency = true,
   };
}
int main(void)
{
   struct qs_policy *p = calloc(1, sizeof(*p));
   assert(p); qs_init(p);
   VkPerformanceSessionCreateInfoQUASAR cfg = config();
   uint64_t id = 0;
   assert(qs_create(p, &cfg, NULL, 0, &id, 1000000000) == VK_SUCCESS);
   assert(id && qs_find(p, id));
   VkFrameTargetInfoQUASAR t = target(1);
   assert(qs_set_target(p, id, &t, 1000000000) == VK_SUCCESS);
   assert(qs_set_target(p, id, &t, 1000000000) == VK_ERROR_VALIDATION_FAILED_EXT);
   VkFramePacingAdviceQUASAR advice = { .sType = VK_STRUCTURE_TYPE_FRAME_PACING_ADVICE_QUASAR };
   assert(qs_advice(p, id, 1, 1000000000, &advice) == VK_SUCCESS);
   assert(advice.recommendedStartNs == 1000000000 && advice.lowLatency && !advice.deadlineAlreadyMissed);
   assert(qs_advice(p, id, 1, 1020000000, &advice) == VK_SUCCESS);
   assert(advice.deadlineAlreadyMissed && advice.status == VK_QUASAR_FEEDBACK_EXPIRED);
   assert(qs_check_submit(p, id, 1) == VK_SUCCESS);
   qs_record_submit(p, id, 1, VK_QUASAR_PERFORMANCE_INHERIT, VK_QUASAR_EXECUTION_LATENCY,
                    VK_QUASAR_WORKLOAD_FRAME_CRITICAL_BIT, 18000000, 1020000000);
   assert(qs_advice(p, id, 1, 1000000000, &advice) == VK_SUCCESS);
   assert(advice.estimatedWorkDurationNs == 18000000);
   assert(qs_find(p, id)->telemetry.expiredDeadlineCount == 1);
   assert(qs_find(p, id)->telemetry.lastSubmitPreference == VK_QUASAR_PERFORMANCE_HIGH);
   assert(qs_find(p, id)->telemetry.reasonFlags & VK_QUASAR_REASON_SCHEDULER_UNAVAILABLE_BIT);
   VkFrameWorkReportQUASAR r = { .sType = VK_STRUCTURE_TYPE_FRAME_WORK_REPORT_QUASAR,
      .frameId = 1, .validMask = 7, .actualCriticalPathNs = 14000000,
      .actualCpuStageWallNs = 12000000, .actualGpuStageWallNs = 9000000 };
   /* Overlap is valid: CPU+GPU can exceed the separately measured total. */
   assert(qs_report(p, id, &r, 1020000000) == VK_SUCCESS);
   assert(qs_report(p, id, &r, 1020000000) == VK_ERROR_VALIDATION_FAILED_EXT);
   assert(qs_check_submit(p, id, 1) == VK_ERROR_VALIDATION_FAILED_EXT);
   assert(qs_find(p, id)->telemetry.workReportValidMask == 7);
   struct qs_job old;
   assert(qs_take_job(qs_find(p, id), &old));
   VkPerformanceHintInfoQUASAR hint = { .sType = VK_STRUCTURE_TYPE_PERFORMANCE_HINT_INFO_QUASAR,
      .preference = VK_QUASAR_PERFORMANCE_DEFAULT, .energyGoal = VK_QUASAR_ENERGY_EFFICIENCY,
      .targetWorkDurationNs = 33333333 };
   assert(qs_set_hint(p, id, &hint, 1030000000) == VK_SUCCESS);
   qs_backend_feedback(p, &old, VK_QUASAR_FEEDBACK_FORWARDED, 0, 1040000000);
   assert(qs_find(p, id)->telemetry.status == VK_QUASAR_FEEDBACK_RECEIVED);
   assert(qs_find(p, id)->telemetry.forwardedCount == 1);
   t = target(2); assert(qs_set_target(p, id, &t, 1000000000) == VK_SUCCESS);
   r.frameId = 2; r.validMask = VK_QUASAR_REPORT_TOTAL_BIT;
   r.actualGpuStageWallNs = UINT64_MAX; /* Ignored field is sanitized. */
   assert(qs_report(p, id, &r, 1030000000) == VK_SUCCESS);
   assert(qs_find(p, id)->report.actualGpuStageWallNs == 0);
   for (uint64_t i = 3; i < QS_MAX_FRAMES + 3; ++i) { t = target(i); assert(qs_set_target(p, id, &t, 1000000000) == VK_SUCCESS); }
   t = target(QS_MAX_FRAMES + 3); assert(qs_set_target(p, id, &t, 1000000000) == VK_ERROR_TOO_MANY_OBJECTS);
   assert(qs_cancel(p, id, 3) == VK_SUCCESS);
   assert(qs_set_target(p, id, &t, 1000000000) == VK_SUCCESS);
   assert(qs_check_submit(p, id, 3) == VK_ERROR_VALIDATION_FAILED_EXT);
   assert(!qs_valid_execution(VK_QUASAR_EXECUTION_LATENCY, VK_QUASAR_WORKLOAD_FRAME_CRITICAL_BIT | VK_QUASAR_WORKLOAD_BACKGROUND_BIT, 0));
   assert(!qs_valid_execution(VK_QUASAR_EXECUTION_DEFAULT, 0x80000000u, 0));
   assert(qs_valid_execution(VK_QUASAR_EXECUTION_THROUGHPUT, VK_QUASAR_WORKLOAD_MEMORY_HEAVY_BIT, 2000000));
   uint64_t stale = id;
   assert(qs_destroy(p, id) == VK_SUCCESS);
   assert(qs_create(p, &cfg, NULL, 0, &id, 1000000000) == VK_SUCCESS && id != stale);
   qs_backend_feedback(p, &old, VK_QUASAR_FEEDBACK_FORWARDED, 0, 1040000000);
   assert(qs_find(p, id)->telemetry.forwardedCount == 0);
   assert(qs_check_submit(p, stale, 0) == VK_ERROR_VALIDATION_FAILED_EXT);
   for (unsigned i = 1; i < QS_MAX_SESSIONS; ++i) { uint64_t other; assert(qs_create(p, &cfg, NULL, 0, &other, 1000000000) == VK_SUCCESS); }
   assert(qs_create(p, &cfg, NULL, 0, &id, 1000000000) == VK_ERROR_TOO_MANY_OBJECTS);
   cfg.targetWorkDurationNs = UINT64_MAX;
   assert(qs_create(p, &cfg, NULL, 0, &id, 1000000000) == VK_ERROR_VALIDATION_FAILED_EXT);
   assert(!(qs_find(p, 2)->telemetry.validMask & (VK_QUASAR_TELEMETRY_GPU_FREQUENCY_BIT | VK_QUASAR_TELEMETRY_GPU_TEMPERATURE_BIT)));
   free(p); puts("quasar_policy=PASS bounded_sessions frames expiry overlap stale_feedback validity");
   return 0;
}
