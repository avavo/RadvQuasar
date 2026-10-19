/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_LINEAR_CLEAR_H
#define QUASAR_LINEAR_CLEAR_H
#include <stdbool.h>
#include <stdint.h>

struct quasar_linear_clear_surface {
   uint64_t bytes;
   unsigned texel_bits, view_bits, samples, levels, layers, planes;
   bool linear, image_2d, disjoint, restricted, metadata, full_coverage;
};

struct quasar_linear_clear_plan {
   uint64_t bytes;
   uint32_t word;
};

static inline bool
quasar_linear_clear_surface_supported(const struct quasar_linear_clear_surface *surface)
{
   if (!surface || !surface->linear || !surface->image_2d || surface->disjoint ||
       surface->restricted || surface->metadata || !surface->full_coverage)
      return false;
   const unsigned counts[] = {surface->samples, surface->levels, surface->layers, surface->planes};
   for (unsigned i = 0; i < sizeof(counts) / sizeof(counts[0]); ++i)
      if (counts[i] != 1)
         return false;
   switch (surface->texel_bits) {
   case 8: case 16: case 32: case 64: break;
   default: return false;
   }
   return surface->texel_bits == surface->view_bits && surface->bytes >= (UINT64_C(1) << 20) &&
          (surface->bytes % sizeof(uint32_t)) == 0;
}

static inline bool
quasar_linear_clear_plan(const struct quasar_linear_clear_surface *surface, const uint32_t packed[2],
                         struct quasar_linear_clear_plan *result)
{
   if (!packed || !result || !quasar_linear_clear_surface_supported(surface))
      return false;
   uint32_t word = packed[0];
   if (surface->texel_bits == 64) {
      if (packed[1] != word)
         return false;
   } else {
      if (surface->texel_bits != 8 && surface->texel_bits != 16 && surface->texel_bits != 32)
         return false;
      const uint32_t mask = UINT32_MAX >> (32 - surface->texel_bits);
      word &= mask;
      for (unsigned shift = surface->texel_bits; shift < 32; shift += surface->texel_bits)
         word |= (packed[0] & mask) << shift;
   }
   *result = (struct quasar_linear_clear_plan){surface->bytes, word};
   return true;
}
#endif
