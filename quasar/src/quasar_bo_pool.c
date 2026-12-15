/* SPDX-License-Identifier: MIT */
#include "quasar_bo_pool.h"
#include "quasar_diagnostics.h"
#include "quasar_memory_pressure.h"
#include <inttypes.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef __ANDROID__
#include <fcntl.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>
#endif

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
   bool accepted = !pool->closed && pool->count < pool->capacity && pool->bytes <= pool->limit &&
                   key.bytes <= pool->limit - pool->bytes;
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
quasar_bo_pool_trim(struct quasar_bo_pool *pool, uint64_t byte_limit, quasar_bo_release release, void *context)
{
   if (!pool || !release) return;
   lock_pool(pool);
   pool->limit = byte_limit;
   while (pool->count && pool->bytes > byte_limit) {
      struct quasar_bo_entry entry = pool->entries[--pool->count];
      pool->bytes -= entry.key.bytes;
      unlock_pool(pool);
      release(entry.object, context);
      lock_pool(pool);
   }
   unlock_pool(pool);
}

uint64_t
quasar_bo_pool_bytes(struct quasar_bo_pool *pool)
{
   if (!pool) return 0;
   lock_pool(pool);
   uint64_t bytes = pool->bytes;
   unlock_pool(pool);
   return bytes;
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
quasar_memory_parse_snapshot(const char *text, struct quasar_memory_snapshot *memory)
{
   if (!text || !memory) return false;
   struct quasar_memory_snapshot result = {0};
   const struct { const char *field; uint64_t *value; bool *valid; } fields[] = {
      {"MemTotal:", &result.total, NULL}, {"MemAvailable:", &result.available, &result.available_valid},
      {"CmaTotal:", &result.cma_total, NULL}, {"CmaFree:", &result.cma_free, NULL},
   };
   for (const char *line = text; *line;) {
      const char *next = strchr(line, '\n');
      if (!next) next = line + strlen(line);
      for (unsigned i = 0; i < sizeof(fields) / sizeof(fields[0]); ++i) {
         size_t length = strlen(fields[i].field);
         if ((size_t)(next - line) < length || strncmp(line, fields[i].field, length)) continue;
         const char *number = line + length;
         while (number < next && (*number == ' ' || *number == '\t')) ++number;
         if (number == next || *number < '0' || *number > '9') continue;
         uint64_t kb = 0;
         bool valid = true;
         while (number < next && *number >= '0' && *number <= '9') {
            unsigned digit = (unsigned)(*number++ - '0');
            if (kb > (UINT64_MAX / 1024 - digit) / 10) valid = false;
            if (valid) kb = kb * 10 + digit;
         }
         while (number < next && (*number == ' ' || *number == '\t')) ++number;
         valid = valid && next - number >= 2 && number[0] == 'k' && number[1] == 'B';
         if (!valid) continue;
         *fields[i].value = kb * 1024;
         if (fields[i].valid) *fields[i].valid = true;
      }
      line = *next ? next + 1 : next;
   }
   *memory = result;
   return result.total || result.available_valid;
}

struct quasar_memory_snapshot
quasar_memory_snapshot(void)
{
   struct quasar_memory_snapshot memory = {0};
#ifdef __ANDROID__
   static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
   static uint64_t cached_at;
   static struct quasar_memory_snapshot cached;
   struct timespec time;
   if (clock_gettime(CLOCK_MONOTONIC, &time)) return memory;
   uint64_t now = (uint64_t)time.tv_sec * UINT64_C(1000000000) + time.tv_nsec;
   pthread_mutex_lock(&mutex);
   if (!cached_at || now < cached_at || now - cached_at >= UINT64_C(250000000)) {
      int fd = open("/proc/meminfo", O_RDONLY | O_CLOEXEC);
      if (fd >= 0) {
         char text[8192];
         ssize_t n = read(fd, text, sizeof(text) - 1);
         close(fd);
         if (n > 0) { text[n] = 0; quasar_memory_parse_snapshot(text, &memory); }
      }
      fd = open("/sys/devices/platform/16e00000.sgpu/mem_info_gtt_used", O_RDONLY | O_CLOEXEC);
      if (fd >= 0) {
         char text[64];
         ssize_t n = read(fd, text, sizeof(text) - 1);
         close(fd);
         if (n > 0) {
            text[n] = 0;
            char *end;
            memory.gtt_used = strtoull(text, &end, 10);
            memory.gtt_valid = end != text;
         }
      }
      cached = memory;
      cached_at = now;
   }
   memory = cached;
   pthread_mutex_unlock(&mutex);
#endif
   return memory;
}

bool
quasar_memory_guard(uint64_t local_used, uint64_t requested)
{
   if (requested < (UINT64_C(2) << 20)) return false;
   struct quasar_memory_snapshot memory = quasar_memory_snapshot();
   bool rejected = quasar_memory_reject(memory, local_used, requested);
   if (rejected) {
      /* Record the first failures and powers of two to keep crash logs bounded. */
      static atomic_uint_fast64_t failures;
      uint64_t count = atomic_fetch_add_explicit(&failures, 1, memory_order_relaxed) + 1;
      if (count <= 4 || !(count & (count - 1)))
         fprintf(stderr, "quasar: memory allocation rejected #%" PRIu64
                 " requested=%" PRIu64 " local_gtt=%" PRIu64 " global_gtt=%" PRIu64
                 " gtt_valid=%d available=%" PRIu64 " available_valid=%d total=%" PRIu64 "\n",
                 count, requested, local_used, memory.gtt_used, memory.gtt_valid,
                 memory.available, memory.available_valid, memory.total);
   }
   return rejected;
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
