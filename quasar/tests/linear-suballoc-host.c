/* SPDX-License-Identifier: MIT */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "quasar_linear_suballoc.h"

int
main(void)
{
   uint64_t result = 0;
   for (uint64_t used = 0; used < 256; ++used)
      for (uint64_t bytes = 0; bytes < 128; bytes += 4)
         for (uint32_t align = 1; align <= 64; align *= 2)
            for (uint32_t line = 16; line <= 128; line *= 2) {
               uint64_t expected = used, gap = ((used + line - 1) & ~((uint64_t)line - 1)) - used;
               if ((bytes & (line - 1)) > gap) expected += gap;
               expected = (expected + align - 1) & ~((uint64_t)align - 1);
               assert(quasar_linear_suballoc_offset(used, 1024, bytes, align, line, &result));
               assert(result == expected);
            }
   assert(quasar_linear_suballoc_offset(UINT32_MAX, (uint64_t)UINT32_MAX + 32, 8, 8, 64, &result));
   assert(result == (uint64_t)UINT32_MAX + 1);
   assert(!quasar_linear_suballoc_offset(UINT32_MAX, UINT32_MAX, 8, 8, 64, &result));
   assert(!quasar_linear_suballoc_offset(UINT64_MAX - 1, UINT64_MAX, 4, 8, 64, &result));
   assert(!quasar_linear_suballoc_offset(UINT64_MAX - 7, UINT64_MAX, 8, 1, 1, &result));
   assert(!quasar_linear_suballoc_offset(4, 16, 1, 3, 64, &result));
   assert(quasar_linear_suballoc_offset(5, 16, 1, 4, 0, &result) && result == 8);
   assert(quasar_linear_suballoc_offset(5, 16, 1, 4, 3, &result) && result == 8);
   assert(!quasar_linear_suballoc_offset(17, 16, 0, 1, 1, &result));
   assert(quasar_linear_suballoc_growth(4096, 4096) == 8192);
   assert(quasar_linear_suballoc_growth(16384, 4096) == 16384);
   assert(quasar_linear_suballoc_growth(4096, UINT64_C(1) << 31) == 4096);
   assert(quasar_linear_suballoc_growth(4096, UINT64_MAX) == 4096);
   puts("linear_suballoc=PASS");
   return 0;
}
