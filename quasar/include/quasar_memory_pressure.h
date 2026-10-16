/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_MEMORY_PRESSURE_H
#define QUASAR_MEMORY_PRESSURE_H
#include <stdbool.h>
#include <stdint.h>

struct quasar_memory_snapshot {
   uint64_t total, available, cma_total, cma_free, gtt_used;
   bool available_valid, gtt_valid;
};

static inline uint64_t
quasar_memory_reserve(uint64_t total)
{
   return total && total <= (UINT64_C(9) << 30) ? UINT64_C(1) << 30 : UINT64_C(512) << 20;
}

static inline uint64_t
quasar_memory_allocation_limit(uint64_t total)
{
   const uint64_t maximum = UINT64_C(8) << 30;
   uint64_t reserve = quasar_memory_reserve(total);
   return !total ? maximum : total <= reserve ? 0 : total - reserve < maximum ? total - reserve : maximum;
}

static inline bool
quasar_memory_under_pressure(struct quasar_memory_snapshot memory)
{
   return memory.available_valid && memory.available <= quasar_memory_reserve(memory.total) + (UINT64_C(256) << 20);
}

static inline uint64_t
quasar_memory_cache_limit(struct quasar_memory_snapshot memory)
{
   if (quasar_memory_under_pressure(memory)) return 0;
   return memory.total && memory.total <= (UINT64_C(9) << 30) ? UINT64_C(8) << 20 : UINT64_C(64) << 20;
}

static inline bool
quasar_memory_reject(struct quasar_memory_snapshot memory, uint64_t used, uint64_t requested)
{
   if (requested < (UINT64_C(2) << 20)) return false;
   uint64_t limit = quasar_memory_allocation_limit(memory.total);
   return requested > limit || used > limit - requested ||
          (memory.gtt_valid && (requested > (UINT64_C(8) << 30) || memory.gtt_used > (UINT64_C(8) << 30) - requested));
}

static inline bool
quasar_memory_release_upload(struct quasar_memory_snapshot memory, uint64_t bytes, bool release_resources)
{
   return release_resources || (bytes > (UINT64_C(1) << 20) &&
          (quasar_memory_under_pressure(memory) || (memory.total && memory.total <= (UINT64_C(9) << 30))));
}

struct quasar_memory_snapshot quasar_memory_snapshot(void);
bool quasar_memory_parse_snapshot(const char *text, struct quasar_memory_snapshot *memory);
#endif
