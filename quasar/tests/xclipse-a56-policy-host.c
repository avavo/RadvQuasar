/* SPDX-License-Identifier: MIT */
#include "quasar_device_contract.h"
#include "quasar_gpu_policy.h"
#undef NDEBUG
#include <assert.h>
#include <stdio.h>

int main(void)
{
   const enum quasar_soc models[] = {QUASAR_SOC_530, QUASAR_SOC_540, QUASAR_SOC_920, QUASAR_SOC_940};
   unsigned cases = 0;
   for (unsigned i = 0; i < sizeof(models) / sizeof(models[0]); ++i) {
      uint32_t maps = 2;
      assert(!quasar_xclipse_map_release(models[i], &maps) && maps == 1);
      assert(quasar_xclipse_map_release(models[i], &maps) && maps == 0);
      assert(quasar_xclipse_map_release(models[i], &maps) && maps == 0);
      ++cases;
   }
   uint32_t maps = 2;
   assert(quasar_xclipse_map_release(QUASAR_SOC_OTHER, &maps) && maps == 2);
   assert(quasar_xclipse_map_release(QUASAR_SOC_SGPU_UNKNOWN, &maps) && maps == 2);
   for (unsigned isa = 0; isa < 2; ++isa)
      for (unsigned ariel = 0; ariel < 2; ++ariel)
         for (unsigned voyager = 0; voyager < 2; ++voyager) {
            assert(quasar_xclipse_scratch_init(isa, ariel, voyager) == (voyager || (isa && ariel)));
            ++cases;
         }
   printf("xclipse_policy=PASS cases=%u gpu_tested=0\n", cases);
   return 0;
}
