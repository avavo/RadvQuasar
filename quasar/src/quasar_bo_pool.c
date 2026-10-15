/* SPDX-License-Identifier: MIT */
#include "quasar_bo_pool.h"
#include "quasar_diagnostics.h"
#include <inttypes.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct quasar_bo_entry { struct quasar_bo_key key; void *object; };
struct quasar_bo_pool {
   atomic_flag guard;
   bool closed;
   uint64_t limit, bytes;
   unsigned capacity, count;
   struct quasar_bo_entry entries[];
};
static void lock_pool(struct quasar_bo_pool *pool) { while (atomic_flag_test_and_set_explicit(&pool->guard, memory_order_acquire)) {} }
static void unlock_pool(struct quasar_bo_pool *pool) { atomic_flag_clear_explicit(&pool->guard, memory_order_release); }

struct quasar_bo_pool *
quasar_bo_pool_create(uint64_t byte_limit, unsigned entry_limit)
{
   if (!byte_limit || !entry_limit || entry_limit > 4096)
      return NULL;
   struct quasar_bo_pool *pool = malloc(sizeof(*pool) + entry_limit * sizeof(pool->entries[0]));
   if (pool)
      *pool = (struct quasar_bo_pool){.guard = ATOMIC_FLAG_INIT, .limit = byte_limit, .capacity = entry_limit};
   return pool;
}

bool
quasar_bo_pool_put(struct quasar_bo_pool *pool, struct quasar_bo_key key, void *object)
{
   if (!pool || !object || !key.bytes)
      return false;
   lock_pool(pool);
   bool accepted = !pool->closed && pool->count < pool->capacity && key.bytes <= pool->limit - pool->bytes;
   if (accepted) {
      pool->entries[pool->count++] = (struct quasar_bo_entry){key, object};
      pool->bytes += key.bytes;
   }
   unlock_pool(pool);
   return accepted;
}

void *
quasar_bo_pool_take(struct quasar_bo_pool *pool, struct quasar_bo_key key)
{
   if (!pool)
      return NULL;
   lock_pool(pool);
   void *object = NULL;
   if (!pool->closed) {
      for (unsigned i = 0; i < pool->count; ++i) {
         struct quasar_bo_entry *entry = &pool->entries[i];
         if (entry->key.bytes != key.bytes || entry->key.alignment != key.alignment ||
             entry->key.domain != key.domain || entry->key.flags != key.flags)
            continue;
         object = entry->object;
         pool->bytes -= entry->key.bytes;
         memmove(entry, entry + 1, (pool->count - i - 1) * sizeof(*entry));
         --pool->count;
         break;
      }
   }
   unlock_pool(pool);
   return object;
}

void
quasar_bo_pool_close(struct quasar_bo_pool *pool, quasar_bo_release release, void *context)
{
   if (!pool || !release)
      return;
   lock_pool(pool);
   pool->closed = true;
   while (pool->count) {
      struct quasar_bo_entry entry = pool->entries[--pool->count];
      pool->bytes -= entry.key.bytes;
      unlock_pool(pool);
      release(entry.object, context);
      lock_pool(pool);
   }
   unlock_pool(pool);
}

void
quasar_bo_pool_destroy(struct quasar_bo_pool *pool, quasar_bo_release release, void *context)
{
   quasar_bo_pool_close(pool, release, context);
   free(pool);
}

bool
quasar_memory_guard(uint64_t local_used, uint64_t requested)
{
   if (requested < (UINT64_C(2) << 20))
      return false;
   const uint64_t limit = UINT64_C(8) << 30;
   uint64_t used = local_used;
#ifdef __ANDROID__
   FILE *file = fopen("/sys/devices/platform/16e00000.sgpu/mem_info_gtt_used", "r");
   if (file) {
      uint64_t system_used;
      if (fscanf(file, "%" SCNu64, &system_used) == 1)
         used = system_used;
      fclose(file);
   }
#endif
   return requested > limit || used > limit - requested;
}

void
quasar_memory_track(uint64_t bytes, bool created)
{
   static atomic_uint_fast64_t allocations, releases, live;
   if (created) {
      atomic_fetch_add_explicit(&allocations, 1, memory_order_relaxed);
      atomic_fetch_add_explicit(&live, bytes, memory_order_relaxed);
   } else {
      atomic_fetch_add_explicit(&releases, 1, memory_order_relaxed);
      atomic_fetch_sub_explicit(&live, bytes, memory_order_relaxed);
   }
   uint64_t events = atomic_load_explicit(&allocations, memory_order_relaxed) + atomic_load_explicit(&releases, memory_order_relaxed);
   if (events % 256 == 1)
      QUASAR_TRACE("memory allocations=%" PRIuFAST64 " releases=%" PRIuFAST64 " live=%" PRIuFAST64,
                   atomic_load_explicit(&allocations, memory_order_relaxed),
                   atomic_load_explicit(&releases, memory_order_relaxed),
                   atomic_load_explicit(&live, memory_order_relaxed));
}
