/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_DRAW_POLICY_H
#define QUASAR_DRAW_POLICY_H
#include <stdbool.h>
#include <stdint.h>

/* ZPP is opt-in. The 530 and 920 can use it for instanced direct draws
 * when the total vertex count stays within the model limit. Unknown sizes
 * and precise or inherited occlusion queries retain normal binning.
 */
static inline bool
quasar_zpp_for_draw(uint32_t limit, uint32_t vertices, uint32_t instances,
                    bool allow_instanced, bool unknown_or_multi, bool occlusion_query)
{
   return limit > 0 && limit <= 8192 && vertices > 0 && instances > 0 &&
          (instances == 1 || allow_instanced) && (uint64_t)vertices * instances <= limit &&
          !unknown_or_multi && !occlusion_query;
}

/* GFX10.3 clobbers VGT_INDEX_TYPE after auto-index draws. Remember the
 * relevant instance-packing state so repeated non-indexed draws can skip the
 * same redundant register write. -1 means a later draw must write, -2 means
 * the previous auto-index draw left instance packing enabled. */
static inline bool
quasar_index_type_needs_emit(bool gfx10_3, bool indexed_draw, uint32_t index_type,
                             int32_t last_index_type, bool disable_instance_packing,
                             bool last_disable_instance_packing)
{
   if (indexed_draw && index_type != (uint32_t)last_index_type)
      return true;
   if (!gfx10_3)
      return false;
   if (last_index_type == -1)
      return true;
   if (last_index_type == -2)
      return disable_instance_packing;
   return disable_instance_packing != last_disable_instance_packing;
}

/* A non-indexed draw clobbers VGT_INDEX_TYPE. Preserve -2 when the previous
 * value had instance packing enabled so consecutive auto-index draws can
 * avoid re-emitting the same register on GFX10.3. */
static inline int32_t
quasar_index_type_after_nonindexed_draw(int32_t last_index_type, bool last_disable_instance_packing)
{
   return last_index_type == -2 || (last_index_type >= 0 && !last_disable_instance_packing) ? -2 : -1;
}
#endif
