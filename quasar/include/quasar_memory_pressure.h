/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_MEMORY_PRESSURE_H
#define QUASAR_MEMORY_PRESSURE_H
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

struct quasar_memory_snapshot {
   uint64_t total, available, cma_total, cma_free, gtt_used;
   bool available_valid, gtt_valid;
};

/* Conservative reported heap preset for the 8 GiB TITAN test device.
 * This is a reporting policy, independent of allocation limits. */
static inline int
quasar_530_heap_preset_mb(uint64_t total)
{
   return total && total <= (UINT64_C(9) << 30) ? 2048 : 0;
}

static inline uint64_t
quasar_memory_reserve(uint64_t total)
{
   return total && total <= (UINT64_C(9) << 30) ? UINT64_C(1) << 30 : UINT64_C(512) << 20;
}

static inline uint64_t
quasar_memory_reserve_option(uint64_t total, const char *text)
{
   if (text && *text) {
      char *tail;
      unsigned long megabytes = strtoul(text, &tail, 10);
      if (tail != text && !*tail && megabytes <= 2048)
         return (uint64_t)megabytes << 20;
   }
   return quasar_memory_reserve(total);
}

static inline void
quasar_memory_distribute_budget(uint64_t available, uint64_t reserve, uint32_t count,
                                const uint64_t *sizes, const uint64_t *usage, uint64_t *budget)
{
   uint64_t capacity[16];
   if (count > 16) return;
   for (unsigned i = 0; i < count; ++i) {
      const uint64_t used = usage[i] < sizes[i] ? usage[i] : sizes[i];
      const uint64_t cap = budget[i] < sizes[i] ? budget[i] : sizes[i];
      capacity[i] = cap > used ? cap - used : 0;
      budget[i] = used;
   }
   uint64_t left = available > reserve ? available - reserve : 0;
   while (left) {
      unsigned active = 0;
      for (unsigned i = 0; i < count; ++i) active += capacity[i] != 0;
      if (!active) return;
      const uint64_t slice = left / active ? left / active : 1;
      for (unsigned i = 0; i < count && left; ++i) {
         uint64_t amount = capacity[i] < slice ? capacity[i] : slice;
         if (amount > left) amount = left;
         budget[i] += amount;
         capacity[i] -= amount;
         left -= amount;
      }
   }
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

/* Cached command BOs count toward the allocation guard. Give their memory
 * back before rejecting a new allocation, then recheck the live counters. */
static inline bool
quasar_memory_trim_before_reject(struct quasar_memory_snapshot memory, uint64_t used,
                                 uint64_t requested, uint64_t cached)
{
   return cached && quasar_memory_reject(memory, used, requested);
}

static inline bool
quasar_memory_release_upload(struct quasar_memory_snapshot memory, uint64_t bytes, bool release_resources)
{
   return release_resources || (bytes > (UINT64_C(1) << 20) &&
          (quasar_memory_under_pressure(memory) || (memory.total && memory.total <= (UINT64_C(9) << 30))));
}

/* Reset is a safe point to discard command-buffer upload/scratch BOs. Limit
 * retained capacity even on larger phones, where MemTotal does not reflect a
 * Wine container's memory budget. Small BOs can still be reused. */
static inline bool
quasar_memory_release_suballoc(struct quasar_memory_snapshot memory, uint64_t bytes,
                               bool release_resources, bool xclipse_940)
{
   if (release_resources)
      return true;
   if (!xclipse_940)
      return false;
   return bytes > (UINT64_C(256) << 10) ||
          (bytes > (UINT64_C(64) << 10) && quasar_memory_under_pressure(memory));
}

struct quasar_memory_snapshot quasar_memory_snapshot(void);
bool quasar_memory_parse_snapshot(const char *text, struct quasar_memory_snapshot *memory);
#endif
