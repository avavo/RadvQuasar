/* SPDX-License-Identifier: MIT */
#include "quasar_sync_policy.h"
#include "quasar_diagnostics.h"
#include <assert.h>
#include <errno.h>
#include <stdio.h>

static uint64_t clock_value, waited, submitted;
static int import_wait_status, import_status, import_calls, wait_calls;
static int import_fd_wait(int fd, unsigned timeout) {
   assert(fd == 9 && timeout == 3000); ++wait_calls; return import_wait_status;
}
static int import_fd(void *context, uint32_t handle, int fd) {
   assert(context == &import_status && handle == 42 && (fd == 9 || fd == -1));
   ++import_calls; return import_status;
}
static bool enabled = true;
int quasar_diag_level(void) { return 0; }
void quasar_diag_write(int priority, const char *tag, const char *format, ...) {
   (void)priority; (void)tag; (void)format;
}
bool quasar_profile_enabled(void) { return enabled; }
uint64_t quasar_time_ns(void) { return clock_value; }
void quasar_profile_submit(uint64_t duration) { submitted += duration; }
void quasar_profile_wait(uint64_t duration) { waited += duration; }
struct wait_script { int result, error, fallback, calls; bool last_available; };
static int wait_fence(void *context, uint32_t handle, uint64_t deadline, bool available)
{
   struct wait_script *script = context;
   assert(handle == 42 && deadline == 987654321);
   script->last_available = available;
   ++script->calls;
   errno = script->error;
   return script->calls == 1 ? script->result : script->fallback;
}
int main(void)
{
   const int results[] = {0, -EINVAL, -EOPNOTSUPP, -ETIME, -EIO, -1};
   for (unsigned fd = 0; fd < 2; ++fd)
   for (unsigned wait = 0; wait < sizeof(results) / sizeof(results[0]); ++wait)
   for (unsigned imported = 0; imported < sizeof(results) / sizeof(results[0]); ++imported) {
      import_wait_status = results[wait]; import_status = results[imported];
      import_calls = wait_calls = 0;
      assert(quasar_sync_import_external(&import_status, 42, fd ? 9 : -1, 3000, import_fd_wait, import_fd) == import_status);
      assert(import_calls == 1 && wait_calls == (int)fd);
   }
   unsigned cases = 0;
   for (unsigned availability = 0; availability < 2; ++availability)
   for (unsigned i = 0; i < sizeof(results) / sizeof(results[0]); ++i)
   for (unsigned error = 0; error < 3; ++error) {
      struct wait_script script = {results[i], error == 0 ? EINVAL : error == 1 ? EOPNOTSUPP : EIO, -ETIME, 0, false};
      int normalized = results[i] == -1 ? script.error : -results[i];
      bool fallback = availability && (normalized == EINVAL || normalized == EOPNOTSUPP);
      int expected = fallback ? -ETIME : results[i];
      assert(quasar_sync_prepare_export(&script, 42, 987654321, availability, wait_fence) == expected);
      assert(script.calls == (fallback ? 2 : 1));
      assert(script.last_available == (availability && !fallback));
      ++cases;
   }
   assert(quasar_sync_prepare_export(NULL, 0, 0, false, NULL) == -EINVAL);
   clock_value = 100;
   uint64_t started = quasar_profile_span_begin();
   clock_value = 150; quasar_profile_span_end(started, false);
   clock_value = 75; quasar_profile_span_end(started, true);
   assert(waited == 50 && submitted == 0);
   clock_value = 200; quasar_profile_span_end(started, true);
   assert(submitted == 100);
   enabled = false; assert(!quasar_profile_span_begin());
   puts("PASS sync_policy cases=36 errno_fallback=PASS deadline_preserved=PASS failures_propagated=PASS profiling_clock_regression=PASS");
   return cases != 36;
}
