/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L
#include "quasar_native_ipc.h"
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <time.h>
struct producer_arg { struct quasar_native_context *ctx; unsigned count; };
static void *produce(void *p)
{
   struct producer_arg *a = p;
   for (unsigned i = 0; i < a->count; ++i)
      quasar_native_artifact_lookup(a->ctx, (i & 1u) == 0, i);
   return NULL;
}
int main(int argc, char **argv)
{
   if (argc != 2) return 2;
   struct quasar_native_context ctx;
   const struct quasar_native_config qcfg = {
      .api_version = QUASAR_NATIVE_API_VERSION, .struct_size = sizeof(qcfg),
      .enabled_modules = QUASAR_NATIVE_MODULE_ARTIFACT, .event_capacity = 128, .enabled = true,
   };
   assert(quasar_native_init(&ctx, &qcfg) == QUASAR_NATIVE_OK);
   struct quasar_native_ipc ipc;
   const struct quasar_native_ipc_config cfg = {
      .struct_size = sizeof(cfg), .socket_kind = QUASAR_NATIVE_IPC_SEQPACKET,
      .batch_size = 32, .connect_timeout_ms = 100, .io_timeout_ms = 100,
      .reconnect_initial_ms = 20, .reconnect_max_ms = 100, .session_id = 0,
      .socket_path = argv[1],
   };
   assert(quasar_native_ipc_start(&ipc, &ctx, &cfg) == QUASAR_NATIVE_OK);
   struct timespec connect_pause = {.tv_sec = 0, .tv_nsec = 1000000};
   struct quasar_native_ipc_stats connected_stats;
   for (unsigned i = 0; i < 500; ++i) {
      quasar_native_ipc_get_stats(&ipc, &connected_stats);
      if (connected_stats.connections) break;
      nanosleep(&connect_pause, NULL);
   }
   if (!connected_stats.connections) { quasar_native_ipc_stop(&ipc); quasar_native_finish(&ctx); return 4; }
   enum { THREADS = 6, EVENTS_PER_THREAD = 50000 };
   pthread_t threads[THREADS];
   struct producer_arg args[THREADS];
   for (unsigned i = 0; i < THREADS; ++i) {
      args[i] = (struct producer_arg){.ctx = &ctx, .count = EVENTS_PER_THREAD};
      assert(pthread_create(&threads[i], NULL, produce, &args[i]) == 0);
   }
   struct timespec pause = {.tv_sec = 0, .tv_nsec = 1000000};
   struct quasar_native_ipc_stats stats = {0};
   /* Wait for a real export before racing shutdown with active producers. */
   for (unsigned i = 0; i < 1000; ++i) {
      quasar_native_ipc_get_stats(&ipc, &stats);
      if (stats.events_sent > 0)
         break;
      nanosleep(&pause, NULL);
   }
   quasar_native_ipc_stop(&ipc); /* shutdown while producer threads are still active */
   for (unsigned i = 0; i < THREADS; ++i) pthread_join(threads[i], NULL);
   uint64_t dropped = atomic_load(&ctx.dropped_events);
   quasar_native_finish(&ctx);
   printf("events_sent=%llu dropped=%llu connections=%llu\n",
          (unsigned long long)stats.events_sent, (unsigned long long)dropped,
          (unsigned long long)stats.connections);
   return stats.events_sent > 0 && dropped > 0 ? 0 : 3;
}
