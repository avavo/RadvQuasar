/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_BO_POOL_H
#define QUASAR_BO_POOL_H
#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
struct quasar_bo_pool;
struct quasar_bo_key {
   uint64_t bytes;
   uint32_t alignment, flags, domain;
};

static inline bool
quasar_bo_cache_eligible(uint32_t flags, uint32_t required, uint32_t forbidden,
                          bool imported, bool virtual_bo, bool sparse, uint64_t replay_address)
{
   const bool owned = !(imported || virtual_bo || sparse || replay_address);
   return owned && (flags & (required | forbidden)) == required;
}

static inline bool
quasar_bo_cache_fits(uint64_t bytes, uint64_t cached, uint64_t limit)
{
   return limit && cached <= limit && bytes <= limit - cached;
}
typedef void (*quasar_bo_release)(void *object, void *context);
struct quasar_bo_pool *quasar_bo_pool_create(uint64_t byte_limit, unsigned entry_limit);
bool quasar_bo_pool_put(struct quasar_bo_pool *pool, struct quasar_bo_key key, void *object);
void *quasar_bo_pool_take(struct quasar_bo_pool *pool, struct quasar_bo_key key);
void quasar_bo_pool_trim(struct quasar_bo_pool *pool, uint64_t byte_limit, quasar_bo_release release, void *context);
uint64_t quasar_bo_pool_bytes(struct quasar_bo_pool *pool);
void quasar_bo_pool_close(struct quasar_bo_pool *pool, quasar_bo_release release, void *context);
void quasar_bo_pool_destroy(struct quasar_bo_pool *pool, quasar_bo_release release, void *context);
bool quasar_memory_guard(uint64_t local_used, uint64_t requested);
void quasar_memory_track(uint64_t bytes, bool created);
#ifdef __cplusplus
}
#endif
#endif
