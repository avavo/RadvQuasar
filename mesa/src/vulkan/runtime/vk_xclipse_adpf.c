/*
 * Android Dynamic Performance Framework (ADPF) hints from the driver. See vk_xclipse_adpf.h.
 *
 * Copyright 2026 Quasar
 * SPDX-License-Identifier: MIT
 */
#include "vk_xclipse_adpf.h"

#ifdef __ANDROID__

#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <android/log.h>
#include <sys/syscall.h>
#include <sys/system_properties.h>

#include "util/os_time.h"
#include "util/u_atomic.h"
#include "vk_android_performance_loader.h"
#include "vk_xclipse_adpf_queue.h"

/* NDK <android/performance_hint.h> (API 33+, setThreads 34, setPreferPowerEfficiency 35). Declared
 * here and resolved with dlsym so the driver neither links libandroid nor needs a newer SDK. */
typedef struct APerformanceHintManager APerformanceHintManager;
typedef struct APerformanceHintSession APerformanceHintSession;

static struct {
   APerformanceHintManager *(*get_manager)(void);
   APerformanceHintSession *(*create_session)(APerformanceHintManager *, const int32_t *, size_t,
                                              int64_t);
   int (*report_actual)(APerformanceHintSession *, int64_t);
   int (*set_threads)(APerformanceHintSession *, const int32_t *, size_t);
   int (*set_prefer_power_efficiency)(APerformanceHintSession *, bool);
   void (*close_session)(APerformanceHintSession *);
} adpf;

#define ADPF_MAX_THREADS     8    /* session size: the busiest threads, plus the presenting one */
#define ADPF_SCAN_MAX        512  /* threads tracked per scan */
#define ADPF_MIN_FRAME_NS    2000000ull   /* closer markers are one present's extra fences */
#define ADPF_MAX_FRAME_NS    500000000ull /* longer gaps are loading/pause, not a frame */
#define ADPF_RESCAN_MS       1000
#define ADPF_MIN_BUSY_PCT    5    /* a thread must use 5% of a core to be considered */

enum { ADPF_UNINIT = 0, ADPF_ON = 1, ADPF_OFF = -1 };
static int adpf_state;             /* written once by the initialising thread */
static pthread_mutex_t adpf_mtx = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t adpf_cond = PTHREAD_COND_INITIALIZER;
static unsigned adpf_devices;
static bool adpf_stopping;
static bool adpf_worker_stop;
static bool adpf_worker_started;
static pthread_t adpf_worker;
static void *adpf_library;
static void *adpf_dependency;
static APerformanceHintSession *adpf_session;
static int64_t adpf_target_ns;
static uint64_t adpf_last_frame_ns;
static struct vk_xclipse_adpf_report_queue adpf_reports;
static unsigned adpf_calls_inflight;
static int32_t adpf_present_tid;
static int32_t adpf_tids[ADPF_MAX_THREADS];
static unsigned adpf_tid_count;

static void
adpf_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

static void
adpf_log(const char *fmt, ...)
{
   char buf[256];
   va_list ap;
   va_start(ap, fmt);
   vsnprintf(buf, sizeof(buf), fmt, ap);
   va_end(ap);
   /* stderr lands in the launcher log next to the other "radv: Xclipse 940 ..." knob lines. */
   fprintf(stderr, "radv: Xclipse ADPF %s\n", buf);
   __android_log_print(ANDROID_LOG_INFO, "RADV_ADPF", "%s", buf);
}

static int
adpf_knob(const char *env, const char *prop, int def)
{
   const char *e = getenv(env);
   char v[PROP_VALUE_MAX] = {0};
   if (!(e && e[0]) && __system_property_get(prop, v) > 0 && v[0])
      e = v;
   if (!(e && e[0]))
      return def;
   return (int)strtol(e, NULL, 10);
}

/* ---- busiest-thread selection (helper thread only) ---- */

struct adpf_sample {
   int32_t tid;
   uint64_t ticks; /* utime + stime, in clock ticks */
};

static struct adpf_sample adpf_prev[ADPF_SCAN_MAX];
static unsigned adpf_prev_count;

