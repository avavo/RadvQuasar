#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdint.h>

#include "quasar_zpp_policy.h"
#include "quasar_draw_policy.h"

int
main(void)
{
   const struct quasar_xclipse_binner_policy *pbb;
   pbb = quasar_xclipse_binner_policy_for_model(QUASAR_SOC_530);
   assert(pbb && pbb->bin_width == 0 && pbb->context_states == 4 && pbb->persistent_states == 32);
   assert(pbb->cntl_1 == 0x06ff0154 && pbb->cntl_2 == 0x03e00000);
   pbb = quasar_xclipse_binner_policy_for_model(QUASAR_SOC_540);
   assert(pbb && pbb->bin_width == 32 && pbb->bin_height == 64 && pbb->zpp_max_vertices == 0);
   pbb = quasar_xclipse_binner_policy_for_model(QUASAR_SOC_920);
   assert(pbb && pbb->bin_width == 64 && pbb->bin_height == 64 && pbb->zpp_max_vertices == 3000);
   pbb = quasar_xclipse_binner_policy_for_model(QUASAR_SOC_940);
   assert(pbb && pbb->bin_width == 64 && pbb->bin_height == 128 && pbb->cntl_1 == 0x01ff00a9);
   assert(!quasar_xclipse_binner_policy_for_model(QUASAR_SOC_OTHER));
   assert(quasar_xclipse_vendor_binner_enabled(QUASAR_SOC_530, true));
   assert(quasar_xclipse_vendor_binner_enabled(QUASAR_SOC_540, true));
   assert(quasar_xclipse_vendor_binner_enabled(QUASAR_SOC_920, true));
   assert(!quasar_xclipse_vendor_binner_enabled(QUASAR_SOC_940, true));
   assert(!quasar_xclipse_vendor_binner_enabled(QUASAR_SOC_530, false));

   assert(quasar_zpp_hardware_limit(QUASAR_SOC_530) == 4096);
   assert(quasar_zpp_hardware_limit(QUASAR_SOC_540) == 0);
   assert(quasar_zpp_hardware_limit(QUASAR_SOC_920) == 3000);
   assert(quasar_zpp_hardware_limit(QUASAR_SOC_940) == 8192);
   assert(quasar_zpp_hardware_limit(QUASAR_SOC_OTHER) == 0);

   assert(quasar_zpp_resolve_limit(QUASAR_SOC_530, 0) == 0);
   assert(quasar_zpp_resolve_limit(QUASAR_SOC_530, 4096) == 4096);
   assert(quasar_zpp_resolve_limit(QUASAR_SOC_530, 4097) == 0);
   assert(quasar_zpp_resolve_limit(QUASAR_SOC_920, 3000) == 3000);
   assert(quasar_zpp_resolve_limit(QUASAR_SOC_920, 3001) == 0);
   assert(quasar_zpp_resolve_limit(QUASAR_SOC_540, 2048) == 0);
   assert(quasar_zpp_resolve_limit(QUASAR_SOC_940, 8192) == 8192);
   assert(quasar_zpp_resolve_limit(QUASAR_SOC_940, 8193) == 0);
   assert(quasar_zpp_resolve_limit(QUASAR_SOC_OTHER, 128) == 0);

   assert(quasar_zpp_binner_cntl2_base(QUASAR_SOC_920) == 0x00c00000);
   assert(quasar_zpp_binner_cntl2_base(QUASAR_SOC_530) == 0x03e00000);
   assert(quasar_zpp_binner_cntl2_base(QUASAR_SOC_540) == 0);
   assert(quasar_zpp_binner_cntl2_base(QUASAR_SOC_940) == 0);

   assert(quasar_zpp_for_draw(4096, 4096, 1, false, false, false));
   assert(!quasar_zpp_for_draw(4096, 4097, 1, false, false, false));
   assert(!quasar_zpp_for_draw(4096, 4096, 2, true, false, false));
   assert(quasar_zpp_for_draw(4096, 2048, 2, true, false, false));
   assert(!quasar_zpp_for_draw(4096, 32, 2, false, false, false));
   assert(!quasar_zpp_for_draw(4096, UINT32_MAX, UINT32_MAX, true, false, false));
   assert(!quasar_zpp_for_draw(4096, 0, 1, true, false, false));
   assert(!quasar_zpp_for_draw(4096, 32, 0, true, false, false));
   assert(!quasar_zpp_for_draw(4096, 32, 1, true, true, false));
   assert(!quasar_zpp_for_draw(4096, 32, 1, true, false, true));

   assert(quasar_index_type_needs_emit(true, false, 0, -1, false, false));
   assert(!quasar_index_type_needs_emit(true, false, 0, -2, false, false));
   assert(quasar_index_type_needs_emit(true, false, 0, -2, true, false));
   assert(quasar_index_type_needs_emit(true, false, 0, 0, true, false));
   assert(!quasar_index_type_needs_emit(true, false, 0, 0, false, false));
   assert(quasar_index_type_needs_emit(true, true, 2, 1, false, false));
   assert(!quasar_index_type_needs_emit(true, true, 2, 2, false, false));
   assert(!quasar_index_type_needs_emit(false, false, 0, -1, false, false));

   /* Consecutive auto-index draws with packing enabled keep the no-write
    * sentinel. An indexed draw still forces the index-type packet. */
   assert(quasar_index_type_after_nonindexed_draw(-2, false) == -2);
   assert(quasar_index_type_after_nonindexed_draw(0, false) == -2);
   assert(!quasar_index_type_needs_emit(true, false, 0,
                                        quasar_index_type_after_nonindexed_draw(-2, false), false, false));
   assert(quasar_index_type_needs_emit(true, true, 2,
                                       quasar_index_type_after_nonindexed_draw(-2, false), false, false));
   assert(quasar_index_type_after_nonindexed_draw(-1, false) == -1);
   assert(quasar_index_type_after_nonindexed_draw(0, true) == -1);
   return 0;
}
