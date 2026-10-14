/* Copyright 2026 Quasar. SPDX-License-Identifier: MIT */
#include "vk_quasar_policy.h"
#include <string.h>
#include <limits.h>
#define INVALID VK_ERROR_VALIDATION_FAILED_EXT

static void increment(uint64_t *n) { if (*n != UINT64_MAX) ++*n; }
static bool duration(uint64_t n) { return n > 0 && n <= QS_MAX_WORK_NS; }
static bool preference(VkQuasarPerformancePreferenceQUASAR p) { return p >= VK_QUASAR_PERFORMANCE_DEFAULT && p <= VK_QUASAR_PERFORMANCE_MAX; }
static bool energy(VkQuasarEnergyGoalQUASAR e) { return e >= VK_QUASAR_ENERGY_DEFAULT && e <= VK_QUASAR_ENERGY_SUSTAINED; }
static struct qs_frame *find_frame(struct qs_session *s, uint64_t id)
{
   for (unsigned i = 0; i < QS_MAX_FRAMES; ++i)
      if (s->frames[i].target.frameId == id && id) return &s->frames[i];
   return NULL;
}
static void changed(struct qs_session *s, uint64_t now)
{
   increment(&s->sequence);
   s->dirty = true;
   s->telemetry.requestSequence = s->sequence;
   s->telemetry.sampleTimestampNs = now;
   s->telemetry.status = VK_QUASAR_FEEDBACK_RECEIVED;
   s->telemetry.reasonFlags = 0;
}
void qs_init(struct qs_policy *p) { memset(p, 0, sizeof(*p)); p->next_id = 1; }
struct qs_session *qs_find(struct qs_policy *p, uint64_t id)
{
   for (unsigned i = 0; i < QS_MAX_SESSIONS; ++i)
      if (p->sessions[i].id == id && id) return &p->sessions[i];
   return NULL;
}
VkResult qs_create(struct qs_policy *p, const VkPerformanceSessionCreateInfoQUASAR *info,
                   const int32_t *tids, uint32_t count, uint64_t *id, uint64_t now)
{
   if (!info || !id || info->sType != VK_STRUCTURE_TYPE_PERFORMANCE_SESSION_CREATE_INFO_QUASAR ||
       !preference(info->preference) || !energy(info->energyGoal) ||
       info->ownership < VK_QUASAR_OWNERSHIP_QUASAR_MANAGED || info->ownership > VK_QUASAR_OWNERSHIP_APPLICATION_MANAGED ||
       !duration(info->targetWorkDurationNs) || count > QS_MAX_THREADS || (count && !tids)) return INVALID;
   for (unsigned i = 0; i < count; ++i) {
      if (tids[i] <= 0) return INVALID;
      for (unsigned j = 0; j < i; ++j) if (tids[i] == tids[j]) return INVALID;
   }
   for (unsigned i = 0; i < QS_MAX_SESSIONS; ++i) {
      struct qs_session *s = &p->sessions[i];
      if (s->id) continue;
      if (p->next_id == UINT64_MAX) return VK_ERROR_TOO_MANY_OBJECTS;
      memset(s, 0, sizeof(*s));
      s->id = p->next_id++;
      s->config = *info; s->config.pNext = NULL;
      s->thread_count = count;
      if (count) memcpy(s->tids, tids, count * sizeof(*tids));
      s->telemetry.validMask = VK_QUASAR_TELEMETRY_POLICY_BIT | VK_QUASAR_TELEMETRY_COUNTERS_BIT;
      s->telemetry.requestedPreference = info->preference;
      s->telemetry.lastSubmitPreference = VK_QUASAR_PERFORMANCE_INHERIT;
      s->telemetry.energyGoal = info->energyGoal;
      changed(s, now); *id = s->id; return VK_SUCCESS;
   }
   return VK_ERROR_TOO_MANY_OBJECTS;
}
VkResult qs_destroy(struct qs_policy *p, uint64_t id)
{
   struct qs_session *s = qs_find(p, id);
   if (!s) return INVALID;
   memset(s, 0, sizeof(*s)); return VK_SUCCESS;
}
VkResult qs_set_hint(struct qs_policy *p, uint64_t id, const VkPerformanceHintInfoQUASAR *info, uint64_t now)
{
   struct qs_session *s = qs_find(p, id);
   if (!s || !info || info->sType != VK_STRUCTURE_TYPE_PERFORMANCE_HINT_INFO_QUASAR ||
       info->pNext || !preference(info->preference) || !energy(info->energyGoal) || !duration(info->targetWorkDurationNs)) return INVALID;
   s->config.preference = info->preference; s->config.energyGoal = info->energyGoal;
   s->config.targetWorkDurationNs = info->targetWorkDurationNs;
   s->telemetry.requestedPreference = info->preference; s->telemetry.energyGoal = info->energyGoal;
   changed(s, now); return VK_SUCCESS;
}
VkResult qs_set_target(struct qs_policy *p, uint64_t id, const VkFrameTargetInfoQUASAR *t, uint64_t now)
{
   struct qs_session *s = qs_find(p, id);
   const VkFlags required = VK_QUASAR_FRAME_TARGET_PRODUCTION_BIT | VK_QUASAR_FRAME_TARGET_WORK_BUDGET_BIT;
   if (!s || !t || t->sType != VK_STRUCTURE_TYPE_FRAME_TARGET_INFO_QUASAR || t->pNext ||
       !t->frameId || t->frameId <= s->highest_frame || t->timeDomain != VK_TIME_DOMAIN_CLOCK_MONOTONIC_KHR ||
       (t->validMask & required) != required || (t->validMask & ~15u) ||
       !t->productionStartNs || t->productionStartNs > INT64_MAX ||
       !duration(t->targetWorkDurationNs) || t->lowLatency > 1 ||
       ((t->validMask & VK_QUASAR_FRAME_TARGET_PERIOD_BIT) && !duration(t->targetPeriodNs)) ||
       ((t->validMask & VK_QUASAR_FRAME_TARGET_RENDER_DEADLINE_BIT) &&
        (t->renderDeadlineNs <= t->productionStartNs || t->renderDeadlineNs > INT64_MAX))) return INVALID;
   struct qs_frame *slot = NULL;
   for (unsigned i = 0; i < QS_MAX_FRAMES; ++i) {
      struct qs_frame *f = &s->frames[i];
      if (!f->target.frameId) { slot = f; break; }
      if (f->retired && (!slot || f->target.frameId < slot->target.frameId)) slot = f;
   }
   if (!slot) return VK_ERROR_TOO_MANY_OBJECTS;
   slot->target = *t; slot->target.pNext = NULL; slot->retired = false; slot->estimated_gpu_ns = 0;
   s->highest_frame = t->frameId;
   s->config.targetWorkDurationNs = t->targetWorkDurationNs;
   changed(s, now); return VK_SUCCESS;
}
VkResult qs_report(struct qs_policy *p, uint64_t id, const VkFrameWorkReportQUASAR *r, uint64_t now)
{
   struct qs_session *s = qs_find(p, id);
   struct qs_frame *f = s && r ? find_frame(s, r->frameId) : NULL;
   if (!f || f->retired || !r || r->sType != VK_STRUCTURE_TYPE_FRAME_WORK_REPORT_QUASAR || r->pNext ||
       !(r->validMask & VK_QUASAR_REPORT_TOTAL_BIT) || (r->validMask & ~15u) ||
       !duration(r->actualCriticalPathNs) ||
       now < f->target.productionStartNs || r->actualCriticalPathNs > now - f->target.productionStartNs ||
       ((r->validMask & VK_QUASAR_REPORT_BOTTLENECK_BIT) &&
        (r->bottleneck < VK_QUASAR_BOTTLENECK_UNKNOWN || r->bottleneck > VK_QUASAR_BOTTLENECK_MIXED)) ||
       ((r->validMask & VK_QUASAR_REPORT_CPU_BIT) && r->actualCpuStageWallNs > r->actualCriticalPathNs) ||
       ((r->validMask & VK_QUASAR_REPORT_GPU_BIT) && r->actualGpuStageWallNs > r->actualCriticalPathNs)) return INVALID;
   if (s->report_pending) increment(&s->telemetry.coalescedReportCount);
   s->report = *r; s->report.pNext = NULL;
   if (!(r->validMask & VK_QUASAR_REPORT_CPU_BIT)) s->report.actualCpuStageWallNs = 0;
   if (!(r->validMask & VK_QUASAR_REPORT_GPU_BIT)) s->report.actualGpuStageWallNs = 0;
   if (!(r->validMask & VK_QUASAR_REPORT_BOTTLENECK_BIT)) s->report.bottleneck = VK_QUASAR_BOTTLENECK_UNKNOWN;
   s->report_start_ns = f->target.productionStartNs;
   s->report_pending = true; f->retired = true;
   increment(&s->report_sequence);
   s->telemetry.lastFrameId = r->frameId;
   s->telemetry.actualCriticalPathNs = s->report.actualCriticalPathNs;
   s->telemetry.actualCpuStageWallNs = s->report.actualCpuStageWallNs;
   s->telemetry.actualGpuStageWallNs = s->report.actualGpuStageWallNs;
   s->telemetry.workReportValidMask = r->validMask;
   s->telemetry.workReportTimestampNs = now;
   s->telemetry.reportedBottleneck = s->report.bottleneck;
   s->telemetry.validMask |= VK_QUASAR_TELEMETRY_WORK_REPORT_BIT;
   changed(s, now); return VK_SUCCESS;
}
VkResult qs_cancel(struct qs_policy *p, uint64_t id, uint64_t frame_id)
{
   struct qs_session *s = qs_find(p, id);
   struct qs_frame *f = s ? find_frame(s, frame_id) : NULL;
   if (!f || f->retired) return INVALID;
   f->retired = true; return VK_SUCCESS; /* Retires metadata, never GPU work. */
}
VkResult qs_advice(struct qs_policy *p, uint64_t id, uint64_t frame_id, uint64_t now, VkFramePacingAdviceQUASAR *out)
{
   struct qs_session *s = qs_find(p, id);
   struct qs_frame *f = s ? find_frame(s, frame_id) : NULL;
   if (!f || !out || out->sType != VK_STRUCTURE_TYPE_FRAME_PACING_ADVICE_QUASAR || out->pNext) return INVALID;
   uint64_t cost = s->report.validMask & VK_QUASAR_REPORT_TOTAL_BIT ? s->report.actualCriticalPathNs : f->target.targetWorkDurationNs;
   /* A GPU estimate is a lower bound on production, not a CPU+GPU sum. */
   if (f->estimated_gpu_ns > cost) cost = f->estimated_gpu_ns;
   out->frameId = frame_id; out->estimatedWorkDurationNs = cost;
   out->lowLatency = f->target.lowLatency || s->telemetry.lastExecutionGoal == VK_QUASAR_EXECUTION_LATENCY;
   out->recommendedStartNs = f->target.productionStartNs;
   out->deadlineAlreadyMissed = false;
   out->status = VK_QUASAR_FEEDBACK_NO_ACTION;
   if (f->target.validMask & VK_QUASAR_FRAME_TARGET_RENDER_DEADLINE_BIT) {
      uint64_t deadline = f->target.renderDeadlineNs;
      out->recommendedStartNs = deadline > cost ? deadline - cost : 0;
      out->deadlineAlreadyMissed = now >= deadline;
      out->status = out->deadlineAlreadyMissed ? VK_QUASAR_FEEDBACK_EXPIRED : VK_QUASAR_FEEDBACK_RECEIVED;
   }
   return VK_SUCCESS;
}
bool qs_valid_execution(VkQuasarExecutionGoalQUASAR goal, VkFlags flags, uint64_t estimated)
{
   return goal >= VK_QUASAR_EXECUTION_DEFAULT && goal <= VK_QUASAR_EXECUTION_THROUGHPUT &&
          !(flags & ~2047u) && estimated <= QS_MAX_WORK_NS &&
          !((flags & VK_QUASAR_WORKLOAD_FRAME_CRITICAL_BIT) && (flags & VK_QUASAR_WORKLOAD_BACKGROUND_BIT)) &&
          !((flags & VK_QUASAR_WORKLOAD_BURST_BIT) && (flags & VK_QUASAR_WORKLOAD_CONTINUOUS_BIT));
}
VkResult qs_check_submit(struct qs_policy *p, uint64_t id, uint64_t frame_id)
{
   if (!id) return frame_id ? INVALID : VK_SUCCESS;
   struct qs_session *s = qs_find(p, id);
   if (!s) return INVALID;
   if (!frame_id) return VK_SUCCESS;
   struct qs_frame *f = find_frame(s, frame_id);
   return f && !f->retired ? VK_SUCCESS : INVALID;
}
void qs_record_submit(struct qs_policy *p, uint64_t id, uint64_t frame_id,
                      VkQuasarPerformancePreferenceQUASAR pref,
                      VkQuasarExecutionGoalQUASAR goal, VkFlags flags, uint64_t estimated, uint64_t now)
{
   increment(&p->submit_count);
   struct qs_session *s = qs_find(p, id);
   if (!s) return;
   increment(&s->telemetry.submitCount);
   if (flags & VK_QUASAR_WORKLOAD_FRAME_CRITICAL_BIT) increment(&s->telemetry.criticalSubmitCount);
   s->telemetry.lastExecutionGoal = goal; s->telemetry.lastWorkloadFlags = flags;
   s->telemetry.sampleTimestampNs = now;
   s->telemetry.lastSubmitPreference = pref == VK_QUASAR_PERFORMANCE_INHERIT ? s->config.preference : pref;
   s->telemetry.reasonFlags |= VK_QUASAR_REASON_SCHEDULER_UNAVAILABLE_BIT;
   struct qs_frame *f = find_frame(s, frame_id);
   if (f && estimated > f->estimated_gpu_ns) f->estimated_gpu_ns = estimated;
   if (f && (f->target.validMask & VK_QUASAR_FRAME_TARGET_RENDER_DEADLINE_BIT) && now >= f->target.renderDeadlineNs) {
      increment(&s->telemetry.expiredDeadlineCount);
      s->telemetry.reasonFlags |= VK_QUASAR_REASON_EXPIRED_BIT;
   }
}
bool qs_take_job(struct qs_session *s, struct qs_job *job)
{
   if (!s->id || !s->dirty) return false;
   *job = (struct qs_job){ .id = s->id, .sequence = s->sequence, .report_sequence = s->report_sequence,
                           .config = s->config, .thread_count = s->thread_count,
                           .report_pending = s->report_pending, .report = s->report,
                           .report_start_ns = s->report_start_ns };
   memcpy(job->tids, s->tids, sizeof(job->tids));
   s->dirty = s->report_pending = false;
   return true;
}
void qs_backend_feedback(struct qs_policy *p, const struct qs_job *job,
                         VkQuasarFeedbackStatusQUASAR status, VkFlags reasons, uint64_t now)
{
   struct qs_session *s = qs_find(p, job->id);
   if (!s) return; /* A destroyed/reused slot cannot receive stale feedback. */
   if (status == VK_QUASAR_FEEDBACK_FORWARDED) increment(&s->telemetry.forwardedCount);
   s->telemetry.backendTimestampNs = now;
   if (s->sequence == job->sequence) { s->telemetry.status = status; s->telemetry.reasonFlags |= reasons; }
}
