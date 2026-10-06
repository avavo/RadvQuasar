#define dlopen quasar_test_dlopen
#define dlsym quasar_test_dlsym
#define dlclose quasar_test_dlclose
#define os_time_get_nano quasar_test_time
#include "vk_xclipse_adpf.c"
#undef dlopen
#undef dlsym
#undef dlclose
#undef os_time_get_nano

#include <assert.h>

static int creates, closes, reports, unloads, active_calls, max_calls, rescans;
static bool fail_create, fail_report, fail_set, missing_close, fail_load;
static int64_t fake_time = 1000000000;
static int session_token, library_token;
static int32_t first_tid;

int64_t quasar_test_time(void)
{
   return p_atomic_read(&fake_time);
}

static APerformanceHintManager *test_manager(void)
{
   return (APerformanceHintManager *)&session_token;
}

static APerformanceHintSession *test_create(APerformanceHintManager *mgr, const int32_t *tids,
                                             size_t count, int64_t target)
{
   assert(mgr && count && count <= ADPF_MAX_THREADS && target > 0);
   assert(tids[0] == (int32_t)syscall(SYS_gettid));
   first_tid = tids[0];
   creates++;
   usleep(20000);
   return fail_create ? NULL : (APerformanceHintSession *)&session_token;
}

static int test_report(APerformanceHintSession *session, int64_t duration)
{
   assert(session && duration >= (int64_t)ADPF_MIN_FRAME_NS && duration <= (int64_t)ADPF_MAX_FRAME_NS);
   int n = p_atomic_inc_return(&active_calls);
   if (n > max_calls)
      max_calls = n;
   reports++;
   usleep(100);
   p_atomic_dec(&active_calls);
   return fail_report ? EPIPE : 0;
}

static int test_threads(APerformanceHintSession *session, const int32_t *tids, size_t n)
{
   assert(session && tids && n && n <= ADPF_MAX_THREADS);
   p_atomic_inc(&rescans);
   return fail_set ? EPIPE : 0;
}

static void test_close(APerformanceHintSession *session)
{
   assert(session && active_calls == 0);
   closes++;
}

void *quasar_test_dlopen(const char *name, int flags)
{
   assert(!strcmp(name, "libandroid.so") && flags);
   return fail_load ? NULL : &library_token;
}

void *quasar_test_dlsym(void *lib, const char *symbol)
{
   assert(lib == &library_token);
   if (!strcmp(symbol, "APerformanceHint_getManager")) return (void *)test_manager;
   if (!strcmp(symbol, "APerformanceHint_createSession")) return (void *)test_create;
   if (!strcmp(symbol, "APerformanceHint_reportActualWorkDuration")) return (void *)test_report;
   if (!strcmp(symbol, "APerformanceHint_setThreads")) return (void *)test_threads;
   if (!strcmp(symbol, "APerformanceHint_closeSession")) return missing_close ? NULL : (void *)test_close;
   return NULL;
}

int quasar_test_dlclose(void *lib)
{
   assert(lib == &library_token && active_calls == 0);
   unloads++;
   return 0;
}

static void *frames(void *unused)
{
   (void)unused;
   for (unsigned i = 0; i < 100; i++) {
      p_atomic_add(&fake_time, 3000000);
      vk_xclipse_adpf_frame();
   }
   return NULL;
}

static void clean_state(void)
{
   assert(!adpf_devices && !adpf_session && !adpf_library && !adpf_worker_started);
   assert(!adpf_stopping && !adpf_worker_stop && !adpf_prev_count && !adpf_last_frame_ns);
   assert(creates == closes);
}

int main(void)
{
   setenv("RADV_XCLIPSE_ADPF", "1", 1);
   vk_xclipse_adpf_frame();
   assert(!creates);
   for (unsigned cycle = 0; cycle < 16; cycle++) {
      vk_xclipse_adpf_acquire();
      vk_xclipse_adpf_acquire();
      pthread_t th[8];
      for (unsigned i = 0; i < 8; i++)
         assert(!pthread_create(&th[i], NULL, frames, NULL));
      for (unsigned i = 0; i < 8; i++)
         assert(!pthread_join(th[i], NULL));
      assert(creates == (int)cycle + 1 && first_tid && max_calls == 1);
      assert(adpf_session && adpf_worker_started);
      vk_xclipse_adpf_release();
      assert(adpf_devices == 1 && closes == (int)cycle);
      vk_xclipse_adpf_release();
      clean_state();
   }
   assert(reports > 0);

   vk_xclipse_adpf_acquire();
   vk_xclipse_adpf_frame();
   pthread_t render;
   assert(!pthread_create(&render, NULL, frames, NULL));
   assert(!pthread_join(render, NULL));
   usleep(1200000);
   assert(p_atomic_read(&rescans) > 0);
   vk_xclipse_adpf_release();
   clean_state();

   int created = creates;
   setenv("RADV_XCLIPSE_ADPF", "0", 1);
   vk_xclipse_adpf_acquire();
   vk_xclipse_adpf_frame();
   vk_xclipse_adpf_release();
   clean_state();
   assert(creates == created);
   setenv("RADV_XCLIPSE_ADPF", "1", 1);

   fail_load = true;
   vk_xclipse_adpf_acquire(); vk_xclipse_adpf_frame(); vk_xclipse_adpf_release();
   clean_state(); fail_load = false;
   missing_close = true;
   vk_xclipse_adpf_acquire(); vk_xclipse_adpf_frame(); vk_xclipse_adpf_release();
   clean_state(); missing_close = false;
   fail_create = true;
   vk_xclipse_adpf_acquire(); vk_xclipse_adpf_frame();
   assert(!adpf_session && !adpf_worker_started && adpf_state == ADPF_OFF);
   vk_xclipse_adpf_release();
   creates--; clean_state(); fail_create = false;

   fail_report = true;
   vk_xclipse_adpf_acquire(); vk_xclipse_adpf_frame();
   p_atomic_add(&fake_time, 3000000);
   vk_xclipse_adpf_frame();
   assert(adpf_state == ADPF_OFF && adpf_worker_stop);
   int count = reports;
   vk_xclipse_adpf_frame(); assert(reports == count);
   vk_xclipse_adpf_release(); clean_state();
   fail_report = false;
   fail_set = true;
   vk_xclipse_adpf_acquire(); vk_xclipse_adpf_frame();
   assert(!pthread_create(&render, NULL, frames, NULL));
   assert(!pthread_join(render, NULL));
   usleep(1200000);
   pthread_mutex_lock(&adpf_mtx);
   assert(adpf_state == ADPF_OFF && adpf_worker_stop);
   pthread_mutex_unlock(&adpf_mtx);
   vk_xclipse_adpf_release(); clean_state();
   printf("adpf_lifecycle=PASS cycles=16 presenters=8 concurrent_frames=12800 rescan=PASS disabled=PASS failure_paths=5 serialized=1 gpu_tested=0 creates=%d closes=%d unloads=%d\n", creates, closes, unloads);
   return 0;
}
