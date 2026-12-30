/* SPDX-License-Identifier: MIT */
#include "quasar_native_exporter.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
struct sink { char data[8192]; size_t used; unsigned calls; int fail; };
static int write_sink(void *opaque, const char *data, size_t size)
{
   struct sink *s = opaque; s->calls++;
   if (s->fail) return -1;
   if (size > sizeof(s->data) - s->used) return -1;
   memcpy(s->data + s->used, data, size); s->used += size; return 0;
}
int main(void)
{
   struct quasar_native_context ctx;
   struct quasar_native_config cfg = {.api_version=QUASAR_NATIVE_API_VERSION,
      .struct_size=sizeof(cfg), .enabled_modules=QUASAR_NATIVE_MODULE_ARTIFACT,
      .event_capacity=8, .enabled=true};
   assert(quasar_native_init(&ctx, &cfg) == QUASAR_NATIVE_OK);
   assert(quasar_native_set_module_enabled(&ctx, QUASAR_NATIVE_MODULE_ARTIFACT, false) == QUASAR_NATIVE_OK);
   quasar_native_artifact_lookup(&ctx, true, 0x1234);
   struct quasar_native_event ev;
   assert(quasar_native_event_pop(&ctx, &ev) == QUASAR_NATIVE_EMPTY);
   assert(quasar_native_set_module_enabled(&ctx, QUASAR_NATIVE_MODULE_ARTIFACT, true) == QUASAR_NATIVE_OK);
   quasar_native_artifact_lookup(&ctx, true, 0x1234);
   quasar_native_artifact_lookup(&ctx, false, 0x5678);
   struct sink sink = {0}; struct quasar_native_exporter ex;
   assert(quasar_native_exporter_init(&ex, &ctx, 77, write_sink, &sink) == QUASAR_NATIVE_OK);
   uint32_t n = 0;
   assert(quasar_native_exporter_pump(&ex, 8, &n) == QUASAR_NATIVE_OK && n == 2);
   assert(strstr(sink.data, "\"protocol_version\":1") != NULL);
   assert(strstr(sink.data, "\"session_id\":77") != NULL);
   assert(strstr(sink.data, "\"event_type\":\"cache_lookup\"") != NULL);
   assert(strstr(sink.data, "\"sequence\":2") != NULL);
   sink.fail = 1; quasar_native_artifact_insert(&ctx, true, 99);
   assert(quasar_native_exporter_pump(&ex, 1, &n) == QUASAR_NATIVE_OK && n == 0);
   assert(ex.transport_failures == 1);
   assert(ex.pending_valid && ex.pending_size > 0);
   sink.fail = 0;
   assert(quasar_native_exporter_pump(&ex, 1, &n) == QUASAR_NATIVE_OK && n == 1);
   assert(!ex.pending_valid && strstr(sink.data, "\"event_type\":\"cache_insert\"") != NULL);
   quasar_native_exporter_finish(&ex); quasar_native_finish(&ctx);
   puts("QNIL exporter contracts: PASS (failed frame retained and retried)"); return 0;
}
