/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_LINEAR_SUBALLOC_H
#define QUASAR_LINEAR_SUBALLOC_H
#include <stdbool.h>
#include <stdint.h>

/* Find a fitting aligned range without wrapping at either the alignment or
 * size addition. Prefer a cache-line boundary when it reduces line crossings. */
static inline bool
quasar_linear_suballoc_offset(uint64_t used, uint64_t capacity, uint64_t bytes,
                              uint32_t alignment, uint32_t line_size, uint64_t *offset)
{
   if (!offset || !alignment || (alignment & (alignment - 1)) || used > capacity)
      return false;
   /* A missing cache-line size only disables the optional placement hint. */
   if (!line_size || (line_size & (line_size - 1)))
      line_size = 1;

   uint64_t gap = (0 - used) & ((uint64_t)line_size - 1);
   if ((bytes & (line_size - 1)) > gap) {
      if (gap > capacity - used)
         return false;
      used += gap;
   }
   gap = (0 - used) & ((uint64_t)alignment - 1);
   if (gap > capacity - used)
      return false;
   used += gap;
   if (bytes > capacity - used)
      return false;
   *offset = used;
   return true;
}

/* These BOs use a 32-bit VA. Avoid requesting an impossible doubled BO when
 * the previous allocation is already larger than half that address space. */
static inline uint64_t
quasar_linear_suballoc_growth(uint64_t minimum, uint64_t previous)
{
   if (previous > UINT32_MAX / 2u)
      return minimum;
   const uint64_t doubled = previous * 2;
   return doubled > minimum ? doubled : minimum;
}
#endif
