#include "wrapper-frame-trace.h"
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include <sys/syscall.h>

static pthread_once_t trace_once = PTHREAD_ONCE_INIT;
static FILE *trace_file;
static uint64_t trace_start;
static uint64_t trace_min_ns = 100000;
static uint64_t trace_delay_ns;
static unsigned trace_limit = 20000;
static atomic_uint trace_count;

static uint64_t
trace_now(void)
{
   struct timespec value;
   clock_gettime(CLOCK_MONOTONIC, &value);
   return (uint64_t)value.tv_sec * 1000000000 + value.tv_nsec;
}

static void
trace_initialize(void)
{
   const char *path = getenv("WRAPPER_FRAME_TRACE_FILE");
   if (!path || !path[0])
      return;
   const char *value = getenv("WRAPPER_FRAME_TRACE_MIN_US");
   if (value)
      trace_min_ns = strtoull(value, NULL, 10) * 1000;
   value = getenv("WRAPPER_FRAME_TRACE_START_MS");
   if (value)
      trace_delay_ns = strtoull(value, NULL, 10) * 1000000;
   value = getenv("WRAPPER_FRAME_TRACE_LIMIT");
   if (value)
      trace_limit = strtoul(value, NULL, 10);
   trace_file = fopen(path, "a");
   trace_start = trace_now();
   if (trace_file) {
      setvbuf(trace_file, NULL, _IOFBF, 65536);
      fprintf(trace_file, "{\"header\":1,\"pid\":%d,\"start_ns\":%llu}\n",
              getpid(), (unsigned long long)trace_start);
   }
}

struct wrapper_frame_scope
wrapper_frame_begin(const char *api, uint64_t object, uint64_t argument, bool marker)
{
   struct wrapper_frame_scope scope = {
      .api = api, .object = object, .argument = argument,
      .result = INT32_MIN, .marker = marker,
   };
   pthread_once(&trace_once, trace_initialize);
   if (!trace_file || atomic_load_explicit(&trace_count, memory_order_relaxed) >= trace_limit)
      return scope;
   uint64_t now = trace_now();
   if (now - trace_start >= trace_delay_ns)
      scope.start = now;
   return scope;
}

void
wrapper_frame_end(struct wrapper_frame_scope *scope)
{
   if (!scope->start)
      return;
   uint64_t end = trace_now();
   if (!scope->marker && end - scope->start < trace_min_ns)
      return;
   unsigned index = atomic_fetch_add_explicit(&trace_count, 1, memory_order_relaxed);
   if (index >= trace_limit)
      return;
   fprintf(trace_file,
           "{\"api\":\"%s\",\"tid\":%ld,\"object\":%llu,\"arg\":%llu,"
           "\"start_ns\":%llu,\"end_ns\":%llu,\"result\":%d}\n",
           scope->api, syscall(SYS_gettid), (unsigned long long)scope->object,
           (unsigned long long)scope->argument, (unsigned long long)scope->start,
           (unsigned long long)end, scope->result);
   if ((index & 127) == 127 || index + 1 == trace_limit)
      fflush(trace_file);
}

void
wrapper_frame_gpu(uint64_t queue, unsigned sample, uint64_t cpu, uint64_t start,
                  uint64_t end, float period, int result)
{
   if (!trace_file)
      return;
   fprintf(trace_file,
           "{\"gpu\":true,\"queue\":%llu,\"sample\":%u,\"cpu_submit_ns\":%llu,"
           "\"gpu_start\":%llu,\"gpu_end\":%llu,\"period_ns\":%.9g,\"result\":%d}\n",
           (unsigned long long)queue, sample, (unsigned long long)cpu,
           (unsigned long long)start, (unsigned long long)end, period, result);
   fflush(trace_file);
}
