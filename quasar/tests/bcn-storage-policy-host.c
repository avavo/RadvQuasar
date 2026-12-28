/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdio.h>
#include "quasar_bc_layout.h"

int
main(void)
{
   const VkImageUsageFlags2KHR sampled = VK_IMAGE_USAGE_2_SAMPLED_BIT_KHR;
   const VkImageUsageFlags2KHR upload = sampled | VK_IMAGE_USAGE_2_TRANSFER_DST_BIT_KHR;
   const VkImageCreateFlags2KHR raw_flags[] = {
      VK_IMAGE_CREATE_2_BLOCK_TEXEL_VIEW_COMPATIBLE_BIT_KHR,
      VK_IMAGE_CREATE_2_ALIAS_BIT_KHR,
      VK_IMAGE_CREATE_2_SPARSE_BINDING_BIT_KHR,
      VK_IMAGE_CREATE_2_SPARSE_RESIDENCY_BIT_KHR,
      VK_IMAGE_CREATE_2_SPARSE_ALIASED_BIT_KHR,
   };
   const VkImageUsageFlags2KHR raw_usage[] = {
      VK_IMAGE_USAGE_2_TRANSFER_SRC_BIT_KHR,
      VK_IMAGE_USAGE_2_HOST_TRANSFER_BIT_KHR,
      VK_IMAGE_USAGE_2_STORAGE_BIT_KHR,
   };

   assert(!quasar_bc5_alias_default(false, false));
   assert(quasar_bc5_alias_default(false, true));
   assert(quasar_bc5_alias_default(true, false));
   assert(quasar_bc5_alias_default(true, true));
   assert(quasar_bc_alias_format(VK_FORMAT_BC5_UNORM_BLOCK, VK_FORMAT_ASTC_4x4_UNORM_BLOCK, false, false, true));
   assert(!quasar_bc_alias_format(VK_FORMAT_BC5_UNORM_BLOCK, VK_FORMAT_ASTC_4x4_UNORM_BLOCK, true, false, false));
   assert(!quasar_bc_alias_format(VK_FORMAT_BC5_UNORM_BLOCK, VK_FORMAT_EAC_R11G11_UNORM_BLOCK, false, false, true));

   const VkFormat same[] = {VK_FORMAT_BC5_UNORM_BLOCK, VK_FORMAT_BC5_UNORM_BLOCK};
   const VkFormat mixed[] = {VK_FORMAT_BC5_UNORM_BLOCK, VK_FORMAT_BC5_SNORM_BLOCK};
   assert(quasar_bc_single_format_views(VK_FORMAT_BC5_UNORM_BLOCK, 2, same));
   assert(!quasar_bc_single_format_views(VK_FORMAT_BC5_UNORM_BLOCK, 2, mixed));
   assert(!quasar_bc_single_format_views(VK_FORMAT_BC5_UNORM_BLOCK, 0, same));
   assert(!quasar_bc_single_format_views(VK_FORMAT_BC5_UNORM_BLOCK, 1, NULL));
   assert(quasar_bc_can_discard_raw(VK_IMAGE_TILING_OPTIMAL, upload, 0, 0, false));
   assert(!quasar_bc_can_discard_raw(VK_IMAGE_TILING_OPTIMAL, upload, VK_IMAGE_CREATE_2_MUTABLE_FORMAT_BIT_KHR, 0, false));
   assert(quasar_bc_can_discard_raw(VK_IMAGE_TILING_OPTIMAL, upload, VK_IMAGE_CREATE_2_MUTABLE_FORMAT_BIT_KHR, 0, true));
   for (unsigned i = 0; i < sizeof(raw_usage) / sizeof(raw_usage[0]); ++i)
      assert(!quasar_bc_can_discard_raw(VK_IMAGE_TILING_OPTIMAL, upload | raw_usage[i], 0, 0, true));
   for (unsigned i = 0; i < sizeof(raw_flags) / sizeof(raw_flags[0]); ++i)
      assert(!quasar_bc_can_discard_raw(VK_IMAGE_TILING_OPTIMAL, upload, raw_flags[i], 0, true));
   assert(!quasar_bc_can_discard_raw(VK_IMAGE_TILING_LINEAR, upload, 0, 0, false));
   assert(!quasar_bc_can_discard_raw(VK_IMAGE_TILING_DRM_FORMAT_MODIFIER_EXT, upload, 0, 0, false));
   assert(!quasar_bc_can_discard_raw(VK_IMAGE_TILING_OPTIMAL, upload, 0,
                                     VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT, false));
   puts("bcn_storage_policy=PASS");
   return 0;
}
