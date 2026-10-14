/* Copyright 2026 Quasar. SPDX-License-Identifier: MIT */
#include "vk_quasar.h"
#include "vk_quasar_policy.h"
#include "vk_quasar_android.h"
#include "vk_common_entrypoints.h"
#include "vk_device.h"
#include "vk_queue.h"
#include "vk_util.h"
#include "vk_xclipse_adpf.h"
#include "util/os_time.h"
#include "util/timespec.h"
#include <stdlib.h>
#include <string.h>

struct vk_quasar {
   struct vk_device *device;
   struct qs_android *backend;
   mtx_t lock;
   cnd_t wake;
   thrd_t worker;
   bool stop;
   bool thermal_valid;
   int32_t thermal_status;
   uint64_t thermal_timestamp;
   struct qs_policy policy;
};
static int worker(void *arg)
{
   struct vk_quasar *q = arg;
   struct qs_android *android = qs_android_init();
   q->backend = android;
   uint64_t native_ids[QS_MAX_SESSIONS] = {0};
   bool explicit_owner = false;
   uint64_t thermal_at = 0;
   mtx_lock(&q->lock);
   while (!q->stop && !vk_device_is_lost(q->device)) {
      struct qs_job jobs[QS_MAX_SESSIONS];
      uint64_t live[QS_MAX_SESSIONS] = {0};
      unsigned count = 0;
      uint64_t now = os_time_get_nano();
      for (unsigned i = 0; i < QS_MAX_SESSIONS; ++i) {
         struct qs_session *s = &q->policy.sessions[i];
         /* Bounded leases: an idle stream withdraws its platform request. */
         if (s->id && now >= s->telemetry.sampleTimestampNs && now - s->telemetry.sampleTimestampNs >= QS_MAX_WORK_NS) {
            s->dirty = false;
            s->telemetry.status = VK_QUASAR_FEEDBACK_NO_ACTION;
            s->telemetry.reasonFlags |= VK_QUASAR_REASON_INACTIVE_BIT;
         } else {
            live[i] = s->id;
            if (qs_take_job(s, &jobs[count])) ++count;
         }
      }
      mtx_unlock(&q->lock);
      for (unsigned i = 0; i < QS_MAX_SESSIONS; ++i) {
         bool present = false;
         for (unsigned j = 0; j < QS_MAX_SESSIONS; ++j) present |= native_ids[i] && native_ids[i] == live[j];
         if (native_ids[i] && !present) { qs_android_remove(android, native_ids[i]); native_ids[i] = 0; }
      }
      if (count && !explicit_owner) {
         vk_xclipse_adpf_disable_inferred();
         explicit_owner = true;
      }
      for (unsigned i = 0; i < count; ++i) {
         VkFlags reasons = 0;
         VkQuasarFeedbackStatusQUASAR status = qs_android_apply(android, &jobs[i], &reasons, now);
         bool found = false;
         for (unsigned j = 0; j < QS_MAX_SESSIONS; ++j) found |= native_ids[j] == jobs[i].id;
         if (!found) for (unsigned j = 0; j < QS_MAX_SESSIONS; ++j) if (!native_ids[j]) { native_ids[j] = jobs[i].id; break; }
         mtx_lock(&q->lock);
         qs_backend_feedback(&q->policy, &jobs[i], status, reasons, os_time_get_nano());
         mtx_unlock(&q->lock);
      }
      bool thermal_valid = false;
      int32_t thermal_status = 0;
      if (now - thermal_at >= UINT64_C(1000000000)) {
         thermal_at = now;
         thermal_valid = qs_android_thermal(android, &thermal_status);
      }
      mtx_lock(&q->lock);
      if (thermal_at == now) {
         q->thermal_valid = thermal_valid; q->thermal_status = thermal_status; q->thermal_timestamp = now;
      }
      bool pending = false;
      for (unsigned i = 0; i < QS_MAX_SESSIONS; ++i) pending |= q->policy.sessions[i].dirty;
      if (!q->stop && !pending) {
         struct timespec timeout;
         timespec_get(&timeout, TIME_UTC);
         timespec_add_msec(&timeout, &timeout, 200);
         cnd_timedwait(&q->wake, &q->lock, &timeout);
      }
   }
   mtx_unlock(&q->lock);
   /* Device teardown closes the backend after this thread's TLS destructors. */
   return 0;
}
VkResult vk_quasar_device_init(struct vk_device *device)
{
   device->quasar = NULL;
   if (!device->enabled_features.quasarPerformanceHints && !device->enabled_features.quasarExecutionHints &&
       !device->enabled_features.quasarFramePacingAdvice &&
       !device->enabled_features.quasarFrameControl && !device->enabled_features.quasarPerformanceTelemetry) return VK_SUCCESS;
   if ((device->enabled_features.quasarPerformanceHints && !device->enabled_extensions.QUASAR_performance_hints) ||
       (device->enabled_features.quasarExecutionHints && !device->enabled_extensions.QUASAR_execution_hints) ||
       (device->enabled_features.quasarFrameControl && !device->enabled_extensions.QUASAR_frame_control) ||
       (device->enabled_features.quasarPerformanceTelemetry && !device->enabled_extensions.QUASAR_performance_telemetry)) return VK_ERROR_EXTENSION_NOT_PRESENT;
   if ((device->enabled_features.quasarExecutionHints || device->enabled_features.quasarFrameControl) &&
       !device->enabled_features.quasarPerformanceHints) return VK_ERROR_FEATURE_NOT_PRESENT;
   if (device->enabled_features.quasarFramePacingAdvice && !device->enabled_features.quasarFrameControl) return VK_ERROR_FEATURE_NOT_PRESENT;
   struct vk_quasar *q = calloc(1, sizeof(*q));
   if (!q) return VK_ERROR_OUT_OF_HOST_MEMORY;
   if (mtx_init(&q->lock, mtx_plain) != thrd_success) { free(q); return VK_ERROR_OUT_OF_HOST_MEMORY; }
   if (cnd_init(&q->wake) != thrd_success) { mtx_destroy(&q->lock); free(q); return VK_ERROR_OUT_OF_HOST_MEMORY; }
   q->device = device; qs_init(&q->policy);
   if (thrd_create(&q->worker, worker, q) != thrd_success) { cnd_destroy(&q->wake); mtx_destroy(&q->lock); free(q); return VK_ERROR_OUT_OF_HOST_MEMORY; }
   device->quasar = q; return VK_SUCCESS;
}
void vk_quasar_device_finish(struct vk_device *device)
{
   struct vk_quasar *q = device->quasar;
   if (!q) return;
   mtx_lock(&q->lock); q->stop = true; cnd_signal(&q->wake); mtx_unlock(&q->lock);
   thrd_join(q->worker, NULL);
   qs_android_finish(q->backend);
   cnd_destroy(&q->wake); mtx_destroy(&q->lock); free(q); device->quasar = NULL;
}
#define GET_DEVICE(name, feature) VK_FROM_HANDLE(vk_device, device, name); \
   if (!device->enabled_features.feature || !device->quasar) return VK_ERROR_FEATURE_NOT_PRESENT; \
   if (vk_device_is_lost(device)) return VK_ERROR_DEVICE_LOST; \
   struct vk_quasar *q = device->quasar

