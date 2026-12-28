/* SPDX-License-Identifier: MIT */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include "quasar_bc_format.h"

int main(void)
{
   assert(quasar_bc6h_other_format(VK_FORMAT_BC6H_UFLOAT_BLOCK) == VK_FORMAT_BC6H_SFLOAT_BLOCK);
   assert(quasar_bc6h_other_format(VK_FORMAT_BC6H_SFLOAT_BLOCK) == VK_FORMAT_BC6H_UFLOAT_BLOCK);
   assert(quasar_bc6h_other_format(VK_FORMAT_BC7_UNORM_BLOCK) == VK_FORMAT_UNDEFINED);
   assert(quasar_bc6h_other_format(VK_FORMAT_UNDEFINED) == VK_FORMAT_UNDEFINED);
   assert(quasar_bc6h_needs_dual(VK_FORMAT_BC6H_UFLOAT_BLOCK, true));
   assert(quasar_bc6h_needs_dual(VK_FORMAT_BC6H_SFLOAT_BLOCK, true));
   assert(!quasar_bc6h_needs_dual(VK_FORMAT_BC6H_UFLOAT_BLOCK, false));
   assert(!quasar_bc6h_needs_dual(VK_FORMAT_BC7_UNORM_BLOCK, true));
   const VkFormat unsigned_only[] = {VK_FORMAT_BC6H_UFLOAT_BLOCK};
   const VkFormat signed_only[] = {VK_FORMAT_BC6H_SFLOAT_BLOCK};
   const VkFormat both[] = {VK_FORMAT_BC6H_UFLOAT_BLOCK, VK_FORMAT_BC6H_SFLOAT_BLOCK};
   assert(!quasar_bc6h_needs_dual_for_views(VK_FORMAT_BC6H_UFLOAT_BLOCK, true, 1, unsigned_only));
   assert(!quasar_bc6h_needs_dual_for_views(VK_FORMAT_BC6H_SFLOAT_BLOCK, true, 1, signed_only));
   assert(quasar_bc6h_needs_dual_for_views(VK_FORMAT_BC6H_UFLOAT_BLOCK, true, 2, both));
   assert(quasar_bc6h_needs_dual_for_views(VK_FORMAT_BC6H_SFLOAT_BLOCK, true, 2, both));
   assert(quasar_bc6h_needs_dual_for_views(VK_FORMAT_BC6H_UFLOAT_BLOCK, true, 0, NULL));
   assert(quasar_bc6h_needs_dual_for_views(VK_FORMAT_BC6H_UFLOAT_BLOCK, true, 1, NULL));
   assert(!quasar_bc6h_needs_dual_for_views(VK_FORMAT_BC6H_UFLOAT_BLOCK, false, 2, both));
   assert(quasar_bc_codec(VK_FORMAT_BC6H_UFLOAT_BLOCK) == 4);
   assert(quasar_bc_codec(VK_FORMAT_BC6H_SFLOAT_BLOCK) == 5);
   return 0;
}
