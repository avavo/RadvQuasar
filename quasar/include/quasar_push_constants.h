/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_PUSH_CONSTANTS_H
#define QUASAR_PUSH_CONSTANTS_H

#include <stdint.h>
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

#endif