VKAPI_ATTR VkResult VKAPI_CALL
vk_common_CreatePerformanceSessionQUASAR(VkDevice dev, const VkPerformanceSessionCreateInfoQUASAR *info, VkQuasarSessionIdQUASAR *id)
{
   GET_DEVICE(dev, quasarPerformanceHints);
   if (!info || !id) return VK_ERROR_VALIDATION_FAILED_EXT;
   const VkPerformanceSessionAndroidInfoQUASAR *android = vk_find_struct_const(info->pNext, PERFORMANCE_SESSION_ANDROID_INFO_QUASAR);
   if (info->pNext && (!android || info->pNext != (const void *)android || android->pNext)) return VK_ERROR_VALIDATION_FAILED_EXT;
   int32_t own = qs_android_current_thread();
   uint32_t count = android ? android->threadCount : (own > 0 ? 1 : 0);
   const int32_t *tids = android ? android->pThreadIds : &own;
   if (count > QS_MAX_THREADS || (count && !tids)) return VK_ERROR_VALIDATION_FAILED_EXT;
   for (unsigned i = 0; i < count; ++i) if (!qs_android_thread_owned(tids[i])) return VK_ERROR_NOT_PERMITTED_KHR;
   mtx_lock(&q->lock);
   /* One Quasar-owned controller per thread prevents conflicting sessions. */
   if (info->ownership == VK_QUASAR_OWNERSHIP_QUASAR_MANAGED) {
      for (unsigned i = 0; i < QS_MAX_SESSIONS; ++i) {
         struct qs_session *s = &q->policy.sessions[i];
         if (!s->id || s->config.ownership != VK_QUASAR_OWNERSHIP_QUASAR_MANAGED) continue;
         for (unsigned j = 0; j < s->thread_count; ++j) for (unsigned k = 0; k < count; ++k) {
            if (s->tids[j] == tids[k]) { mtx_unlock(&q->lock); return VK_ERROR_NOT_PERMITTED_KHR; }
         }
      }
   }
   VkResult result = qs_create(&q->policy, info, tids, count, id, os_time_get_nano());
   cnd_signal(&q->wake); mtx_unlock(&q->lock); return result;
}
VKAPI_ATTR VkResult VKAPI_CALL
vk_common_DestroyPerformanceSessionQUASAR(VkDevice dev, VkQuasarSessionIdQUASAR id)
{
   GET_DEVICE(dev, quasarPerformanceHints);
   mtx_lock(&q->lock); VkResult r = qs_destroy(&q->policy, id); cnd_signal(&q->wake); mtx_unlock(&q->lock); return r;
}
VKAPI_ATTR VkResult VKAPI_CALL
vk_common_SetPerformanceHintQUASAR(VkDevice dev, VkQuasarSessionIdQUASAR id, const VkPerformanceHintInfoQUASAR *hint)
{
   GET_DEVICE(dev, quasarPerformanceHints);
   mtx_lock(&q->lock); VkResult r = qs_set_hint(&q->policy, id, hint, os_time_get_nano()); cnd_signal(&q->wake); mtx_unlock(&q->lock); return r;
}
VKAPI_ATTR VkResult VKAPI_CALL
vk_common_QueueSetPerfHintQUASAR(VkQueue handle, VkQuasarPerformancePreferenceQUASAR pref)
{
   VK_FROM_HANDLE(vk_queue, queue, handle);
   if (!queue->base.device->enabled_features.quasarPerformanceHints) return VK_ERROR_FEATURE_NOT_PRESENT;
   if (pref < VK_QUASAR_PERFORMANCE_DEFAULT || pref > VK_QUASAR_PERFORMANCE_INHERIT) return VK_ERROR_VALIDATION_FAILED_EXT;
   struct vk_quasar *q = queue->base.device->quasar;
   if (!q) return VK_ERROR_FEATURE_NOT_PRESENT;
   mtx_lock(&q->lock); queue->quasar_preference = pref; mtx_unlock(&q->lock); return VK_SUCCESS;
}
VKAPI_ATTR VkResult VKAPI_CALL
vk_common_QueueSetExecutionHintQUASAR(VkQueue handle, const VkExecutionHintInfoQUASAR *hint)
{
   VK_FROM_HANDLE(vk_queue, queue, handle);
   if (!queue->base.device->enabled_features.quasarExecutionHints) return VK_ERROR_FEATURE_NOT_PRESENT;
   if (!hint || hint->sType != VK_STRUCTURE_TYPE_EXECUTION_HINT_INFO_QUASAR || hint->pNext ||
       !qs_valid_execution(hint->goal, hint->workloadFlags, hint->estimatedGpuDurationNs)) return VK_ERROR_VALIDATION_FAILED_EXT;
   struct vk_quasar *q = queue->base.device->quasar;
   if (!q) return VK_ERROR_FEATURE_NOT_PRESENT;
   mtx_lock(&q->lock); queue->quasar_execution = *hint; queue->quasar_execution.pNext = NULL; mtx_unlock(&q->lock); return VK_SUCCESS;
}
VKAPI_ATTR VkResult VKAPI_CALL
vk_common_SetFrameTargetQUASAR(VkDevice dev, VkQuasarSessionIdQUASAR id, const VkFrameTargetInfoQUASAR *target)
{
   GET_DEVICE(dev, quasarFrameControl);
   mtx_lock(&q->lock); VkResult r = qs_set_target(&q->policy, id, target, os_time_get_nano()); cnd_signal(&q->wake); mtx_unlock(&q->lock); return r;
}
VKAPI_ATTR VkResult VKAPI_CALL
vk_common_ReportFrameWorkQUASAR(VkDevice dev, VkQuasarSessionIdQUASAR id, const VkFrameWorkReportQUASAR *report)
{
   GET_DEVICE(dev, quasarFrameControl);
   mtx_lock(&q->lock); VkResult r = qs_report(&q->policy, id, report, os_time_get_nano()); cnd_signal(&q->wake); mtx_unlock(&q->lock); return r;
}
VKAPI_ATTR VkResult VKAPI_CALL
vk_common_CancelFrameQUASAR(VkDevice dev, VkQuasarSessionIdQUASAR id, uint64_t frame)
{
   GET_DEVICE(dev, quasarFrameControl);
   mtx_lock(&q->lock); VkResult r = qs_cancel(&q->policy, id, frame); mtx_unlock(&q->lock); return r;
}
VKAPI_ATTR VkResult VKAPI_CALL
vk_common_GetFramePacingAdviceQUASAR(VkDevice dev, VkQuasarSessionIdQUASAR id, uint64_t frame, VkFramePacingAdviceQUASAR *out)
{
   GET_DEVICE(dev, quasarFramePacingAdvice);
   mtx_lock(&q->lock); VkResult r = qs_advice(&q->policy, id, frame, os_time_get_nano(), out); mtx_unlock(&q->lock); return r;
}
VKAPI_ATTR VkResult VKAPI_CALL
vk_common_GetPerformanceTelemetryQUASAR(VkDevice dev, VkQuasarSessionIdQUASAR id, VkPerformanceTelemetryQUASAR *out)
{
   GET_DEVICE(dev, quasarPerformanceTelemetry);
   if (!out || out->sType != VK_STRUCTURE_TYPE_PERFORMANCE_TELEMETRY_QUASAR || out->pNext) return VK_ERROR_VALIDATION_FAILED_EXT;
   mtx_lock(&q->lock);
   struct qs_session *s = qs_find(&q->policy, id);
   if (id && !s) { mtx_unlock(&q->lock); return VK_ERROR_VALIDATION_FAILED_EXT; }
   VkStructureType stype = out->sType;
   if (s) *out = s->telemetry;
   else *out = (VkPerformanceTelemetryQUASAR){ .validMask = VK_QUASAR_TELEMETRY_COUNTERS_BIT,
                                               .submitCount = q->policy.submit_count,
                                               .status = VK_QUASAR_FEEDBACK_NO_ACTION };
   out->sType = stype; out->pNext = NULL; out->queryTimestampNs = os_time_get_nano();
   if (q->thermal_valid) {
      out->validMask |= VK_QUASAR_TELEMETRY_THERMAL_STATUS_BIT;
      out->systemThermalStatus = q->thermal_status;
      out->thermalTimestampNs = q->thermal_timestamp;
   }
   if (out->coalescedReportCount) out->reasonFlags |= VK_QUASAR_REASON_COALESCED_REPORT_BIT;
   mtx_unlock(&q->lock); return VK_SUCCESS;
}
static VkResult submit_info(struct vk_queue *queue, const VkSubmitInfo2 *submit, uint64_t *id, uint64_t *frame,
                            VkQuasarExecutionGoalQUASAR *goal, VkFlags *flags, uint64_t *estimated)
{
   *id = *frame = 0; *goal = queue->quasar_execution.goal; *flags = queue->quasar_execution.workloadFlags;
   *estimated = queue->quasar_execution.estimatedGpuDurationNs;
   const VkFrameSubmitInfoQUASAR *f = vk_find_struct_const(submit->pNext, FRAME_SUBMIT_INFO_QUASAR);
   const VkExecutionHintSubmitInfoQUASAR *e = vk_find_struct_const(submit->pNext, EXECUTION_HINT_SUBMIT_INFO_QUASAR);
   if (f) {
      if (!queue->base.device->enabled_features.quasarFrameControl) return VK_ERROR_FEATURE_NOT_PRESENT;
      *id = f->sessionId; *frame = f->frameId;
      if (!*id || !*frame) return VK_ERROR_VALIDATION_FAILED_EXT;
   }
   if (e) {
      if (!queue->base.device->enabled_features.quasarExecutionHints) return VK_ERROR_FEATURE_NOT_PRESENT;
      if (f && e->sessionId != f->sessionId) return VK_ERROR_VALIDATION_FAILED_EXT;
      *id = e->sessionId; *goal = e->goal; *flags = e->workloadFlags;
      *estimated = e->estimatedGpuDurationNs;
      if (!*id || !qs_valid_execution(e->goal, e->workloadFlags, e->estimatedGpuDurationNs)) return VK_ERROR_VALIDATION_FAILED_EXT;
   }
   return VK_SUCCESS;
}
VkResult vk_quasar_prepare_submits(struct vk_queue *queue, uint32_t count, const VkSubmitInfo2 *submits,
                                   struct vk_quasar_submit_snapshot **snapshot)
{
   *snapshot = NULL;
   struct vk_quasar *q = queue->base.device->quasar;
   if (!q || !count) return VK_SUCCESS;
   struct vk_quasar_submit_snapshot *copy = calloc(count, sizeof(*copy));
   if (!copy) return VK_ERROR_OUT_OF_HOST_MEMORY;
   mtx_lock(&q->lock);
   VkResult result = VK_SUCCESS;
   for (unsigned i = 0; i < count; ++i) {
      uint64_t id, frame, estimated; VkFlags flags; VkQuasarExecutionGoalQUASAR goal;
      result = submit_info(queue, &submits[i], &id, &frame, &goal, &flags, &estimated);
      if (result == VK_SUCCESS) result = qs_check_submit(&q->policy, id, frame);
      if (result != VK_SUCCESS) break;
      copy[i] = (struct vk_quasar_submit_snapshot){ .session_id = id, .frame_id = frame, .estimated = estimated,
                                                  .preference = queue->quasar_preference, .goal = goal, .flags = flags };
   }
   mtx_unlock(&q->lock);
   if (result != VK_SUCCESS) free(copy); else *snapshot = copy;
   return result;
}
void vk_quasar_commit_submits(struct vk_queue *queue, uint32_t count, struct vk_quasar_submit_snapshot *snapshot)
{
   struct vk_quasar *q = queue->base.device->quasar;
   if (!q || !snapshot) return;
   mtx_lock(&q->lock);
   for (unsigned i = 0; i < count; ++i) {
      struct vk_quasar_submit_snapshot *s = &snapshot[i];
      qs_record_submit(&q->policy, s->session_id, s->frame_id, s->preference, s->goal, s->flags, s->estimated, os_time_get_nano());
   }
   mtx_unlock(&q->lock);
}
void vk_quasar_discard_submits(struct vk_quasar_submit_snapshot *snapshot) { free(snapshot); }
