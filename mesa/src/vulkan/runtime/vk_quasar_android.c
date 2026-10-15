/* Copyright 2026 Quasar. SPDX-License-Identifier: MIT */
/* Only the Quasar worker calls the service. No DVFS/sysfs writes or private HAL. */
#include "vk_quasar_android.h"
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#ifdef __ANDROID__
#include <dlfcn.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/syscall.h>
#include "vk_android_performance_loader.h"
struct APerformanceHintManager;
struct APerformanceHintSession;
struct AWorkDuration;
struct AThermalManager;
struct qs_android_slot { uint64_t id; struct APerformanceHintSession *session; };
struct qs_android {
   void *library;
   void *dependency;
   struct APerformanceHintManager *manager;
   struct AThermalManager *thermal;
   struct qs_android_slot slots[QS_MAX_SESSIONS];
   struct APerformanceHintManager *(*get_manager)(void);
   struct APerformanceHintSession *(*create)(struct APerformanceHintManager *, const int32_t *, size_t, int64_t);
   void (*close)(struct APerformanceHintSession *);
   int (*target)(struct APerformanceHintSession *, int64_t);
   int (*efficiency)(struct APerformanceHintSession *, bool);
   int (*report)(struct APerformanceHintSession *, int64_t);
   int (*report2)(struct APerformanceHintSession *, struct AWorkDuration *);
   struct AWorkDuration *(*work_create)(void);
   void (*work_release)(struct AWorkDuration *);
   void (*work_start)(struct AWorkDuration *, int64_t);
   void (*work_total)(struct AWorkDuration *, int64_t);
   void (*work_cpu)(struct AWorkDuration *, int64_t);
   void (*work_gpu)(struct AWorkDuration *, int64_t);
   struct AThermalManager *(*thermal_acquire)(void);
   void (*thermal_release)(struct AThermalManager *);
   int (*thermal_status)(struct AThermalManager *);
};
#define LOAD(field, symbol) a->field = dlsym(a->library, symbol)
struct qs_android *qs_android_init(void)
{
   struct qs_android *a = calloc(1, sizeof(*a));
   if (!a) return NULL;
   /* Android/Binder may install TLS destructors on service-calling threads.
    * Their code must remain mapped after the last session is closed. */
   a->library = vk_android_performance_open(&a->dependency);
   if (!a->library) return a;
   LOAD(get_manager, "APerformanceHint_getManager");
   LOAD(create, "APerformanceHint_createSession"); LOAD(close, "APerformanceHint_closeSession");
   LOAD(target, "APerformanceHint_updateTargetWorkDuration");
   LOAD(efficiency, "APerformanceHint_setPreferPowerEfficiency");
   LOAD(report, "APerformanceHint_reportActualWorkDuration");
   LOAD(report2, "APerformanceHint_reportActualWorkDuration2");
   LOAD(work_create, "AWorkDuration_create"); LOAD(work_release, "AWorkDuration_release");
   LOAD(work_start, "AWorkDuration_setWorkPeriodStartTimestampNanos");
   LOAD(work_total, "AWorkDuration_setActualTotalDurationNanos");
   LOAD(work_cpu, "AWorkDuration_setActualCpuDurationNanos");
   LOAD(work_gpu, "AWorkDuration_setActualGpuDurationNanos");
   LOAD(thermal_acquire, "AThermal_acquireManager"); LOAD(thermal_release, "AThermal_releaseManager");
   LOAD(thermal_status, "AThermal_getCurrentThermalStatus");
   if (a->get_manager && a->create && a->close && a->target && a->report) a->manager = a->get_manager();
   if (a->thermal_acquire && a->thermal_release && a->thermal_status) a->thermal = a->thermal_acquire();
   return a;
}
void qs_android_remove(struct qs_android *a, uint64_t id)
{
   if (!a) return;
   for (unsigned i = 0; i < QS_MAX_SESSIONS; ++i) {
      if (a->slots[i].id != id) continue;
      if (a->slots[i].session) a->close(a->slots[i].session);
      a->slots[i] = (struct qs_android_slot){0};
   }
}
void qs_android_finish(struct qs_android *a)
{
   if (!a) return;
   for (unsigned i = 0; i < QS_MAX_SESSIONS; ++i) if (a->slots[i].id) qs_android_remove(a, a->slots[i].id);
   if (a->thermal) a->thermal_release(a->thermal);
   vk_android_performance_close(a->library, a->dependency);
   free(a);
}
VkQuasarFeedbackStatusQUASAR qs_android_apply(struct qs_android *a, const struct qs_job *j, VkFlags *reasons, uint64_t now)
{
   (void)now;
   *reasons = VK_QUASAR_REASON_PARTIAL_BACKEND_BIT; /* HIGH/MAX are not frequency setters. */
   if (j->config.ownership == VK_QUASAR_OWNERSHIP_APPLICATION_MANAGED) {
      *reasons = VK_QUASAR_REASON_APPLICATION_MANAGED_BIT; return VK_QUASAR_FEEDBACK_NO_ACTION;
   }
   if (!a || !a->manager) { *reasons |= VK_QUASAR_REASON_BACKEND_UNAVAILABLE_BIT; return VK_QUASAR_FEEDBACK_NO_ACTION; }
   struct qs_android_slot *slot = NULL;
   for (unsigned i = 0; i < QS_MAX_SESSIONS; ++i) if (a->slots[i].id == j->id) slot = &a->slots[i];
   if (!slot) for (unsigned i = 0; i < QS_MAX_SESSIONS; ++i) if (!a->slots[i].id) { slot = &a->slots[i]; break; }
   if (!slot || !j->thread_count) { *reasons |= VK_QUASAR_REASON_BACKEND_UNAVAILABLE_BIT; return VK_QUASAR_FEEDBACK_LIMITED; }
   if (!slot->session) {
      slot->session = a->create(a->manager, j->tids, j->thread_count, (int64_t)j->config.targetWorkDurationNs);
      if (!slot->session) { *reasons |= VK_QUASAR_REASON_BACKEND_UNAVAILABLE_BIT; return VK_QUASAR_FEEDBACK_LIMITED; }
      slot->id = j->id;
   }
   int result = a->target(slot->session, (int64_t)j->config.targetWorkDurationNs);
   if (!result && a->efficiency)
      result = a->efficiency(slot->session, j->config.energyGoal == VK_QUASAR_ENERGY_EFFICIENCY);
   if (result) {
      *reasons |= result == EPIPE ? VK_QUASAR_REASON_SERVICE_LOST_BIT :
                  (result == EPERM ? VK_QUASAR_REASON_PERMISSION_BIT : VK_QUASAR_REASON_PARTIAL_BACKEND_BIT);
      qs_android_remove(a, j->id); return VK_QUASAR_FEEDBACK_LIMITED;
   }
   if (j->report_pending) {
      bool cpu_known = j->report.validMask & VK_QUASAR_REPORT_CPU_BIT;
      bool gpu_known = j->report.validMask & VK_QUASAR_REPORT_GPU_BIT;
      uint64_t cpu = cpu_known ? j->report.actualCpuStageWallNs : 0;
      uint64_t gpu = gpu_known ? j->report.actualGpuStageWallNs : 0;
      if ((cpu || gpu) && a->report2 && a->work_create && a->work_release && a->work_start && a->work_total && a->work_cpu && a->work_gpu) {
         struct AWorkDuration *w = a->work_create();
         if (!w) { *reasons |= VK_QUASAR_REASON_BACKEND_UNAVAILABLE_BIT; return VK_QUASAR_FEEDBACK_LIMITED; }
         a->work_start(w, (int64_t)j->report_start_ns);
         a->work_total(w, (int64_t)j->report.actualCriticalPathNs);
         a->work_cpu(w, (int64_t)cpu); a->work_gpu(w, (int64_t)gpu);
         result = a->report2(slot->session, w); a->work_release(w);
      } else if (cpu && !gpu_known) {
         result = a->report(slot->session, (int64_t)j->report.actualCriticalPathNs);
      } else {
         *reasons |= VK_QUASAR_REASON_UNMEASURED_BIT; return VK_QUASAR_FEEDBACK_LIMITED;
      }
      if (result) {
         *reasons |= result == EPIPE ? VK_QUASAR_REASON_SERVICE_LOST_BIT : VK_QUASAR_REASON_PARTIAL_BACKEND_BIT;
         if (result == EPIPE) qs_android_remove(a, j->id);
         return VK_QUASAR_FEEDBACK_LIMITED;
      }
   }
   return VK_QUASAR_FEEDBACK_FORWARDED;
}
bool qs_android_thermal(struct qs_android *a, int32_t *status)
{
   if (!a || !a->thermal) return false;
   int value = a->thermal_status(a->thermal);
   if (value < 0 || value > 6) return false;
   *status = value; return true;
}
bool qs_android_thread_owned(int32_t tid)
{
   char path[80];
   if (tid <= 0) return false;
   snprintf(path, sizeof(path), "/proc/self/task/%d", tid);
   return access(path, F_OK) == 0;
}
int32_t qs_android_current_thread(void) { return (int32_t)syscall(SYS_gettid); }
#else
struct qs_android { int unused; };
struct qs_android *qs_android_init(void) { return NULL; }
void qs_android_finish(struct qs_android *a) { (void)a; }
void qs_android_remove(struct qs_android *a, uint64_t id) { (void)a; (void)id; }
VkQuasarFeedbackStatusQUASAR qs_android_apply(struct qs_android *a, const struct qs_job *j, VkFlags *r, uint64_t n)
{ (void)a; (void)n; *r = j->config.ownership == VK_QUASAR_OWNERSHIP_APPLICATION_MANAGED ? VK_QUASAR_REASON_APPLICATION_MANAGED_BIT : VK_QUASAR_REASON_BACKEND_UNAVAILABLE_BIT; return VK_QUASAR_FEEDBACK_NO_ACTION; }
bool qs_android_thermal(struct qs_android *a, int32_t *s) { (void)a; (void)s; return false; }
bool qs_android_thread_owned(int32_t t) { (void)t; return false; }
int32_t qs_android_current_thread(void) { return 0; }
#endif
