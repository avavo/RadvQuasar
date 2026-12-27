#include <assert.h>
#include <stdbool.h>
#include <stdint.h>

#include "quasar_vrs_policy.h"

int
main(void)
{
   assert(quasar_xclipse_vrs_rate(QUASAR_SOC_530, 0) == 0);
   assert(quasar_xclipse_vrs_rate(QUASAR_SOC_530, 1) == 1);
   assert(quasar_xclipse_vrs_rate(QUASAR_SOC_540, 2) == 3);
   assert(quasar_xclipse_vrs_rate(QUASAR_SOC_920, 2) == 3);
   assert(quasar_xclipse_vrs_rate(QUASAR_SOC_940, 2) == 3);
   assert(quasar_xclipse_vrs_rate(QUASAR_SOC_OTHER, 2) == 0);
   assert(quasar_xclipse_vrs_rate(QUASAR_SOC_SGPU_UNKNOWN, 2) == 0);
   assert(quasar_xclipse_vrs_rate(QUASAR_SOC_940, 22) == 0);

   assert(quasar_xclipse_vrs_draw_enabled(QUASAR_SOC_530, 3, true, false, true,
                                          true, true, 1, false));
   assert(!quasar_xclipse_vrs_draw_enabled(QUASAR_SOC_530, 3, false, false, true,
                                           true, true, 1, false));
   assert(!quasar_xclipse_vrs_draw_enabled(QUASAR_SOC_530, 3, true, true, true,
                                           true, true, 1, false));
   assert(!quasar_xclipse_vrs_draw_enabled(QUASAR_SOC_530, 3, true, false, false,
                                           true, true, 1, false));
   assert(!quasar_xclipse_vrs_draw_enabled(QUASAR_SOC_530, 3, true, false, true,
                                           false, true, 1, false));
   assert(!quasar_xclipse_vrs_draw_enabled(QUASAR_SOC_530, 3, true, false, true,
                                           true, false, 1, false));
   assert(!quasar_xclipse_vrs_draw_enabled(QUASAR_SOC_530, 3, true, false, true,
                                           true, true, 4, false));
   assert(!quasar_xclipse_vrs_draw_enabled(QUASAR_SOC_530, 3, true, false, true,
                                           true, true, 1, true));
   assert(!quasar_xclipse_vrs_draw_enabled(QUASAR_SOC_OTHER, 3, true, false, true,
                                           true, true, 1, false));
   return 0;
}
