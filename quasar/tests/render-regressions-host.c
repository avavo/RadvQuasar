/* SPDX-License-Identifier: MIT */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include "quasar_gpu_policy.h"
#include "quasar_push_constants.h"

static void
test_inline_fragment_constants(void)
{
   uint8_t values[256] = {0}, emitted[256] = {0};
   uint32_t dirty = 0, clean = 2;
   const uint64_t mask = (UINT64_C(1) << 5) | (UINT64_C(1) << 63);
   const uint8_t rotation[] = {1, 2, 3, 4};
   const uint8_t same[] = {0, 0, 0, 0};
   const uint8_t changed[] = {0, 7, 0};

   /* Updating vertex-only bytes keeps an already emitted fragment stage clean. */
   quasar_push_constants_update_inline(values, 0, sizeof(rotation), rotation, 3,
                                       &dirty, &clean, 2, mask);
   assert(dirty == 1 && clean == 2);
   quasar_push_constants_update_inline(values, 20, sizeof(same), same, 3,
                                       &dirty, &clean, 2, mask);
   assert(dirty == 1 && clean == 2);
   /* Partial updates intersecting a used dword must invalidate it. */
   quasar_push_constants_update_inline(values, 19, sizeof(changed), changed, 3,
                                       &dirty, &clean, 2, mask);
   assert(dirty == 3 && clean == 0);
   dirty = 0; clean = 2;
   quasar_push_constants_update_inline(values, 253, 1, changed + 1, 3,
                                       &dirty, &clean, 2, mask);
   assert(dirty == 3 && clean == 0);
   /* An upload-pointer shader or an unknown binding uses the conservative path. */
   dirty = 0; clean = 2;
   quasar_push_constants_update_inline(values, 0, sizeof(rotation), same, 3,
                                       &dirty, &clean, 0, 0);
   assert(dirty == 3 && clean == 0);

   /* Check that retained inline registers always match their referenced bytes. */
   uint32_t random = 17;
   dirty = 2; clean = 0;
   for (unsigned i = 0; i < 10000; i++) {
      uint8_t data[12];
      random = random * 1664525u + 1013904223u;
      unsigned offset = random % (sizeof(values) - sizeof(data) + 1);
      for (unsigned j = 0; j < sizeof(data); j++) {
         random = random * 1664525u + 1013904223u;
         data[j] = random >> 24;
      }
      quasar_push_constants_update_inline(values, offset, sizeof(data), data, 3,
                                          &dirty, &clean, 2, mask);
      if (dirty & 2) {
         memcpy(emitted, values, sizeof(values));
         dirty &= ~2u;
         clean |= 2;
      }
      assert(!(clean & 2) || (!memcmp(values + 20, emitted + 20, 4) &&
                              !memcmp(values + 252, emitted + 252, 4)));
   }
}

int main(void)
{
   test_inline_fragment_constants();
   assert(quasar_gpu_cpdma_metadata(true, -1));
   assert(quasar_gpu_cpdma_metadata(true, 1));
   assert(!quasar_gpu_cpdma_metadata(true, 0));
   assert(!quasar_gpu_cpdma_metadata(false, 1));
   assert(quasar_gpu_xclipse_dcc_safe(true, 1));
   assert(!quasar_gpu_xclipse_dcc_safe(true, 2));
   assert(!quasar_gpu_xclipse_dcc_safe(true, 4));
   assert(quasar_gpu_xclipse_dcc_safe(false, 4));
   assert(quasar_gpu_exact_small_mips(true, true, 2, 256, 256));
   assert(quasar_gpu_exact_small_mips(true, true, 8, 32, 128));
   assert(!quasar_gpu_exact_small_mips(true, true, 2, 257, 256));
   assert(!quasar_gpu_exact_small_mips(true, true, 2, 256, 257));
   assert(!quasar_gpu_exact_small_mips(true, true, 1, 256, 256));
   assert(!quasar_gpu_exact_small_mips(false, true, 2, 256, 256));
   assert(!quasar_gpu_exact_small_mips(true, false, 2, 256, 256));
   assert(!quasar_gpu_exact_small_mips(true, true, 2, 0, 256));

   assert(quasar_gpu_unroll_cost(true, false, false, false, -1) == 64);
   assert(quasar_gpu_unroll_cost(false, true, false, true, -1) == 32);
   assert(quasar_gpu_unroll_cost(false, false, true, true, -1) == 32);
   assert(quasar_gpu_unroll_cost(false, true, false, false, -1) == 0);
   assert(quasar_gpu_unroll_cost(false, false, true, true, 0) == 0);
   assert(quasar_gpu_unroll_cost(false, false, false, true, 16) == 16);

   uint8_t values[16] = {0};
   uint32_t dirty = 0, clean = 0;
   const uint32_t first[] = {1, 2, 3}, same[] = {2, 3}, changed[] = {9, 3};
   quasar_push_constants_update(values, 0, sizeof(first), first, 3, &dirty, &clean);
   assert(dirty == 3 && clean == 0 && !memcmp(values, first, sizeof(first)));
   clean |= dirty; dirty = 0;
   quasar_push_constants_update(values, 4, sizeof(same), same, 1, &dirty, &clean);
   assert(dirty == 0 && clean == 3);
   quasar_push_constants_update(values, 4, sizeof(same), same, 4, &dirty, &clean);
   assert(dirty == 4 && clean == 3);
   quasar_push_constants_update(values, 4, sizeof(changed), changed, 2, &dirty, &clean);
   assert(dirty == 6 && clean == 0 && !memcmp(values + 4, changed, sizeof(changed)));
   clean |= dirty; dirty = 1; /* A pipeline bind still requires emission. */
   quasar_push_constants_update(values, 4, sizeof(changed), changed, 2, &dirty, &clean);
   assert(dirty == 1 && clean == 6);
   /* Secondary execution, DGC and meta work can clobber registers without changing bytes. */
   dirty = 0; clean = 7;
   quasar_push_constants_invalidate(&dirty, &clean, 2);
   assert(dirty == 2 && clean == 0);
   quasar_push_constants_update(values, 4, sizeof(changed), changed, 4, &dirty, &clean);
   assert(dirty == 6 && clean == 0);
   quasar_push_constants_invalidate(&dirty, &clean, 1);
   assert(dirty == 7 && clean == 0);
   return 0;
}
