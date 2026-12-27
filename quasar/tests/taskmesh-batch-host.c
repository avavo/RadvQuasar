/* SPDX-License-Identifier: MIT */
#include "quasar_taskmesh_batch.h"
#include <stdio.h>

int
main(void)
{
   unsigned cases = 0;
   for (uint32_t cap = 1; cap <= 32768; cap *= 2) {
      const uint32_t totals[] = {0, 1, cap - 1, cap, cap + 1, 3 * cap + 7, QUASAR_TASK_MAX_GROUPS};
      for (unsigned t = 0; t < sizeof(totals) / sizeof(totals[0]); ++t) {
         uint32_t sum = 0, total = totals[t];
         for (uint32_t b = 0; b < quasar_task_batch_count(total, cap); ++b) {
            uint32_t n = quasar_task_batch_size(total, b * cap, cap);
            if (!n || n > cap) return 1;
            sum += n;
         }
         if (sum != total || quasar_task_batch_size(total, quasar_task_batch_count(total, cap) * cap, cap))
            return 1;
         ++cases;
      }
   }
   printf("taskmesh_batch_host=PASS cases=%u\n", cases);
   return 0;
}