static bool
adpf_read_ticks(int32_t tid, uint64_t *ticks)
{
   char path[64], buf[512];
   snprintf(path, sizeof(path), "/proc/self/task/%d/stat", tid);
   FILE *f = fopen(path, "re");
   if (!f)
      return false;
   size_t n = fread(buf, 1, sizeof(buf) - 1, f);
   fclose(f);
   buf[n] = 0;
   /* comm may contain spaces and parentheses: fields restart after the last ')'. */
   char *p = strrchr(buf, ')');
   if (!p)
      return false;
   p++;
   /* After ')': field 3 (state) is token 0; utime (14) is token 11, stime (15) token 12. */
   unsigned long long utime = 0, stime = 0;
   for (int tok = 0; tok <= 12; tok++) {
      while (*p == ' ')
         p++;
      if (!*p)
         return false;
      if (tok == 11)
         utime = strtoull(p, NULL, 10);
      else if (tok == 12)
         stime = strtoull(p, NULL, 10);
      while (*p && *p != ' ')
         p++;
   }
   *ticks = utime + stime;
   return true;
}

static uint64_t
adpf_prev_ticks(int32_t tid, bool *found)
{
   for (unsigned i = 0; i < adpf_prev_count; i++) {
      if (adpf_prev[i].tid == tid) {
         *found = true;
         return adpf_prev[i].ticks;
      }
   }
   *found = false;
   return 0;
}

/* Fills `out` with up to ADPF_MAX_THREADS tids: the presenting thread first, then the threads that
 * used the most CPU since the previous scan (since thread start on the very first scan). Called by
 * the initialising thread once, then only by the helper thread. Returns the count. */
static unsigned
adpf_pick_threads(int32_t *out, uint64_t window_ms)
{
   static struct adpf_sample cur[ADPF_SCAN_MAX], cand[ADPF_SCAN_MAX];
   unsigned cur_count = 0, cand_count = 0;

   DIR *dir = opendir("/proc/self/task");
   if (!dir)
      return 0;
   struct dirent *de;
   while ((de = readdir(dir)) && cur_count < ADPF_SCAN_MAX) {
      if (de->d_name[0] < '0' || de->d_name[0] > '9')
         continue;
      int32_t tid = (int32_t)strtol(de->d_name, NULL, 10);
      uint64_t ticks;
      if (adpf_read_ticks(tid, &ticks))
         cur[cur_count++] = (struct adpf_sample){tid, ticks};
   }
   closedir(dir);

   /* A thread must have used ADPF_MIN_BUSY_PCT of one core over the window. */
   const bool first_scan = adpf_prev_count == 0;
   const long hz = sysconf(_SC_CLK_TCK) > 0 ? sysconf(_SC_CLK_TCK) : 100;
   const uint64_t min_ticks =
      first_scan ? 1 : (uint64_t)hz * window_ms * ADPF_MIN_BUSY_PCT / (100ull * 1000ull);
   const int32_t present = p_atomic_read(&adpf_present_tid);
   const int32_t self = (int32_t)syscall(SYS_gettid);

   for (unsigned i = 0; i < cur_count; i++) {
      if (cur[i].tid == present || cur[i].tid == self)
         continue;
      bool found;
      uint64_t prev = adpf_prev_ticks(cur[i].tid, &found);
      uint64_t delta = first_scan ? cur[i].ticks : (cur[i].ticks > prev ? cur[i].ticks - prev : 0);
      if (!first_scan && !found)
         continue; /* new thread: no baseline yet */
      if (delta >= min_ticks)
         cand[cand_count++] = (struct adpf_sample){cur[i].tid, delta};
   }

   memcpy(adpf_prev, cur, cur_count * sizeof(cur[0]));
   adpf_prev_count = cur_count;

   unsigned n = 0;
   if (present)
      out[n++] = present;
   /* Partial selection of the busiest candidates. */
   while (n < ADPF_MAX_THREADS) {
      int best = -1;
      for (unsigned i = 0; i < cand_count; i++) {
         if (cand[i].ticks && (best < 0 || cand[i].ticks > cand[best].ticks))
            best = (int)i;
      }
      if (best < 0)
         break;
      out[n++] = cand[best].tid;
      cand[best].ticks = 0;
   }
   return n;
}

