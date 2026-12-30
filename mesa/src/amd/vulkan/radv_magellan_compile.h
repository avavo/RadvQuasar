#ifndef RADV_MAGELLAN_COMPILE_H
#define RADV_MAGELLAN_COMPILE_H
#include <stdbool.h>
#include <inttypes.h>
#ifdef __ANDROID__
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <unistd.h>
#include "util/os_misc.h"
#include "quasar_diagnostics.h"
#include "quasar_options.h"
#include "quasar_native.h"

static pthread_mutex_t radv_magellan_compile_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t radv_magellan_compile_condition = PTHREAD_COND_INITIALIZER;
static pthread_once_t radv_magellan_compile_once = PTHREAD_ONCE_INIT;
static unsigned radv_magellan_compile_limit;
static unsigned radv_magellan_compile_active;
static unsigned radv_magellan_compile_peak;
/* Waiting compiler callers are admitted under the same native concurrency
 * cap. Broadcast wakeups avoid leaving the eligible waiter asleep after a
 * signal is consumed by a thread that must continue waiting. */
static unsigned radv_magellan_compile_waiters;
static _Thread_local bool radv_magellan_compiling;
static _Thread_local uint64_t radv_magellan_compile_started_ns;
static _Thread_local uint64_t radv_magellan_qnil_task_id;

static void
radv_magellan_compile_init(void)
{
   uint64_t total = 0;
   os_get_total_physical_memory(&total);
   unsigned limit = total && total <= (9ull << 30) ? 3 : 4;
   long cpus = sysconf(_SC_NPROCESSORS_ONLN);
   if (cpus > 0 && limit >= (unsigned)cpus)
      limit = cpus > 2 ? (unsigned)cpus - 2 : 1;
   /* QAS scheduler policy takes precedence; retain the legacy RADV knob. */
   const int qas_override = quasar_option_integer("QUASAR_SCHEDULER_COMPILE_JOBS",
                                                   "debug.quasar_scheduler_compile_jobs", 10, -1, NULL);
   if (qas_override >= 1 && qas_override <= 16) {
      limit = (unsigned)qas_override;
   } else {
      const char *value = getenv("RADV_XCLIPSE_COMPILE_JOBS");
      if (value && value[0]) {
         char *end = NULL;
         unsigned long override = strtoul(value, &end, 10);
         if (end != value && !*end && override <= 16)
            limit = override;
      }
   }
   radv_magellan_compile_limit = limit;
}

static bool
radv_magellan_compile_begin(bool magellan, struct quasar_native_context *qnil, uint32_t task_class)
{
   if (!magellan || radv_magellan_compiling) return false;
   pthread_once(&radv_magellan_compile_once, radv_magellan_compile_init);
   const bool profile = quasar_profile_enabled();
   if (!radv_magellan_compile_limit) {
      if (profile)
         quasar_profile_compile_gate(0, false, 0, 0);
      return false;
   }
   bool waited = false;
   bool wait_clock_started = false;
   uint64_t wait_start = 0;
   pthread_mutex_lock(&radv_magellan_compile_mutex);
   bool registered_waiter = false;
   while (radv_magellan_compile_active >= radv_magellan_compile_limit) {
      if (!registered_waiter) {
         radv_magellan_compile_waiters++;
         registered_waiter = true;
      }
      if (profile && !wait_clock_started) {
         wait_start = quasar_time_ns();
         wait_clock_started = true;
      }
      waited = true;
      pthread_cond_wait(&radv_magellan_compile_condition, &radv_magellan_compile_mutex);
   }
   if (registered_waiter)
      radv_magellan_compile_waiters--;
   const unsigned waiters_after_admission = radv_magellan_compile_waiters;
   radv_magellan_compile_active++;
   if (radv_magellan_compile_peak < radv_magellan_compile_active)
      radv_magellan_compile_peak = radv_magellan_compile_active;
   const unsigned peak = radv_magellan_compile_peak;
   const unsigned active = radv_magellan_compile_active;
   pthread_mutex_unlock(&radv_magellan_compile_mutex);
   radv_magellan_compile_started_ns = quasar_time_ns();
   QUASAR_DIAG(5, "QAS07_SCHED", "compile_admission_begin active=%u limit=%u peak=%u waited=%u waiters=%u",
               active, radv_magellan_compile_limit, peak, waited, waiters_after_admission);
   if (profile) {
      uint64_t wait_ns = 0;
      if (wait_start) {
         const uint64_t wait_end = quasar_time_ns();
         if (wait_end >= wait_start)
            wait_ns = wait_end - wait_start;
      }
      quasar_profile_compile_gate(wait_ns, waited, radv_magellan_compile_limit, peak);
   }
   radv_magellan_compiling = true;
   radv_magellan_qnil_task_id = quasar_native_task_begin(qnil, task_class, 0);
   return true;
}

static void
radv_magellan_compile_end(bool entered, struct quasar_native_context *qnil)
{
   if (!entered) return;
   radv_magellan_compiling = false;
   const uint64_t ended_ns = quasar_time_ns();
   const uint64_t duration_ns = ended_ns >= radv_magellan_compile_started_ns ?
                                ended_ns - radv_magellan_compile_started_ns : 0;
   pthread_mutex_lock(&radv_magellan_compile_mutex);
   radv_magellan_compile_active--;
   const unsigned active = radv_magellan_compile_active;
   /* Wake all waiters; each rechecks the active-count predicate under the mutex. */
   pthread_cond_broadcast(&radv_magellan_compile_condition);
   pthread_mutex_unlock(&radv_magellan_compile_mutex);
   QUASAR_DIAG(5, "QAS07_SCHED", "compile_admission_end active=%u limit=%u duration_ns=%" PRIu64,
               active, radv_magellan_compile_limit, duration_ns);
   radv_magellan_compile_started_ns = 0;
   quasar_native_task_end(qnil, radv_magellan_qnil_task_id, 0, duration_ns);
   radv_magellan_qnil_task_id = 0;
}
#else
static inline bool radv_magellan_compile_begin(bool magellan, struct quasar_native_context *qnil, uint32_t task_class) { (void)magellan; (void)qnil; return false; }
static inline void radv_magellan_compile_end(bool entered, struct quasar_native_context *qnil) { (void)entered; (void)qnil; }
#endif
#endif
