/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_NATIVE_IPC_H
#define QUASAR_NATIVE_IPC_H
#include <stdbool.h>
#include <stdint.h>
#include <stdatomic.h>
#include <pthread.h>
#include "quasar_native_exporter.h"
#ifdef __cplusplus
extern "C" {
#endif
#define QUASAR_NATIVE_IPC_PATH_MAX 107u
enum quasar_native_ipc_socket_kind { QUASAR_NATIVE_IPC_SEQPACKET = 1, QUASAR_NATIVE_IPC_STREAM = 2 };
struct quasar_native_ipc_config {
   uint32_t struct_size;
   uint32_t socket_kind;
   uint32_t batch_size;
   uint32_t connect_timeout_ms;
   uint32_t io_timeout_ms;
   uint32_t reconnect_initial_ms;
   uint32_t reconnect_max_ms;
   uint64_t session_id; /* zero requests a process/time-derived session id */
   const char *socket_path;
};
struct quasar_native_ipc_stats {
   uint64_t connect_attempts, connections, disconnects, reconnects;
   uint64_t events_sent, send_failures, bytes_sent, exporter_failures;
};
struct quasar_native_ipc {
   struct quasar_native_context *context;
   struct quasar_native_exporter exporter;
   pthread_t thread;
   pthread_mutex_t stats_mutex;
   atomic_bool stop;
   bool initialized, thread_started;
   int fd;
   uint32_t socket_kind, batch_size, connect_timeout_ms, io_timeout_ms;
   uint32_t reconnect_initial_ms, reconnect_max_ms;
   uint64_t session_id;
   char socket_path[QUASAR_NATIVE_IPC_PATH_MAX + 1];
   struct quasar_native_ipc_stats stats;
};
int quasar_native_ipc_start(struct quasar_native_ipc *ipc,
                            struct quasar_native_context *context,
                            const struct quasar_native_ipc_config *config);
void quasar_native_ipc_stop(struct quasar_native_ipc *ipc);
void quasar_native_ipc_get_stats(struct quasar_native_ipc *ipc,
                                 struct quasar_native_ipc_stats *out);
#ifdef __cplusplus
}
#endif
#endif
