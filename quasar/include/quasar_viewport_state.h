/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_VIEWPORT_STATE_H
#define QUASAR_VIEWPORT_STATE_H
#include <stdbool.h>
#include <stdint.h>
struct quasar_viewport_swizzles {
   uint16_t packed[16];
   uint16_t count;
};
static inline bool
quasar_viewport_set(struct quasar_viewport_swizzles *state, unsigned viewport,
                    unsigned x, unsigned y, unsigned z, unsigned w)
{
   if (viewport >= 16 || (x | y | z | w) >= 8)
      return false;
   state->packed[viewport] = x | (y << 3) | (z << 6) | (w << 9);
   if (state->count <= viewport)
      state->count = viewport + 1;
   return true;
}
static inline bool
quasar_viewport_identity(const struct quasar_viewport_swizzles *state)
{
   for (unsigned i = 0; i < state->count && i < 16; ++i)
      if (state->packed[i] != ((2u << 3) | (4u << 6) | (6u << 9)))
         return false;
   return true;
}
static inline void
quasar_viewport_unpack(const struct quasar_viewport_swizzles *state, uint8_t output[16][4])
{
   for (unsigned i = 0; i < state->count && i < 16; ++i)
      for (unsigned component = 0; component < 4; ++component)
         output[i][component] = (state->packed[i] >> (3 * component)) & 7;
}
#endif
