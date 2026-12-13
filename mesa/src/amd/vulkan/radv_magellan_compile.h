#ifndef RADV_MAGELLAN_COMPILE_H
#define RADV_MAGELLAN_COMPILE_H
#include <stdbool.h>
#ifdef __ANDROID__
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <unistd.h>
#include "util/os_misc.h"
#include "quasar_diagnostics.h"

static pthread_mutex_t radv_magellan_compile_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t radv_magellan_compile_condition = PTHREAD_COND_INITIALIZER;
static pthread_once_t radv_magellan_compile_once = PTHREAD_ONCE_INIT;
static unsigned radv_magellan_compile_limit;
static unsigned radv_magellan_compile_active;
static unsigned radv_magellan_compile_peak;
static _Thread_local bool radv_magellan_compiling;

static void
radv_magellan_compile_init(void)
{
   uint64_t total = 0;
   os_get_total_physical_memory(&total);
   unsigned limit = total && total <= (9ull << 30) ? 3 : 4;
   long cpus = sysconf(_SC_NPROCESSORS_ONLN);
   if (cpus > 0 && limit >= (unsigned)cpus)
      limit = cpus > 2 ? (unsigned)cpus - 2 : 1;
   const char *value = getenv("RADV_XCLIPSE_COMPILE_JOBS");
   if (value && value[0]) {
      char *end = NULL;
      unsigned long override = strtoul(value, &end, 10);
      if (end != value && !*end && override <= 16)
         limit = override;
   }
   radv_magellan_compile_limit = limit;
}

static bool
radv_magellan_compile_begin(bool magellan)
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
   while (radv_magellan_compile_active >= radv_magellan_compile_limit) {
      if (profile && !wait_clock_started) {
         wait_start = quasar_time_ns();
         wait_clock_started = true;
      }
      waited = true;
      pthread_cond_wait(&radv_magellan_compile_condition, &radv_magellan_compile_mutex);
   }
   radv_magellan_compile_active++;
   if (radv_magellan_compile_peak < radv_magellan_compile_active)
      radv_magellan_compile_peak = radv_magellan_compile_active;
   const unsigned peak = radv_magellan_compile_peak;
   pthread_mutex_unlock(&radv_magellan_compile_mutex);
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
   return true;
}

static void
radv_magellan_compile_end(bool entered)
{
   if (!entered) return;
   radv_magellan_compiling = false;
   pthread_mutex_lock(&radv_magellan_compile_mutex);
   radv_magellan_compile_active--;
   pthread_cond_signal(&radv_magellan_compile_condition);
   pthread_mutex_unlock(&radv_magellan_compile_mutex);
}
#else
static inline bool radv_magellan_compile_begin(bool magellan) { return false; }
static inline void radv_magellan_compile_end(bool entered) {}
#endif
#endif
