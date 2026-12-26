/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdio.h>
#include "quasar_xclipse_render_policy.h"
#include "quasar_submit_policy.h"

int main(void)
{
   const enum quasar_soc models[] = {QUASAR_SOC_530, QUASAR_SOC_540, QUASAR_SOC_920, QUASAR_SOC_940};
   for (unsigned i = 0; i < sizeof(models) / sizeof(models[0]); ++i) {
      assert(quasar_xclipse_vertex_mask(models[i], 4, 0xffff) == 0xfffd);
      assert(quasar_xclipse_vertex_mask(models[i], 2, 0xffff) == 0xffff);
      assert(quasar_xclipse_depth_flush(models[i], true, true));
      assert(!quasar_xclipse_depth_flush(models[i], false, true));
      assert(!quasar_xclipse_depth_flush(models[i], true, false));
      assert(quasar_submit_capacity(models[i], 192, 3, 2) == 11);
      assert(quasar_submit_capacity(models[i], 192, 15, 1) == 0);
   }
   assert(quasar_xclipse_vertex_mask(QUASAR_SOC_OTHER, 4, 0xffff) == 0xffff);
   assert(!quasar_xclipse_depth_flush(QUASAR_SOC_OTHER, true, true));
   assert(quasar_submit_capacity(QUASAR_SOC_OTHER, 192, 3, 2) == 187);
   assert(quasar_submit_capacity(QUASAR_SOC_940, 8, 1, 1) == 6);
   assert(quasar_submit_capacity(QUASAR_SOC_940, 192, 17, 0) == 0);
   puts("Xclipse render and submission policies passed");
   return 0;
}
