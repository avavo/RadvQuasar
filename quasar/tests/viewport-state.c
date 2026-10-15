/* SPDX-License-Identifier: MIT */
#include "quasar_viewport_state.h"
#include <stdio.h>
int main(void)
{
   struct quasar_viewport_swizzles state = {0};
   if (!quasar_viewport_identity(&state)) return 1;
   for (unsigned viewport = 0; viewport < 16; ++viewport)
   for (unsigned packed = 0; packed < 4096; ++packed) {
      unsigned x = packed & 7, y = (packed >> 3) & 7, z = (packed >> 6) & 7, w = packed >> 9;
      if (!quasar_viewport_set(&state, viewport, x, y, z, w)) return 2;
      uint8_t output[16][4]; quasar_viewport_unpack(&state, output);
      if (output[viewport][0] != x || output[viewport][1] != y || output[viewport][2] != z || output[viewport][3] != w) return 3;
   }
   for (unsigned viewport = 0; viewport < 16; ++viewport)
      if (!quasar_viewport_set(&state, viewport, 0, 2, 4, 6)) return 4;
   if (!quasar_viewport_identity(&state)) return 5;
   if (quasar_viewport_set(&state, 16, 0, 2, 4, 6)) return 6;
   if (quasar_viewport_set(&state, 0, 8, 2, 4, 6)) return 7;
   puts("PASS viewport_state roundtrips=65536 identity=PASS bounds=PASS");
   return 0;
}
