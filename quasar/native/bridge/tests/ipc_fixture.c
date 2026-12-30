/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L
#include "quasar_native_ipc.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
int main(int argc, char **argv)
{
   if (argc < 2 || argc > 3) return 2;
   struct quasar_native_context ctx;
   const struct quasar_native_config qcfg = {
      .api_version = QUASAR_NATIVE_API_VERSION, .struct_size = sizeof(qcfg),
      .enabled_modules = QUASAR_NATIVE_MODULE_ARTIFACT | QUASAR_NATIVE_MODULE_SCHEDULER,
      .event_capacity = 64, .enabled = true,
   };
   assert(quasar_native_init(&ctx, &qcfg) == QUASAR_NATIVE_OK);
   struct quasar_native_ipc ipc;
   const struct quasar_native_ipc_config cfg = {
      .struct_size = sizeof(cfg), .socket_kind = (argc == 3 && strcmp(argv[2], "stream") == 0) ? QUASAR_NATIVE_IPC_STREAM : QUASAR_NATIVE_IPC_SEQPACKET,
      .batch_size = 16, .connect_timeout_ms = 100, .io_timeout_ms = 100,
      .reconnect_initial_ms = 20, .reconnect_max_ms = 100,
      .session_id = 0, .socket_path = argv[1],
   };
   assert(quasar_native_ipc_start(&ipc, &ctx, &cfg) == QUASAR_NATIVE_OK);
   quasar_native_artifact_lookup(&ctx, true, 0xabc);
   uint64_t task = quasar_native_task_begin(&ctx, 7, 0xdef);
   quasar_native_task_end(&ctx, task, 0, 2500000);
   struct timespec pause = {.tv_sec = 0, .tv_nsec = 250000000};
   nanosleep(&pause, NULL);
   struct quasar_native_ipc_stats stats;
   quasar_native_ipc_get_stats(&ipc, &stats);
   quasar_native_ipc_stop(&ipc);
   quasar_native_finish(&ctx);
   printf("connections=%llu events_sent=%llu bytes_sent=%llu\n",
          (unsigned long long)stats.connections,
          (unsigned long long)stats.events_sent,
          (unsigned long long)stats.bytes_sent);
   return stats.events_sent == 3 ? 0 : 3;
}
