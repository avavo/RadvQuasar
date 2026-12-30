/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L
#include "quasar_native_ipc.h"
#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>

static uint64_t now_ns(void)
{
   struct timespec ts;
   return clock_gettime(CLOCK_MONOTONIC, &ts) == 0 ?
      (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec : 1;
}
static void stats_add(struct quasar_native_ipc *ipc, uint64_t *field, uint64_t n)
{
   pthread_mutex_lock(&ipc->stats_mutex); *field += n; pthread_mutex_unlock(&ipc->stats_mutex);
}
static int wait_fd(struct quasar_native_ipc *ipc, short events, uint32_t timeout_ms)
{
   struct pollfd pfd = {.fd = ipc->fd, .events = events};
   uint64_t deadline = now_ns() + (uint64_t)timeout_ms * 1000000ull;
   while (!atomic_load_explicit(&ipc->stop, memory_order_acquire)) {
      uint64_t now = now_ns();
      if (now >= deadline)
         return -1;
      uint32_t remaining = (uint32_t)((deadline - now + 999999ull) / 1000000ull);
      int slice = (int)(remaining > 100u ? 100u : remaining);
      int rc = poll(&pfd, 1, slice ? slice : 1);
      if (rc < 0 && errno == EINTR)
         continue;
      if (rc < 0)
         return -1;
      if (rc == 0)
         continue;
      if (pfd.revents & (POLLERR | POLLHUP | POLLNVAL))
         return -1;
      return (pfd.revents & events) ? 0 : -1;
   }
   return -1;
}
static void sleep_ms_interruptible(struct quasar_native_ipc *ipc, uint32_t ms)
{
   const uint32_t slice_ms = 10;
   while (ms && !atomic_load_explicit(&ipc->stop, memory_order_acquire)) {
      uint32_t step = ms < slice_ms ? ms : slice_ms;
      struct timespec ts = {.tv_sec = 0, .tv_nsec = (long)step * 1000000l};
      nanosleep(&ts, NULL);
      ms -= step;
   }
}
static bool peer_closed(struct quasar_native_ipc *ipc)
{
   struct pollfd pfd = {.fd = ipc->fd, .events = 0};
   int rc;
   do { rc = poll(&pfd, 1, 0); } while (rc < 0 && errno == EINTR);
   return rc > 0 && (pfd.revents & (POLLERR | POLLHUP | POLLNVAL)) != 0;
}
static int connect_endpoint(struct quasar_native_ipc *ipc)
{
   int type = ipc->socket_kind == QUASAR_NATIVE_IPC_SEQPACKET ? SOCK_SEQPACKET : SOCK_STREAM;
   ipc->fd = socket(AF_UNIX, type | SOCK_NONBLOCK, 0);
   if (ipc->fd < 0) return -1;
   struct sockaddr_un addr = {.sun_family = AF_UNIX};
   memcpy(addr.sun_path, ipc->socket_path, strlen(ipc->socket_path) + 1);
   socklen_t len = (socklen_t)(offsetof(struct sockaddr_un, sun_path) + strlen(addr.sun_path) + 1);
   int rc = connect(ipc->fd, (struct sockaddr *)&addr, len);
   if (rc < 0 && errno != EINPROGRESS) goto fail;
   if (rc < 0) {
      if (wait_fd(ipc, POLLOUT, ipc->connect_timeout_ms) != 0) goto fail;
      int err = 0; socklen_t errlen = sizeof(err);
      if (getsockopt(ipc->fd, SOL_SOCKET, SO_ERROR, &err, &errlen) != 0 || err) goto fail;
   }
   return 0;
fail:
   close(ipc->fd); ipc->fd = -1; return -1;
}
static int ipc_write(void *userdata, const char *data, size_t size)
{
   struct quasar_native_ipc *ipc = userdata;
   size_t off = 0;
   const uint64_t deadline = now_ns() + (uint64_t)ipc->io_timeout_ms * 1000000ull;
   while (off < size && !atomic_load(&ipc->stop)) {
      ssize_t n = send(ipc->fd, data + off, size - off, MSG_DONTWAIT | MSG_NOSIGNAL);
      if (n > 0) {
         off += (size_t)n;
         if (ipc->socket_kind == QUASAR_NATIVE_IPC_SEQPACKET && off != size) return -1;
         continue;
      }
      if (n == 0 || (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)) return -1;
      uint64_t now = now_ns();
      if (now >= deadline) return -1;
      uint32_t remain = (uint32_t)((deadline - now + 999999ull) / 1000000ull);
      if (wait_fd(ipc, POLLOUT, remain ? remain : 1) != 0) return -1;
   }
   if (off != size) return -1;
   stats_add(ipc, &ipc->stats.events_sent, 1);
   stats_add(ipc, &ipc->stats.bytes_sent, size);
   return 0;
}
static void *worker(void *arg)
{
   struct quasar_native_ipc *ipc = arg;
   uint32_t delay = ipc->reconnect_initial_ms;
   bool ever_connected = false;
   while (!atomic_load_explicit(&ipc->stop, memory_order_acquire)) {
      stats_add(ipc, &ipc->stats.connect_attempts, 1);
      if (connect_endpoint(ipc) != 0) {
         sleep_ms_interruptible(ipc, delay);
         if (delay < ipc->reconnect_max_ms) {
            uint32_t next = delay > ipc->reconnect_max_ms / 2 ? ipc->reconnect_max_ms : delay * 2;
            delay = next;
         }
         continue;
      }
      stats_add(ipc, &ipc->stats.connections, 1);
      if (ever_connected) stats_add(ipc, &ipc->stats.reconnects, 1);
      ever_connected = true; delay = ipc->reconnect_initial_ms;
      while (!atomic_load_explicit(&ipc->stop, memory_order_acquire)) {
         uint32_t exported = 0;
         int rc = quasar_native_exporter_pump(&ipc->exporter, ipc->batch_size, &exported);
         if (rc != QUASAR_NATIVE_OK) stats_add(ipc, &ipc->stats.exporter_failures, 1);
         if (ipc->exporter.transport_failures) {
            stats_add(ipc, &ipc->stats.send_failures, ipc->exporter.transport_failures);
            ipc->exporter.transport_failures = 0;
            break;
         }
         if (peer_closed(ipc))
            break;
         if (!exported) {
            struct timespec ts = {.tv_sec = 0, .tv_nsec = 2000000l};
            nanosleep(&ts, NULL);
         }
      }
      if (ipc->fd >= 0) { close(ipc->fd); ipc->fd = -1; stats_add(ipc, &ipc->stats.disconnects, 1); }
   }
   if (ipc->fd >= 0) { close(ipc->fd); ipc->fd = -1; }
   return NULL;
}
int quasar_native_ipc_start(struct quasar_native_ipc *ipc,
                            struct quasar_native_context *ctx,
                            const struct quasar_native_ipc_config *cfg)
{
   if (!ipc || !ctx || !cfg || cfg->struct_size < sizeof(*cfg) || !cfg->socket_path ||
       !*cfg->socket_path || strlen(cfg->socket_path) > QUASAR_NATIVE_IPC_PATH_MAX ||
       (cfg->socket_kind != QUASAR_NATIVE_IPC_SEQPACKET && cfg->socket_kind != QUASAR_NATIVE_IPC_STREAM) ||
       !atomic_load_explicit(&ctx->initialized, memory_order_acquire)) return QUASAR_NATIVE_INVALID;
   memset(ipc, 0, sizeof(*ipc)); ipc->fd = -1; ipc->context = ctx;
   ipc->socket_kind = cfg->socket_kind; ipc->batch_size = cfg->batch_size ? cfg->batch_size : QUASAR_NATIVE_EXPORT_DEFAULT_BATCH;
   if (ipc->batch_size > 128) ipc->batch_size = 128;
   ipc->connect_timeout_ms = cfg->connect_timeout_ms ? cfg->connect_timeout_ms : 100;
   ipc->io_timeout_ms = cfg->io_timeout_ms ? cfg->io_timeout_ms : 100;
   ipc->reconnect_initial_ms = cfg->reconnect_initial_ms ? cfg->reconnect_initial_ms : 100;
   ipc->reconnect_max_ms = cfg->reconnect_max_ms ? cfg->reconnect_max_ms : 2000;
   if (ipc->connect_timeout_ms > 60000) ipc->connect_timeout_ms = 60000;
   if (ipc->io_timeout_ms > 60000) ipc->io_timeout_ms = 60000;
   if (ipc->reconnect_initial_ms > 60000) ipc->reconnect_initial_ms = 60000;
   if (ipc->reconnect_max_ms > 60000) ipc->reconnect_max_ms = 60000;
   if (ipc->reconnect_max_ms < ipc->reconnect_initial_ms) ipc->reconnect_max_ms = ipc->reconnect_initial_ms;
   strcpy(ipc->socket_path, cfg->socket_path);
   ipc->session_id = cfg->session_id ? cfg->session_id : (now_ns() ^ ((uint64_t)getpid() << 32));
   if (!ipc->session_id) ipc->session_id = 1;
   if (pthread_mutex_init(&ipc->stats_mutex, NULL) != 0) return QUASAR_NATIVE_INVALID;
   atomic_init(&ipc->stop, false);
   if (quasar_native_exporter_init(&ipc->exporter, ctx, ipc->session_id, ipc_write, ipc) != QUASAR_NATIVE_OK) {
      pthread_mutex_destroy(&ipc->stats_mutex); return QUASAR_NATIVE_INVALID;
   }
   ipc->initialized = true;
   if (pthread_create(&ipc->thread, NULL, worker, ipc) != 0) {
      quasar_native_exporter_finish(&ipc->exporter); pthread_mutex_destroy(&ipc->stats_mutex);
      ipc->initialized = false; return QUASAR_NATIVE_INVALID;
   }
   ipc->thread_started = true;
   return QUASAR_NATIVE_OK;
}
void quasar_native_ipc_stop(struct quasar_native_ipc *ipc)
{
   if (!ipc || !ipc->initialized) return;
   atomic_store_explicit(&ipc->stop, true, memory_order_release);
   if (ipc->thread_started) pthread_join(ipc->thread, NULL);
   quasar_native_exporter_finish(&ipc->exporter);
   pthread_mutex_destroy(&ipc->stats_mutex);
   ipc->initialized = false; ipc->thread_started = false; ipc->context = NULL;
}
void quasar_native_ipc_get_stats(struct quasar_native_ipc *ipc, struct quasar_native_ipc_stats *out)
{
   if (!ipc || !out || !ipc->initialized) return;
   pthread_mutex_lock(&ipc->stats_mutex); *out = ipc->stats; pthread_mutex_unlock(&ipc->stats_mutex);
}
