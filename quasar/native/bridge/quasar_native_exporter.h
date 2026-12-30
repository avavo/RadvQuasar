/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_NATIVE_EXPORTER_H
#define QUASAR_NATIVE_EXPORTER_H
#include <stddef.h>
#include <stdint.h>
#include "../quasar_native.h"
#ifdef __cplusplus
extern "C" {
#endif
#define QUASAR_NATIVE_PROTOCOL_VERSION 1u
#define QUASAR_NATIVE_EXPORT_LINE_MAX 768u
#define QUASAR_NATIVE_EXPORT_DEFAULT_BATCH 32u
typedef int (*quasar_native_write_fn)(void *userdata, const char *data, size_t size);
struct quasar_native_exporter {
   struct quasar_native_context *context;
   quasar_native_write_fn write;
   void *userdata;
   uint64_t session_id;
   uint64_t last_event_id;
   uint64_t sequence_gaps;
   uint64_t transport_failures;
   uint64_t pop_contentions;
   char pending_line[QUASAR_NATIVE_EXPORT_LINE_MAX];
   size_t pending_size;
   bool pending_valid;
   bool initialized;
};
int quasar_native_exporter_init(struct quasar_native_exporter *exporter,
                                struct quasar_native_context *context,
                                uint64_t session_id,
                                quasar_native_write_fn write_fn, void *userdata);
/* Pump at most max_events. The write callback must be bounded/non-blocking. */
int quasar_native_exporter_pump(struct quasar_native_exporter *exporter, uint32_t max_events,
                                uint32_t *exported_events);
void quasar_native_exporter_finish(struct quasar_native_exporter *exporter);
#ifdef __cplusplus
}
#endif
#endif