static int
adpf_cmp_tid(const void *a, const void *b)
{
   return *(const int32_t *)a - *(const int32_t *)b;
}

static bool
adpf_same_set(const int32_t *a, unsigned na, const int32_t *b, unsigned nb)
{
   if (na != nb)
      return false;
   int32_t sa[ADPF_MAX_THREADS], sb[ADPF_MAX_THREADS];
   memcpy(sa, a, na * sizeof(*a));
   memcpy(sb, b, nb * sizeof(*b));
   qsort(sa, na, sizeof(*sa), adpf_cmp_tid);
   qsort(sb, nb, sizeof(*sb), adpf_cmp_tid);
   return memcmp(sa, sb, na * sizeof(*sa)) == 0;
}

static void *
adpf_rescan_main(void *arg)
{
   (void)arg;
   pthread_setname_np(pthread_self(), "quasar-adpf");
   struct timespec next_rescan;
   clock_gettime(CLOCK_REALTIME, &next_rescan);
   next_rescan.tv_sec += ADPF_RESCAN_MS / 1000;
   bool initial_rescan = true;

   pthread_mutex_lock(&adpf_mtx);
   while (!adpf_worker_stop) {
      int ret = initial_rescan ? ETIMEDOUT : 0;
      while (!adpf_worker_stop && !adpf_reports.count && ret == 0)
         ret = pthread_cond_timedwait(&adpf_cond, &adpf_mtx, &next_rescan);
      if (adpf_worker_stop)
         break;

      if (adpf_reports.count) {
         int64_t duration_ns;
         while (vk_xclipse_adpf_report_queue_pop(&adpf_reports, &duration_ns)) {
            if (!adpf_session || adpf_worker_stop) {
               adpf_reports.count = 0;
               break;
            }

            APerformanceHintSession *session = adpf_session;
            adpf_calls_inflight++;
            pthread_mutex_unlock(&adpf_mtx);
            int result = adpf.report_actual(session, duration_ns);
            pthread_mutex_lock(&adpf_mtx);
            adpf_calls_inflight--;
            pthread_cond_broadcast(&adpf_cond);

            if (result == EPIPE && !adpf_worker_stop) {
               adpf_log("off: performance hint service disconnected");
               p_atomic_set(&adpf_state, ADPF_OFF);
               adpf_worker_stop = true;
               adpf_reports.count = 0;
               break;
            }
         }
         continue;
      }

      if (ret != ETIMEDOUT)
         continue;

      initial_rescan = false;
      clock_gettime(CLOCK_REALTIME, &next_rescan);
      next_rescan.tv_sec += ADPF_RESCAN_MS / 1000;
      pthread_mutex_unlock(&adpf_mtx);

      int32_t tids[ADPF_MAX_THREADS];
      unsigned n = adpf_pick_threads(tids, ADPF_RESCAN_MS);

      pthread_mutex_lock(&adpf_mtx);
      if (!adpf_worker_stop && n && adpf_session && !adpf_same_set(tids, n, adpf_tids, adpf_tid_count)) {
         APerformanceHintSession *session = adpf_session;
         adpf_calls_inflight++;
         pthread_mutex_unlock(&adpf_mtx);
         int result = adpf.set_threads(session, tids, n);
         pthread_mutex_lock(&adpf_mtx);
         adpf_calls_inflight--;
         pthread_cond_broadcast(&adpf_cond);
         if (result == 0) {
            if (!adpf_worker_stop && session == adpf_session) {
               memcpy(adpf_tids, tids, n * sizeof(*tids));
               adpf_tid_count = n;
            }
         } else if (result == EPIPE && !adpf_worker_stop) {
            adpf_log("off: performance hint service disconnected during rescan");
            p_atomic_set(&adpf_state, ADPF_OFF);
            adpf_worker_stop = true;
         }
      }
   }
   pthread_mutex_unlock(&adpf_mtx);
   return NULL;
}

