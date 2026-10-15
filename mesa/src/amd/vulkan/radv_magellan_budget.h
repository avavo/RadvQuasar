#ifndef RADV_MAGELLAN_BUDGET_H
#define RADV_MAGELLAN_BUDGET_H
#include <stdint.h>

static inline void
radv_magellan_budget(uint64_t available, uint64_t reserve, uint32_t count,
                     const uint64_t *sizes, const uint64_t *usage,
                     uint64_t *budget)
{
   uint64_t caps[16], remaining = available > reserve ? available - reserve : 0;
   if (count > 16) return;
   for (uint32_t i = 0; i < count; i++) {
      uint64_t floor = usage[i] < sizes[i] ? usage[i] : sizes[i];
      uint64_t ceiling = budget[i] < sizes[i] ? budget[i] : sizes[i];
      caps[i] = ceiling > floor ? ceiling - floor : 0;
      budget[i] = floor;
   }
   while (remaining) {
      uint32_t active = 0;
      for (uint32_t i = 0; i < count; i++) active += caps[i] != 0;
      if (!active) break;
      uint64_t share = remaining / active;
      if (!share) share = 1;
      for (uint32_t i = 0; i < count && remaining; i++) {
         uint64_t grant = caps[i] < share ? caps[i] : share;
         if (grant > remaining) grant = remaining;
         budget[i] += grant;
         caps[i] -= grant;
         remaining -= grant;
      }
   }
}
#endif
