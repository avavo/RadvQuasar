/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_PUSH_CONSTANTS_H
#define QUASAR_PUSH_CONSTANTS_H

#include <stdint.h>
#include <stdbool.h>
#include <string.h>

/* Register contents can be changed by another pipeline, a secondary command
 * buffer, generated commands or an internal meta operation. Conservatively
 * forget all cached stages and force the affected stages to be emitted.
 */
static inline void
quasar_push_constants_invalidate(uint32_t *dirty, uint32_t *clean, uint32_t stages)
{
   *clean = 0;
   *dirty |= stages;
}

/* A clean stage has already received the current bytes. Pipeline changes
 * independently mark stages dirty, even when the bytes are unchanged. */
static inline void
quasar_push_constants_update(uint8_t *values, unsigned offset, unsigned size,
                             const void *data, uint32_t stages, uint32_t *dirty,
                             uint32_t *clean)
{
   if (memcmp(values + offset, data, size)) {
      memcpy(values + offset, data, size);
      *clean = 0;
   }
   *dirty |= stages & ~*clean;
}

/* Only an inline-only shader can retain its register values when unrelated
 * bytes change. The mask describes the dwords emitted for that shader.
 */
static inline bool
quasar_push_constants_inline_unchanged(const uint8_t *values, unsigned offset,
                                       unsigned size, const void *data, uint64_t mask)
{
   const uint8_t *bytes = data;
   const unsigned end = offset + size;
   const unsigned first_word = offset / 4;
   if (!size || first_word >= 64)
      return true;
   mask >>= first_word;

   for (unsigned word = first_word; mask && word * 4 < end; word++, mask >>= 1) {
      if (!(mask & 1))
         continue;

      unsigned first = word * 4;
      unsigned last = first + 4;
      if (first < offset)
         first = offset;
      if (last > end)
         last = end;
      if (first < last && memcmp(values + first, bytes + first - offset, last - first))
         return false;
   }
   return true;
}

static inline void
quasar_push_constants_update_inline(uint8_t *values, unsigned offset, unsigned size,
                                    const void *data, uint32_t stages, uint32_t *dirty,
                                    uint32_t *clean, uint32_t inline_stage, uint64_t inline_mask)
{
   if (memcmp(values + offset, data, size)) {
      const bool preserve = (*clean & inline_stage) &&
         quasar_push_constants_inline_unchanged(values, offset, size, data, inline_mask);
      memcpy(values + offset, data, size);
      *clean = preserve ? (*clean & inline_stage) : 0;
   }
   *dirty |= stages & ~*clean;
}

#endif