static void
adpf_init(void)
{
   if (adpf_knob("RADV_XCLIPSE_ADPF", "debug.radv_xclipse_adpf", 1) == 0) {
      adpf_log("off (RADV_XCLIPSE_ADPF=0)");
      return;
   }

   int fps = adpf_knob("RADV_XCLIPSE_ADPF_FPS", "debug.radv_xclipse_adpf_fps", 30);
   if (fps < 10 || fps > 144)
      fps = 30;
   adpf_target_ns = 1000000000ll / fps;

   const char *loader_reason = NULL;
   void *lib = vk_android_performance_open_with_reason(&adpf_dependency, &loader_reason);
   if (!lib) {
      adpf_log("unavailable: %s", loader_reason ? loader_reason : "Android performance loader failed");
      return;
   }
   adpf_library = lib;
   if (adpf_dependency)
      adpf_log("using local Android crypto dependency after loader conflict");
   adpf.get_manager = dlsym(lib, "APerformanceHint_getManager");
   adpf.create_session = dlsym(lib, "APerformanceHint_createSession");
   adpf.report_actual = dlsym(lib, "APerformanceHint_reportActualWorkDuration");
   adpf.set_threads = dlsym(lib, "APerformanceHint_setThreads");
   adpf.set_prefer_power_efficiency = dlsym(lib, "APerformanceHint_setPreferPowerEfficiency");
   adpf.close_session = dlsym(lib, "APerformanceHint_closeSession");
   if (!adpf.get_manager || !adpf.create_session || !adpf.report_actual || !adpf.set_threads || !adpf.close_session) {
      adpf_log("unavailable: APerformanceHint API missing (needs Android 14)");
      return;
   }

   APerformanceHintManager *mgr = adpf.get_manager();
   if (!mgr) {
      adpf_log("unavailable: no performance hint service");
      return;
   }

   /* Keep the first presentation path short. The helper immediately selects busy threads after it
    * starts, while the initial session covers the presenting thread. */
   int32_t tids[ADPF_MAX_THREADS];
   tids[0] = adpf_present_tid;
   unsigned n = 1;

   APerformanceHintSession *s = adpf.create_session(mgr, tids, n, adpf_target_ns);
   if (!s) {
      adpf_log("unavailable: session refused (threads=%u)", n);
      return;
   }
   if (adpf.set_prefer_power_efficiency)
      adpf.set_prefer_power_efficiency(s, false);

   adpf_session = s;
   memcpy(adpf_tids, tids, n * sizeof(*tids));
   adpf_tid_count = n;
   memset(&adpf_reports, 0, sizeof(adpf_reports));

   pthread_attr_t attr;
   pthread_attr_init(&attr);
   pthread_attr_setstacksize(&attr, 64 * 1024);
   const bool rescan = pthread_create(&adpf_worker, &attr, adpf_rescan_main, NULL) == 0;
   adpf_worker_started = rescan;
   pthread_attr_destroy(&attr);

   adpf_log("on: target %d fps (%.1f ms), %u threads, present tid %d, rescan %s", fps,
            adpf_target_ns / 1e6, n, (int)adpf_present_tid, rescan ? "1 s" : "unavailable");
   p_atomic_set(&adpf_state, ADPF_ON);
}

void
vk_xclipse_adpf_acquire(void)
{
   pthread_mutex_lock(&adpf_mtx);
   while (adpf_stopping)
      pthread_cond_wait(&adpf_cond, &adpf_mtx);
   if (adpf_devices++ == 0)
      p_atomic_set(&adpf_state, ADPF_UNINIT);
   pthread_mutex_unlock(&adpf_mtx);
}

