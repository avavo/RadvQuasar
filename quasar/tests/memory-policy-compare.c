/* SPDX-License-Identifier: MIT */
/* Deterministic policy comparison. These are synthetic inputs, not GPU measurements. */
#include <assert.h>
#include <inttypes.h>
#include <stdio.h>
#include "quasar_memory_pressure.h"
#include "quasar_linear_suballoc.h"

#define MIB (UINT64_C(1) << 20)
#define GIB (UINT64_C(1) << 30)

static uint64_t
single_heap_budget(uint64_t available, uint64_t reserve, uint64_t size, uint64_t used)
{
   uint64_t budget = size;
   quasar_memory_distribute_budget(available, reserve, 1, &size, &used, &budget);
   return budget;
}

int
main(void)
{
   const uint64_t totals[] = {6 * GIB, 8 * GIB, 12 * GIB};
   const uint64_t available[] = {3 * GIB, 4 * GIB, 6 * GIB};
   const uint64_t expected_limit[] = {5 * GIB, 7 * GIB, 8 * GIB};
   const uint64_t expected_budget[] = {4 * GIB, 5 * GIB, 15 * GIB / 2};
   puts("total_GiB,available_GiB,used_GiB,BO_guard_GiB,dynamic_budget_GiB,fixed_2GiB_heap_budget_GiB");
   for (unsigned i = 0; i < 3; ++i) {
      struct quasar_memory_snapshot memory = {
         .total = totals[i], .available = available[i], .available_valid = true,
      };
      uint64_t reserve = quasar_memory_reserve(memory.total);
      uint64_t limit = quasar_memory_allocation_limit(memory.total);
      uint64_t budget = single_heap_budget(memory.available, reserve, 8 * GIB, 2 * GIB);
      uint64_t fixed = single_heap_budget(memory.available, reserve, 2 * GIB, 2 * GIB);
      assert(limit == expected_limit[i] && budget == expected_budget[i] && fixed == 2 * GIB);
      assert(!quasar_memory_reject(memory, limit - 2 * MIB, 2 * MIB));
      assert(quasar_memory_reject(memory, limit - 2 * MIB + 1, 2 * MIB));
      assert(!quasar_memory_reject(memory, UINT64_MAX, 2 * MIB - 1));
      printf("%" PRIu64 ",%.1f,2,%.1f,%.1f,%.1f\n", totals[i] / GIB,
             (double)available[i] / GIB, (double)limit / GIB, (double)budget / GIB, (double)fixed / GIB);
   }
   struct quasar_memory_snapshot pressure = {.total = 8 * GIB, .available = GIB + 256 * MIB,
                                             .available_valid = true};
   assert(quasar_memory_cache_limit(pressure) == 0);
   assert(quasar_memory_release_suballoc(pressure, 128 * 1024, false, true));
   assert(!quasar_memory_release_suballoc(pressure, 64 * 1024, false, true));
   assert(!quasar_memory_release_suballoc(pressure, 512 * 1024, false, false));
   pressure.available = 4 * GIB;
   assert(quasar_memory_cache_limit(pressure) == 8 * MIB);
   assert(quasar_memory_release_suballoc(pressure, 512 * 1024, false, true));
   assert(!quasar_memory_release_upload(pressure, 512 * 1024, false));
   assert(quasar_linear_suballoc_growth(16 * 1024, 64 * 1024) == 128 * 1024);
   assert(quasar_linear_suballoc_growth(16 * 1024, UINT64_C(1) << 31) == 16 * 1024);
   puts("PASS synthetic memory policy boundaries");
   return 0;
}
