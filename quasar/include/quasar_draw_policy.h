/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_DRAW_POLICY_H
#define QUASAR_DRAW_POLICY_H
#include <stdbool.h>
#include <stdint.h>

/* ZPP is experimental and only used for small, direct, single-instance draws.
 * Precise/inherited occlusion queries and unknown draw sizes retain normal binning.
 */
static inline bool
quasar_zpp_for_draw(uint32_t limit, uint32_t vertices, uint32_t instances,
                    bool unknown_or_multi, bool occlusion_query)
{
   return limit > 0 && limit <= 8192 && vertices > 0 && vertices <= limit &&
          instances == 1 && !unknown_or_multi && !occlusion_query;
}
#endif
