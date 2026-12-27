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
   assert(quasar_bc_codec(VK_FORMAT_BC6H_UFLOAT_BLOCK) == 4);
   assert(quasar_bc_codec(VK_FORMAT_BC6H_SFLOAT_BLOCK) == 5);
   return 0;
}
