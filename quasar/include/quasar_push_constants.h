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

/* Compare the span of inline dwords. Gaps are included conservatively so the
 * common contiguous vector case needs only one comparison.
 */
static inline bool
quasar_push_constants_inline_unchanged(const uint8_t *values, unsigned offset,
                                       unsigned size, const void *data, uint64_t mask)
{
   const unsigned first_word = offset / 4;
   if (!size || !mask || first_word >= 64)
      return true;
   mask &= UINT64_MAX << first_word;
   if (!mask)
      return true;

   unsigned low = 0, high = 63;
#if defined(__GNUC__) || defined(__clang__)
   low = __builtin_ctzll(mask);
   high = 63 - __builtin_clzll(mask);
#else
   while (!(mask & (UINT64_C(1) << low)))
      low++;
   while (!(mask & (UINT64_C(1) << high)))
      high--;
#endif
   unsigned first = low * 4;
   unsigned last = (high + 1) * 4;
   if (first < offset)
      first = offset;
   if (last > offset + size)
      last = offset + size;
   return first >= last || !memcmp(values + first, (const uint8_t *)data + first - offset, last - first);
}

static inline void
quasar_push_constants_update_inline_changed(uint8_t *values, unsigned offset, unsigned size,
                                            const void *data, uint32_t stages, uint32_t *dirty,
                                            uint32_t *clean, uint32_t inline_stage, uint64_t inline_mask)
{
   const bool preserve = (*clean & inline_stage) &&
      quasar_push_constants_inline_unchanged(values, offset, size, data, inline_mask);
   memcpy(values + offset, data, size);
   *clean = preserve ? (*clean & inline_stage) : 0;
   *dirty |= stages & ~*clean;
}

static inline void
quasar_push_constants_update_inline(uint8_t *values, unsigned offset, unsigned size,
                                    const void *data, uint32_t stages, uint32_t *dirty,
                                    uint32_t *clean, uint32_t inline_stage, uint64_t inline_mask)
{
   if (memcmp(values + offset, data, size))
      quasar_push_constants_update_inline_changed(values, offset, size, data, stages, dirty, clean,
                                                   inline_stage, inline_mask);
   else
      *dirty |= stages & ~*clean;
}

#endif
