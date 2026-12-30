/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L
#include "quasar_native.h"
#include <string.h>
#include <time.h>
static atomic_uint_fast64_t qnil_next_device_id = ATOMIC_VAR_INIT(1);
static uint64_t qnil_now_ns(void) { struct timespec ts; return clock_gettime(CLOCK_MONOTONIC, &ts) == 0 ? (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec : 0; }
static bool qnil_enabled(const struct quasar_native_context *ctx, uint32_t module)
{
   return ctx && atomic_load_explicit(&ctx->initialized, memory_order_acquire) &&
          ctx->config.enabled && (atomic_load_explicit(&ctx->active_modules, memory_order_relaxed) & module) != 0;
}
static uint64_t qnil_emit(struct quasar_native_context *ctx, struct quasar_native_event ev)
{
   if (!ctx || !atomic_load_explicit(&ctx->initialized, memory_order_acquire) || !ctx->config.enabled)
      return QUASAR_NATIVE_DISABLED;
   if (atomic_flag_test_and_set_explicit(&ctx->ring_lock, memory_order_acquire)) {
      atomic_fetch_add_explicit(&ctx->dropped_events, 1, memory_order_relaxed);
      return QUASAR_NATIVE_DROPPED;
   }
   if (ctx->count == ctx->config.event_capacity) {
      atomic_flag_clear_explicit(&ctx->ring_lock, memory_order_release);
      atomic_fetch_add_explicit(&ctx->dropped_events, 1, memory_order_relaxed);
      return QUASAR_NATIVE_DROPPED;
   }
   ev.timestamp_ns = qnil_now_ns();
   ev.event_id = atomic_fetch_add_explicit(&ctx->next_event_id, 1, memory_order_relaxed) + 1;
   ev.device_id = ctx->config.device_id;
   ctx->events[ctx->tail] = ev;
   ctx->tail = (ctx->tail + 1u) % ctx->config.event_capacity;
   ctx->count++;
   atomic_flag_clear_explicit(&ctx->ring_lock, memory_order_release);
   return ev.event_id;
}
int quasar_native_init(struct quasar_native_context *ctx, const struct quasar_native_config *config)
{
   if (!ctx || !config || config->api_version != QUASAR_NATIVE_API_VERSION || config->struct_size < sizeof(*config))
      return QUASAR_NATIVE_INVALID;
   memset(ctx, 0, sizeof(*ctx));
   ctx->config = *config;
   if (!ctx->config.device_id)
      ctx->config.device_id = atomic_fetch_add_explicit(&qnil_next_device_id, 1, memory_order_relaxed);
   if (ctx->config.event_capacity == 0 || ctx->config.event_capacity > QUASAR_NATIVE_EVENT_CAPACITY)
      ctx->config.event_capacity = QUASAR_NATIVE_EVENT_CAPACITY;
   atomic_flag_clear(&ctx->ring_lock);
   atomic_init(&ctx->next_event_id, 0); atomic_init(&ctx->next_task_id, 0);
   atomic_init(&ctx->dropped_events, 0); atomic_init(&ctx->cache_hits, 0);
   atomic_init(&ctx->cache_misses, 0); atomic_init(&ctx->cache_inserts, 0);
   atomic_init(&ctx->compile_started, 0); atomic_init(&ctx->compile_finished, 0);
   atomic_init(&ctx->resource_allocs, 0); atomic_init(&ctx->resource_binds, 0);
   atomic_init(&ctx->resource_frees, 0); atomic_init(&ctx->active_modules, ctx->config.enabled_modules); atomic_init(&ctx->initialized, true);
   return QUASAR_NATIVE_OK;
}
void quasar_native_finish(struct quasar_native_context *ctx)
{ if (ctx) atomic_store_explicit(&ctx->initialized, false, memory_order_release); }
uint64_t quasar_native_capabilities(const struct quasar_native_context *ctx)
{ return ctx && atomic_load_explicit(&ctx->initialized, memory_order_acquire) ? ctx->config.capabilities : 0; }
int quasar_native_set_module_enabled(struct quasar_native_context *ctx, uint32_t module, bool enabled)
{
   const uint32_t valid = QUASAR_NATIVE_MODULE_ARTIFACT | QUASAR_NATIVE_MODULE_SCHEDULER |
                          QUASAR_NATIVE_MODULE_RESOURCE | QUASAR_NATIVE_MODULE_CONTROLLER;
   if (!ctx || !atomic_load_explicit(&ctx->initialized, memory_order_acquire) ||
       !module || (module & (module - 1u)) || (module & ~valid))
      return QUASAR_NATIVE_INVALID;
   if (!ctx->config.enabled)
      return QUASAR_NATIVE_DISABLED;
   if (enabled)
      atomic_fetch_or_explicit(&ctx->active_modules, module, memory_order_release);
   else
      atomic_fetch_and_explicit(&ctx->active_modules, ~module, memory_order_release);
   return QUASAR_NATIVE_OK;
}
int quasar_native_event_pop(struct quasar_native_context *ctx, struct quasar_native_event *out)
{
   if (!ctx || !out || !atomic_load_explicit(&ctx->initialized, memory_order_acquire)) return QUASAR_NATIVE_INVALID;
   if (atomic_flag_test_and_set_explicit(&ctx->ring_lock, memory_order_acquire)) return QUASAR_NATIVE_DROPPED;
   if (!ctx->count) { atomic_flag_clear_explicit(&ctx->ring_lock, memory_order_release); return QUASAR_NATIVE_EMPTY; }
   *out = ctx->events[ctx->head]; ctx->head = (ctx->head + 1u) % ctx->config.event_capacity; ctx->count--;
   atomic_flag_clear_explicit(&ctx->ring_lock, memory_order_release); return QUASAR_NATIVE_OK;
}
uint64_t quasar_native_task_begin(struct quasar_native_context *ctx, uint32_t task_class, uint64_t key)
{
   if (!qnil_enabled(ctx, QUASAR_NATIVE_MODULE_SCHEDULER)) return 0;
   uint64_t id = atomic_fetch_add_explicit(&ctx->next_task_id, 1, memory_order_relaxed) + 1;
   struct quasar_native_event e = {.type=QNIL_EVENT_COMPILE_BEGIN,.source=task_class,.task_id=id,.value0=key};
   atomic_fetch_add_explicit(&ctx->compile_started, 1, memory_order_relaxed); qnil_emit(ctx,e); return id;
}
void quasar_native_task_end(struct quasar_native_context *ctx, uint64_t task_id, int status, uint64_t duration_ns)
{ if (!qnil_enabled(ctx, QUASAR_NATIVE_MODULE_SCHEDULER) || !task_id) return; struct quasar_native_event e={.type=QNIL_EVENT_COMPILE_END,.task_id=task_id,.status=(uint32_t)status,.value0=duration_ns}; atomic_fetch_add_explicit(&ctx->compile_finished,1,memory_order_relaxed); qnil_emit(ctx,e); }
void quasar_native_artifact_lookup(struct quasar_native_context *ctx, bool hit, uint64_t key_tag)
{ if (!qnil_enabled(ctx, QUASAR_NATIVE_MODULE_ARTIFACT)) return; struct quasar_native_event e={.type=QNIL_EVENT_CACHE_LOOKUP,.status=hit,.value0=key_tag}; atomic_fetch_add_explicit(hit?&ctx->cache_hits:&ctx->cache_misses,1,memory_order_relaxed); qnil_emit(ctx,e); }
void quasar_native_artifact_insert(struct quasar_native_context *ctx, bool inserted, uint64_t key_tag)
{ if (!qnil_enabled(ctx, QUASAR_NATIVE_MODULE_ARTIFACT)) return; struct quasar_native_event e={.type=QNIL_EVENT_CACHE_INSERT,.status=inserted,.value0=key_tag}; if(inserted) atomic_fetch_add_explicit(&ctx->cache_inserts,1,memory_order_relaxed); qnil_emit(ctx,e); }
void quasar_native_resource_create(struct quasar_native_context *ctx,uint64_t id,uint64_t size_or_width,uint64_t height_or_usage)
{ if(!qnil_enabled(ctx, QUASAR_NATIVE_MODULE_RESOURCE)) return; struct quasar_native_event e={.type=QNIL_EVENT_RESOURCE_CREATE,.resource_id=id,.value0=size_or_width,.value1=height_or_usage}; qnil_emit(ctx,e); }
void quasar_native_resource_destroy(struct quasar_native_context *ctx,uint64_t id)
{ if(!qnil_enabled(ctx, QUASAR_NATIVE_MODULE_RESOURCE)) return; struct quasar_native_event e={.type=QNIL_EVENT_RESOURCE_DESTROY,.resource_id=id}; qnil_emit(ctx,e); }
void quasar_native_resource_alloc(struct quasar_native_context *ctx,uint64_t id,uint64_t size,uint32_t type)
{ if(!qnil_enabled(ctx, QUASAR_NATIVE_MODULE_RESOURCE)) return; struct quasar_native_event e={.type=QNIL_EVENT_RESOURCE_ALLOC,.resource_id=id,.value0=size,.value1=type}; atomic_fetch_add_explicit(&ctx->resource_allocs,1,memory_order_relaxed); qnil_emit(ctx,e); }
void quasar_native_resource_bind(struct quasar_native_context *ctx,uint64_t id,uint64_t alloc,uint64_t off,uint64_t range)
{ if(!qnil_enabled(ctx, QUASAR_NATIVE_MODULE_RESOURCE)) return; struct quasar_native_event e={.type=QNIL_EVENT_RESOURCE_BIND,.resource_id=id,.allocation_id=alloc,.value0=off,.value1=range}; atomic_fetch_add_explicit(&ctx->resource_binds,1,memory_order_relaxed); qnil_emit(ctx,e); }
void quasar_native_resource_free(struct quasar_native_context *ctx,uint64_t id,uint64_t size)
{ if(!qnil_enabled(ctx, QUASAR_NATIVE_MODULE_RESOURCE)) return; struct quasar_native_event e={.type=QNIL_EVENT_RESOURCE_FREE,.resource_id=id,.value0=size}; atomic_fetch_add_explicit(&ctx->resource_frees,1,memory_order_relaxed); qnil_emit(ctx,e); }
int quasar_native_controller_decision(struct quasar_native_context *ctx,uint32_t policy,enum quasar_native_action_class action,int status,uint64_t value)
{ if(!qnil_enabled(ctx, QUASAR_NATIVE_MODULE_CONTROLLER)) return QUASAR_NATIVE_DISABLED; struct quasar_native_event e={.type=QNIL_EVENT_CONTROLLER_DECISION,.source=policy,.status=(uint32_t)status,.value0=value,.value1=action}; qnil_emit(ctx,e); return action==QNIL_ACTION_UNSUPPORTED?QUASAR_NATIVE_INCOMPATIBLE:QUASAR_NATIVE_OK; }
