#define _POSIX_C_SOURCE 200809L
#define __ANDROID__ 1
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include "quasar_diagnostics.h"

int quasar_diag_level(void) { return 0; }
void quasar_diag_write(int priority, const char *tag, const char *format, ...) { (void)priority; (void)tag; (void)format; }
bool quasar_profile_enabled(void) { return false; }
bool quasar_profile_cpu_enabled(void) { return false; }
uint64_t quasar_time_ns(void)
{
   struct timespec ts;
   clock_gettime(CLOCK_MONOTONIC, &ts);
   return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}
void quasar_profile_compile_gate(uint64_t wait_ns, bool waited, uint32_t limit, uint32_t peak)
{ (void)wait_ns; (void)waited; (void)limit; (void)peak; }

#include "radv_magellan_compile.h"

bool os_get_total_physical_memory(uint64_t *size)
{
   if (size) *size = 8ull << 30;
   return true;
}
int quasar_option_integer(const char *environment, const char *property, int base, int fallback, const char **source)
{
   (void)property;
   const char *value = environment ? getenv(environment) : NULL;
   if (source) *source = value ? "env" : "default";
   if (!value || !*value) return fallback;
   char *end = NULL;
   long parsed = strtol(value, &end, base);
   return end != value && !*end ? (int)parsed : fallback;
}

static atomic_uint active;
static atomic_uint peak;
static atomic_uint completed;

static void *worker(void *arg)
{
   (void)arg;
   bool entered = radv_magellan_compile_begin(true);
   if (!entered)
      return (void *)1;
   unsigned now = atomic_fetch_add_explicit(&active, 1, memory_order_relaxed) + 1;
   unsigned old = atomic_load_explicit(&peak, memory_order_relaxed);
   while (now > old && !atomic_compare_exchange_weak_explicit(&peak, &old, now,
                                                               memory_order_relaxed,
                                                               memory_order_relaxed)) {}
   struct timespec delay = {.tv_sec = 0, .tv_nsec = 8000000};
   nanosleep(&delay, NULL);
   atomic_fetch_sub_explicit(&active, 1, memory_order_relaxed);
   radv_magellan_compile_end(entered);
   atomic_fetch_add_explicit(&completed, 1, memory_order_relaxed);
   return NULL;
}

int main(void)
{
   enum { THREADS = 16 };
   pthread_t threads[THREADS];
   if (setenv("QUASAR_SCHEDULER_COMPILE_JOBS", "2", 1))
      return 2;
   for (unsigned i = 0; i < THREADS; ++i)
      if (pthread_create(&threads[i], NULL, worker, NULL))
         return 3;
   for (unsigned i = 0; i < THREADS; ++i) {
      void *result = NULL;
      pthread_join(threads[i], &result);
      if (result)
         return 4;
   }
   if (atomic_load(&completed) != THREADS || atomic_load(&active) != 0 ||
       atomic_load(&peak) > 2 || radv_magellan_compile_active != 0 ||
       radv_magellan_compile_waiters != 0)
      return 5;
   printf("PASS threads=%u peak=%u limit=%u completed=%llu waiters=%u active=%u\n",
          THREADS, atomic_load(&peak), radv_magellan_compile_limit,
          (unsigned long long)atomic_load(&completed),
          radv_magellan_compile_waiters, radv_magellan_compile_active);
   return 0;
}
