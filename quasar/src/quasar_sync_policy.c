/* SPDX-License-Identifier: MIT */
#include "quasar_sync_policy.h"
#include "quasar_diagnostics.h"
#include <errno.h>
#include <limits.h>
#ifdef __ANDROID__
#include <poll.h>
#include <time.h>
#endif

int
quasar_sync_import_external(void *context, uint32_t handle, int fd, unsigned timeout_ms,
                            quasar_fd_wait wait, quasar_fence_import import)
{
   if (!import || !wait) return -EINVAL;
   const int wait_status = fd >= 0 ? wait(fd, timeout_ms) : 0;
   if (wait_status)
      QUASAR_TRACE("external fence prewait fd=%d result=%d; preserving asynchronous import", fd, wait_status);
   return import(context, handle, fd);
}

int
quasar_sync_prepare_export(void *context, uint32_t handle, uint64_t deadline,
                           bool has_availability, quasar_fence_wait wait)
{
   if (!wait)
      return -EINVAL;
   errno = 0;
   int result = wait(context, handle, deadline, has_availability);
   int error = result == -1 ? errno : -result;
   if (has_availability && (error == EINVAL || error == EOPNOTSUPP))
      result = wait(context, handle, deadline, false);
   return result;
}

int
quasar_sync_export_external(void *context, uint32_t handle, uint64_t deadline,
                            bool has_availability, quasar_fence_wait wait, quasar_fence_export emit, int *fd)
{
   if (!emit) return -EINVAL;
   int status = quasar_sync_prepare_export(context, handle, deadline, has_availability, wait);
   return status ? status : emit(context, handle, fd);
}

int
quasar_sync_wait_fd(int fd, unsigned timeout_ms)
{
   if (fd < 0)
      return 0;
#ifdef __ANDROID__
   struct timespec now;
   if (clock_gettime(CLOCK_MONOTONIC, &now))
      return -errno;
   uint64_t deadline = (uint64_t)now.tv_sec * 1000 + now.tv_nsec / 1000000 + timeout_ms;
   struct pollfd descriptor = {.fd = fd, .events = POLLIN};
   for (;;) {
      if (clock_gettime(CLOCK_MONOTONIC, &now))
         return -errno;
      uint64_t current = (uint64_t)now.tv_sec * 1000 + now.tv_nsec / 1000000;
      uint64_t remaining = deadline > current ? deadline - current : 0;
      int result = poll(&descriptor, 1, remaining > INT_MAX ? INT_MAX : (int)remaining);
      if (result > 0)
         return descriptor.revents & POLLIN ? 0 : -EINVAL;
      if (!result)
         return -ETIME;
      if (errno != EINTR)
         return -errno;
   }
#else
   (void)timeout_ms;
   return -ENOSYS;
#endif
}

uint64_t
quasar_profile_span_begin(void)
{
   return quasar_profile_enabled() ? quasar_time_ns() : 0;
}

void
quasar_profile_span_end(uint64_t started, bool submission)
{
   if (!started)
      return;
   uint64_t end = quasar_time_ns();
   if (end < started)
      return;
   if (submission)
      quasar_profile_submit(end - started);
   else
      quasar_profile_wait(end - started);
}