void
vk_xclipse_adpf_release(void)
{
   pthread_mutex_lock(&adpf_mtx);
   if (!adpf_devices || --adpf_devices) {
      pthread_mutex_unlock(&adpf_mtx);
      return;
   }
   adpf_stopping = true;
   adpf_worker_stop = true;
   p_atomic_set(&adpf_state, ADPF_OFF);
   pthread_cond_broadcast(&adpf_cond);
   const bool join = adpf_worker_started;
   const pthread_t worker = adpf_worker;
   pthread_mutex_unlock(&adpf_mtx);

   if (join)
      pthread_join(worker, NULL);

   pthread_mutex_lock(&adpf_mtx);
   if (adpf_session)
      adpf.close_session(adpf_session);
   adpf_session = NULL;
   vk_android_performance_close(adpf_library, adpf_dependency);
   adpf_library = NULL;
   adpf_dependency = NULL;
   memset(&adpf, 0, sizeof(adpf));
   adpf_last_frame_ns = 0;
   memset(&adpf_reports, 0, sizeof(adpf_reports));
   adpf_calls_inflight = 0;
   adpf_prev_count = 0;
   adpf_tid_count = 0;
   p_atomic_set(&adpf_present_tid, 0);
   adpf_worker_started = false;
   adpf_worker_stop = false;
   adpf_stopping = false;
   pthread_cond_broadcast(&adpf_cond);
   pthread_mutex_unlock(&adpf_mtx);
}

void
vk_xclipse_adpf_frame(void)
{
   if (p_atomic_read(&adpf_state) == ADPF_OFF)
      return;

   pthread_mutex_lock(&adpf_mtx);
   const int state = p_atomic_read(&adpf_state);
   if (!adpf_devices || adpf_stopping || state == ADPF_OFF) {
      pthread_mutex_unlock(&adpf_mtx);
      return;
   }

   if (state == ADPF_UNINIT) {
      p_atomic_set(&adpf_present_tid, (int32_t)syscall(SYS_gettid));
      p_atomic_set(&adpf_state, ADPF_OFF);
      adpf_init();
      adpf_last_frame_ns = os_time_get_nano();
      pthread_mutex_unlock(&adpf_mtx);
      return;
   }

   const uint64_t now = os_time_get_nano();
   const uint64_t last = adpf_last_frame_ns;
   const uint64_t dt = now - last;
   if (dt < ADPF_MIN_FRAME_NS) {
      /* Second fence of the same present: not a new frame. */
      pthread_mutex_unlock(&adpf_mtx);
      return;
   }
   adpf_last_frame_ns = now;
   if (dt <= ADPF_MAX_FRAME_NS && adpf_session) {
      if (adpf_worker_started) {
         vk_xclipse_adpf_report_queue_push(&adpf_reports, (int64_t)dt);
         pthread_cond_signal(&adpf_cond);
      } else if (adpf.report_actual(adpf_session, (int64_t)dt) == EPIPE) {
         /* Keep the original fallback if worker creation failed during setup. */
         adpf_log("off: performance hint service disconnected");
         p_atomic_set(&adpf_state, ADPF_OFF);
         adpf_worker_stop = true;
         pthread_cond_broadcast(&adpf_cond);
      }
   }

   /* The presenting thread can change (swapchain recreation, a different present thread); the
    * helper re-adds it on its next scan. */
   p_atomic_set(&adpf_present_tid, (int32_t)syscall(SYS_gettid));
   pthread_mutex_unlock(&adpf_mtx);
}

void
vk_xclipse_adpf_disable_inferred(void)
{
   pthread_mutex_lock(&adpf_mtx);
   p_atomic_set(&adpf_state, ADPF_OFF);
   adpf_worker_stop = true;
   pthread_cond_broadcast(&adpf_cond);
   while (adpf_calls_inflight)
      pthread_cond_wait(&adpf_cond, &adpf_mtx);
   if (adpf_session) {
      adpf.close_session(adpf_session);
      adpf_session = NULL;
   }
   pthread_mutex_unlock(&adpf_mtx);
}

#else /* !__ANDROID__ */

void
vk_xclipse_adpf_acquire(void)
{
}

void
vk_xclipse_adpf_release(void)
{
}

void
vk_xclipse_adpf_frame(void)
{
}

#endif

#ifndef __ANDROID__
void vk_xclipse_adpf_disable_inferred(void) {}
#endif
