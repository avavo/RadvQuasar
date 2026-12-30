/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_NATIVE_POLICY_H
#define QUASAR_NATIVE_POLICY_H
#include <stdbool.h>
#include <stdint.h>
#include <stdatomic.h>
#include <pthread.h>
#include <sys/types.h>
#include "quasar_native.h"
#ifdef __cplusplus
extern "C" {
#endif
#define QUASAR_NATIVE_POLICY_PATH_MAX 107u
struct quasar_native_policy_stats {
   uint64_t accepted, rejected, applied, duplicates, timeouts, io_errors;
};
struct quasar_native_policy_server {
   struct quasar_native_context *context;
   pthread_t thread;
   pthread_mutex_t stats_mutex;
   atomic_bool stop;
   bool initialized, thread_started;
   int fd;
   uid_t allowed_uid;
   uint64_t session_id, generation;
   char socket_path[QUASAR_NATIVE_POLICY_PATH_MAX + 1];
   struct quasar_native_policy_stats stats;
   char seen_ids[128][65];
   char seen_policy[128][97];
   bool seen_previous[128], seen_current[128], history_valid[128];
   unsigned seen_next, seen_count;
};
int quasar_native_policy_start(struct quasar_native_policy_server *server,
                               struct quasar_native_context *context,
                               const char *socket_path, uint64_t session_id);
void quasar_native_policy_stop(struct quasar_native_policy_server *server);
void quasar_native_policy_get_stats(struct quasar_native_policy_server *server,
                                    struct quasar_native_policy_stats *out);
#ifdef __cplusplus
}
#endif
#endif
