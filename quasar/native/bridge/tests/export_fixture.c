/* SPDX-License-Identifier: MIT */
#include "quasar_native_exporter.h"
#include <stdio.h>
static int stdout_writer(void *userdata, const char *data, size_t size)
{ (void)userdata; return fwrite(data, 1, size, stdout) == size ? 0 : -1; }
int main(void)
{
   struct quasar_native_context ctx;
   struct quasar_native_config cfg = {.api_version=QUASAR_NATIVE_API_VERSION,
      .struct_size=sizeof(cfg), .enabled_modules=QUASAR_NATIVE_MODULE_ARTIFACT | QUASAR_NATIVE_MODULE_SCHEDULER,
      .event_capacity=16, .enabled=true};
   if (quasar_native_init(&ctx, &cfg) != QUASAR_NATIVE_OK) return 1;
   quasar_native_artifact_lookup(&ctx, true, 0xabc);
   quasar_native_task_begin(&ctx, 3, 0xdef);
   quasar_native_task_end(&ctx, 1, 0, 2500000);
   struct quasar_native_exporter exporter;
   if (quasar_native_exporter_init(&exporter, &ctx, 20261229, stdout_writer, NULL) != QUASAR_NATIVE_OK) return 2;
   uint32_t exported = 0;
   int rc = quasar_native_exporter_pump(&exporter, 16, &exported);
   quasar_native_exporter_finish(&exporter);
   quasar_native_finish(&ctx);
   return rc == QUASAR_NATIVE_OK && exported == 3 ? 0 : 3;
}
