/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_NATIVE_H
#define QUASAR_NATIVE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdatomic.h>
#ifdef __cplusplus
extern "C" {
#endif
#define QUASAR_NATIVE_API_VERSION 1u
#define QUASAR_NATIVE_EVENT_CAPACITY 128u
#define QUASAR_NATIVE_MODULE_ARTIFACT  (1u << 0)
#define QUASAR_NATIVE_MODULE_SCHEDULER (1u << 1)
#define QUASAR_NATIVE_MODULE_RESOURCE  (1u << 2)
#define QUASAR_NATIVE_MODULE_CONTROLLER (1u << 3)
#define QUASAR_NATIVE_CAP_CACHE_OBSERVE (1ull << 0)
#define QUASAR_NATIVE_CAP_COMPILE_ADMISSION_OBSERVE (1ull << 1)
#define QUASAR_NATIVE_CAP_RESOURCE_CORRELATION (1ull << 2)
#define QUASAR_NATIVE_CAP_ADVISORY_CONTROLLER (1ull << 3)
#define QUASAR_NATIVE_CAP_CACHE_IMPORT  (1ull << 16)
#define QUASAR_NATIVE_CAP_TASK_PRIORITY (1ull << 17)
#define QUASAR_NATIVE_CAP_RESOURCE_EVICTION (1ull << 18)

enum quasar_native_status { QUASAR_NATIVE_OK=0, QUASAR_NATIVE_DISABLED=1, QUASAR_NATIVE_DROPPED=2, QUASAR_NATIVE_INVALID=-1, QUASAR_NATIVE_INCOMPATIBLE=-2, QUASAR_NATIVE_EMPTY=3 };
enum quasar_native_event_type { QNIL_EVENT_CACHE_LOOKUP=1, QNIL_EVENT_CACHE_INSERT, QNIL_EVENT_COMPILE_BEGIN, QNIL_EVENT_COMPILE_END, QNIL_EVENT_RESOURCE_CREATE, QNIL_EVENT_RESOURCE_DESTROY, QNIL_EVENT_RESOURCE_ALLOC, QNIL_EVENT_RESOURCE_BIND, QNIL_EVENT_RESOURCE_FREE, QNIL_EVENT_CONTROLLER_DECISION };
enum quasar_native_action_class { QNIL_ACTION_OBSERVATION=0, QNIL_ACTION_RECOMMENDATION=1, QNIL_ACTION_CONFIGURATION=2, QNIL_ACTION_APPLIED=3, QNIL_ACTION_UNSUPPORTED=4 };
struct quasar_native_event { uint64_t event_id, timestamp_ns, device_id, resource_id, allocation_id, task_id, value0, value1; uint32_t type, status, source, reserved; };
struct quasar_native_config { uint32_t api_version, struct_size, enabled_modules, event_capacity; uint64_t device_id, capabilities; bool enabled; };
struct quasar_native_context { struct quasar_native_config config; atomic_flag ring_lock; struct quasar_native_event events[QUASAR_NATIVE_EVENT_CAPACITY]; uint32_t head, tail, count; atomic_uint_fast64_t next_event_id, next_task_id, dropped_events; atomic_uint active_modules; atomic_uint_fast64_t cache_hits, cache_misses, cache_inserts, compile_started, compile_finished, resource_allocs, resource_binds, resource_frees; atomic_bool initialized; };
int quasar_native_init(struct quasar_native_context *ctx, const struct quasar_native_config *config);
void quasar_native_finish(struct quasar_native_context *ctx);
uint64_t quasar_native_capabilities(const struct quasar_native_context *ctx);
int quasar_native_set_module_enabled(struct quasar_native_context *ctx, uint32_t module, bool enabled);
int quasar_native_event_pop(struct quasar_native_context *ctx, struct quasar_native_event *out);
uint64_t quasar_native_task_begin(struct quasar_native_context *ctx, uint32_t task_class, uint64_t key);
void quasar_native_task_end(struct quasar_native_context *ctx, uint64_t task_id, int status, uint64_t duration_ns);
void quasar_native_artifact_lookup(struct quasar_native_context *ctx, bool hit, uint64_t key_tag);
void quasar_native_artifact_insert(struct quasar_native_context *ctx, bool inserted, uint64_t key_tag);
void quasar_native_resource_create(struct quasar_native_context *ctx, uint64_t resource_id, uint64_t size_or_width, uint64_t height_or_usage);
void quasar_native_resource_destroy(struct quasar_native_context *ctx, uint64_t resource_id);
void quasar_native_resource_alloc(struct quasar_native_context *ctx, uint64_t resource_id, uint64_t size, uint32_t memory_type);
void quasar_native_resource_bind(struct quasar_native_context *ctx, uint64_t resource_id, uint64_t allocation_id, uint64_t offset, uint64_t range);
void quasar_native_resource_free(struct quasar_native_context *ctx, uint64_t resource_id, uint64_t size);
int quasar_native_controller_decision(struct quasar_native_context *ctx, uint32_t policy, enum quasar_native_action_class action, int status, uint64_t value);
#ifdef __cplusplus
}
#endif
#endif
