/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L
#include "quasar_native_policy.h"
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
static volatile sig_atomic_t stop_requested;
static void on_signal(int sig) { (void)sig; stop_requested = 1; }
int main(int argc, char **argv)
{
   if (argc != 2) return 2;
   struct sigaction sa = {.sa_handler = on_signal};
   sigemptyset(&sa.sa_mask); sigaction(SIGTERM, &sa, NULL); sigaction(SIGINT, &sa, NULL);
   struct quasar_native_context ctx;
   struct quasar_native_config cfg = {.api_version=QUASAR_NATIVE_API_VERSION,
      .struct_size=sizeof(cfg), .enabled_modules=QUASAR_NATIVE_MODULE_ARTIFACT |
      QUASAR_NATIVE_MODULE_SCHEDULER, .event_capacity=32, .device_id=77, .enabled=true};
   if (quasar_native_init(&ctx, &cfg) != QUASAR_NATIVE_OK) return 3;
   struct quasar_native_policy_server server;
   if (quasar_native_policy_start(&server, &ctx, argv[1], 42) != QUASAR_NATIVE_OK) {
      quasar_native_finish(&ctx); return 4;
   }
   puts("READY"); fflush(stdout);
   while (!stop_requested) {
      struct timespec ts = {.tv_sec=0,.tv_nsec=10000000}; nanosleep(&ts,NULL);
   }
   quasar_native_policy_stop(&server); quasar_native_finish(&ctx); return 0;
}
