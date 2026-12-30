/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L
#include "quasar_native_ipc.h"
#include <assert.h>
#include <stdio.h>
#include <time.h>
static void pause_ms(long ms) { struct timespec ts = {.tv_sec = ms / 1000, .tv_nsec = (ms % 1000) * 1000000l}; nanosleep(&ts, NULL); }
int main(int argc, char **argv)
{
   if (argc != 2) return 2;
   struct quasar_native_context ctx;
   const struct quasar_native_config qcfg = {.api_version = QUASAR_NATIVE_API_VERSION,
      .struct_size = sizeof(qcfg), .enabled_modules = QUASAR_NATIVE_MODULE_ARTIFACT,
      .event_capacity = 32, .enabled = true};
   assert(quasar_native_init(&ctx, &qcfg) == QUASAR_NATIVE_OK);
   struct quasar_native_ipc ipc;
   const struct quasar_native_ipc_config cfg = {.struct_size = sizeof(cfg),
      .socket_kind = QUASAR_NATIVE_IPC_SEQPACKET, .batch_size = 8,
      .connect_timeout_ms = 100, .io_timeout_ms = 100,
      .reconnect_initial_ms = 20, .reconnect_max_ms = 100,
      .session_id = 0, .socket_path = argv[1]};
   assert(quasar_native_ipc_start(&ipc, &ctx, &cfg) == QUASAR_NATIVE_OK);
   quasar_native_artifact_lookup(&ctx, true, 1);
   pause_ms(150);
   quasar_native_artifact_lookup(&ctx, true, 2);
   pause_ms(350);
   quasar_native_artifact_lookup(&ctx, true, 3);
   pause_ms(200);
   quasar_native_artifact_lookup(&ctx, true, 4);
   pause_ms(150);
   struct quasar_native_ipc_stats stats;
   quasar_native_ipc_get_stats(&ipc, &stats);
   quasar_native_ipc_stop(&ipc); quasar_native_finish(&ctx);
   printf("connections=%llu reconnects=%llu send_failures=%llu events_sent=%llu\n",
      (unsigned long long)stats.connections, (unsigned long long)stats.reconnects,
      (unsigned long long)stats.send_failures, (unsigned long long)stats.events_sent);
   return stats.connections >= 2 && stats.reconnects >= 1 && stats.events_sent >= 3 ? 0 : 3;
}
