/* SPDX-License-Identifier: MIT */
#include "quasar_draw_policy.h"
#include <assert.h>
int main(void)
{
   assert(!quasar_zpp_for_draw(0, 3, 1, false, false));
   assert(!quasar_zpp_for_draw(8193, 3, 1, false, false));
   assert(!quasar_zpp_for_draw(1024, 0, 1, false, false));
   assert(quasar_zpp_for_draw(1024, 1024, 1, false, false));
   assert(!quasar_zpp_for_draw(1024, 1025, 1, false, false));
   assert(!quasar_zpp_for_draw(1024, 3, 2, false, false));
   assert(!quasar_zpp_for_draw(1024, 3, 1, true, false));
   assert(!quasar_zpp_for_draw(1024, 3, 1, false, true));
   return 0;
}
