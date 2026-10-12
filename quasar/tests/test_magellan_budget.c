#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "radv_magellan_budget.h"

static uint64_t state = 0x872627853ab2651ull;
static uint64_t next(void) { state ^= state << 13; state ^= state >> 7; state ^= state << 17; return state; }
int main(void) {
   for (unsigned round = 0; round < 10000; round++) {
      unsigned count = next() % 16 + 1;
      uint64_t sizes[16], usage[16], budgets[16], old[16];
      uint64_t available = next() % (16ull << 30), reserve = next() % (2ull << 30);
      for (unsigned i = 0; i < count; i++) {
         sizes[i] = next() % (16ull << 30);
         usage[i] = next() % (sizes[i] + 1);
         old[i] = budgets[i] = next() % (sizes[i] + 1);
      }
      radv_magellan_budget(available, reserve, count, sizes, usage, budgets);
      __uint128_t additional = 0;
      for (unsigned i = 0; i < count; i++) {
         assert(budgets[i] >= usage[i] && budgets[i] <= sizes[i]);
         assert(budgets[i] <= (old[i] > usage[i] ? old[i] : usage[i]));
         additional += budgets[i] - usage[i];
      }
      assert(additional <= (available > reserve ? available - reserve : 0));
   }
   uint64_t sizes[3] = {6ull << 30, 6ull << 30, 64ull << 20};
   uint64_t usage[3] = {1ull << 30, 2ull << 30, 0};
   uint64_t budget[3] = {6ull << 30, 6ull << 30, 64ull << 20};
   radv_magellan_budget(2ull << 30, 1ull << 30, 3, sizes, usage, budget);
   uint64_t sum = 0;
   for (unsigned i = 0; i < 3; i++) sum += budget[i] - usage[i];
   assert(sum == 1ull << 30);
   radv_magellan_budget(0, 1ull << 30, 3, sizes, usage, budget);
   for (unsigned i = 0; i < 3; i++) assert(budget[i] == usage[i]);
   puts("PASS: 10000 budget states, shared-pool exhaustion, zero available memory, allocation floors");
}
