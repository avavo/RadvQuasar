/* SPDX-License-Identifier: MIT */
#include "quasar_native_exporter.h"
#include <stdio.h>
#include <string.h>

static const char *event_name(uint32_t type)
{
   switch (type) {
   case QNIL_EVENT_CACHE_LOOKUP: return "cache_lookup";
   case QNIL_EVENT_CACHE_INSERT: return "cache_insert";
   case QNIL_EVENT_COMPILE_BEGIN: return "compile_begin";
   case QNIL_EVENT_COMPILE_END: return "compile_end";
   case QNIL_EVENT_RESOURCE_CREATE: return "resource_create";
   case QNIL_EVENT_RESOURCE_DESTROY: return "resource_destroy";
   case QNIL_EVENT_RESOURCE_ALLOC: return "resource_alloc";
   case QNIL_EVENT_RESOURCE_BIND: return "resource_bind";
   case QNIL_EVENT_RESOURCE_FREE: return "resource_free";
   case QNIL_EVENT_CONTROLLER_DECISION: return "controller_decision";
   default: return "unknown";
   }
}

int quasar_native_exporter_init(struct quasar_native_exporter *e,
                                struct quasar_native_context *ctx,
                                uint64_t session_id, quasar_native_write_fn write_fn,
                                void *userdata)
{
   if (!e || !ctx || !write_fn || !session_id ||
       !atomic_load_explicit(&ctx->initialized, memory_order_acquire))
      return QUASAR_NATIVE_INVALID;
   memset(e, 0, sizeof(*e));
   e->context = ctx;
   e->session_id = session_id;
   e->write = write_fn;
   e->userdata = userdata;
   e->initialized = true;
   return QUASAR_NATIVE_OK;
}

int quasar_native_exporter_pump(struct quasar_native_exporter *e, uint32_t max_events,
                                uint32_t *exported_events)
{
   if (!e || !e->initialized || !e->context || !e->write)
      return QUASAR_NATIVE_INVALID;
   if (!max_events)
      max_events = QUASAR_NATIVE_EXPORT_DEFAULT_BATCH;
   uint32_t exported = 0;

   while (exported < max_events) {
      if (!e->pending_valid) {
         struct quasar_native_event ev;
         int rc = quasar_native_event_pop(e->context, &ev);
         if (rc == QUASAR_NATIVE_EMPTY)
            break;
         if (rc == QUASAR_NATIVE_DROPPED) {
            e->pop_contentions++;
            break;
         }
         if (rc != QUASAR_NATIVE_OK)
            return rc;
         if (e->last_event_id && ev.event_id > e->last_event_id + 1)
            e->sequence_gaps += ev.event_id - e->last_event_id - 1;
         e->last_event_id = ev.event_id;
         int n = snprintf(e->pending_line, sizeof(e->pending_line),
            "{\"protocol_version\":%u,\"session_id\":%llu,\"device_id\":%llu,"
            "\"sequence\":%llu,\"event_id\":%llu,\"timestamp_ns\":%llu,"
            "\"event_type\":\"%s\",\"resource_id\":%llu,\"allocation_id\":%llu,"
            "\"task_id\":%llu,\"status\":%u,\"source\":%u,\"value0\":%llu,"
            "\"value1\":%llu,\"dropped_events\":%llu,\"sequence_gaps\":%llu}\n",
            QUASAR_NATIVE_PROTOCOL_VERSION, (unsigned long long)e->session_id,
            (unsigned long long)ev.device_id, (unsigned long long)ev.event_id,
            (unsigned long long)ev.event_id, (unsigned long long)ev.timestamp_ns,
            event_name(ev.type), (unsigned long long)ev.resource_id,
            (unsigned long long)ev.allocation_id, (unsigned long long)ev.task_id,
            ev.status, ev.source, (unsigned long long)ev.value0,
            (unsigned long long)ev.value1,
            (unsigned long long)atomic_load_explicit(&e->context->dropped_events, memory_order_relaxed),
            (unsigned long long)e->sequence_gaps);
         if (n < 0 || (size_t)n >= sizeof(e->pending_line)) {
            e->transport_failures++;
            continue;
         }
         e->pending_size = (size_t)n;
         e->pending_valid = true;
      }

      if (e->write(e->userdata, e->pending_line, e->pending_size) != 0) {
         e->transport_failures++;
         break; /* retain the complete frame for retry after reconnect */
      }
      e->pending_valid = false;
      e->pending_size = 0;
      exported++;
   }
   if (exported_events)
      *exported_events = exported;
   return QUASAR_NATIVE_OK;
}

void quasar_native_exporter_finish(struct quasar_native_exporter *e)
{ if (e) { e->initialized = false; e->context = NULL; e->write = NULL; e->userdata = NULL; } }
