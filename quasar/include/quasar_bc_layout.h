/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_BC_LAYOUT_H
#define QUASAR_BC_LAYOUT_H
#include <stdbool.h>
#include <stdint.h>
#include <vulkan/vulkan_core.h>

struct quasar_bc_layout {
   uint64_t allocation, surface, slice;
   uint32_t block_bytes, block_width, block_height, alignment, swizzle, pitch, height;
   bool linear;
   unsigned levels;
   const uint64_t *mip_offsets;
   const uint32_t *mip_pitches;
};

/* An already selected ASTC carrier can share matching BC5 storage without
 * changing the transcode policy. Image usage and layout checks still apply. */
static inline bool
quasar_bc5_alias_default(bool ram_mode, bool astc_carrier)
{
   return ram_mode || astc_carrier;
}

/* A nonempty format list restricts mutable views to these formats. */
static inline bool
quasar_bc_single_format_views(VkFormat format, uint32_t count, const VkFormat *views)
{
   if (!count || !views)
      return false;
   for (uint32_t i = 0; i < count; ++i)
      if (views[i] != format)
         return false;
   return true;
}

/* A transcoded carrier cannot also contain the original BC blocks. Mutable
 * images may reinterpret those blocks through a different compatible view. */
static inline bool
quasar_bc_can_discard_raw(VkImageTiling tiling, VkImageUsageFlags2KHR usage,
                         VkImageCreateFlags2KHR flags, VkExternalMemoryHandleTypeFlags external,
                         bool single_format_views)
{
   if (single_format_views)
      flags &= ~VK_IMAGE_CREATE_2_MUTABLE_FORMAT_BIT_KHR;
   const VkImageUsageFlags2KHR raw_usage = VK_IMAGE_USAGE_2_TRANSFER_SRC_BIT_KHR |
      VK_IMAGE_USAGE_2_HOST_TRANSFER_BIT_KHR | VK_IMAGE_USAGE_2_STORAGE_BIT_KHR;
   const VkImageCreateFlags2KHR raw_flags = VK_IMAGE_CREATE_2_MUTABLE_FORMAT_BIT_KHR |
      VK_IMAGE_CREATE_2_BLOCK_TEXEL_VIEW_COMPATIBLE_BIT_KHR |
      VK_IMAGE_CREATE_2_ALIAS_BIT_KHR | VK_IMAGE_CREATE_2_SPARSE_BINDING_BIT_KHR |
      VK_IMAGE_CREATE_2_SPARSE_RESIDENCY_BIT_KHR | VK_IMAGE_CREATE_2_SPARSE_ALIASED_BIT_KHR;
   return tiling == VK_IMAGE_TILING_OPTIMAL && !(usage & raw_usage) && !(flags & raw_flags) && !external;
}

static inline bool
quasar_bc_alias_format(VkFormat source, VkFormat storage, bool rgtc, bool bptc, bool bc5_astc)
{
   static const struct { VkFormat source, storage; bool bptc; } pairs[] = {
      {VK_FORMAT_BC4_UNORM_BLOCK, VK_FORMAT_EAC_R11_UNORM_BLOCK, false},
      {VK_FORMAT_BC4_SNORM_BLOCK, VK_FORMAT_EAC_R11_SNORM_BLOCK, false},
      {VK_FORMAT_BC5_UNORM_BLOCK, VK_FORMAT_EAC_R11G11_UNORM_BLOCK, false},
      /* ASTC 4x4 has BC5's 16-byte 4x4 blocks; the layouts are still compared before sharing. */
      {VK_FORMAT_BC5_UNORM_BLOCK, VK_FORMAT_ASTC_4x4_UNORM_BLOCK, false},
      {VK_FORMAT_BC5_SNORM_BLOCK, VK_FORMAT_EAC_R11G11_SNORM_BLOCK, false},
      {VK_FORMAT_BC7_UNORM_BLOCK, VK_FORMAT_BC3_UNORM_BLOCK, true},
      {VK_FORMAT_BC7_SRGB_BLOCK, VK_FORMAT_BC3_SRGB_BLOCK, true},
   };
   for (unsigned i = 0; i < sizeof(pairs) / sizeof(pairs[0]); ++i)
      if (source == pairs[i].source && storage == pairs[i].storage)
         return storage == VK_FORMAT_ASTC_4x4_UNORM_BLOCK ? bc5_astc : pairs[i].bptc ? bptc : rgtc;
   return false;
}

static inline bool
quasar_bc_layout_equal(const struct quasar_bc_layout *a, const struct quasar_bc_layout *b)
{
   if (a->levels != b->levels || a->levels == 0 || !a->mip_offsets || !b->mip_offsets ||
       !a->mip_pitches || !b->mip_pitches)
      return false;
   const uint64_t ka[] = {a->allocation, a->surface, a->slice, a->block_bytes, a->block_width,
      a->block_height, a->alignment, a->swizzle, a->pitch, a->height, a->linear};
   const uint64_t kb[] = {b->allocation, b->surface, b->slice, b->block_bytes, b->block_width,
      b->block_height, b->alignment, b->swizzle, b->pitch, b->height, b->linear};
   for (unsigned i = 0; i < sizeof(ka) / sizeof(ka[0]); ++i)
      if (ka[i] != kb[i]) return false;
   for (unsigned i = 0; i < a->levels; ++i)
      if (a->mip_offsets[i] != b->mip_offsets[i] || a->mip_pitches[i] != b->mip_pitches[i])
         return false;
   return true;
}

/* Small images can occupy an additional aligned surface without saving texels.
 * The cutoff avoids the measured 940 allocation increase for small textures. */
static inline bool
quasar_bc6h_split_size_eligible(uint32_t width, uint32_t height)
{
   return (uint64_t)width * height >= 4096;
}

/* Split BC6H samples are combined with bitwise OR. Each output channel is
 * supplied by exactly one plane. Resolve application swizzles before splitting. */
static inline VkComponentMapping
quasar_bc6h_split_mapping(VkComponentMapping app, bool blue)
{
   const VkComponentSwizzle rg[] = {VK_COMPONENT_SWIZZLE_R, VK_COMPONENT_SWIZZLE_G,
      VK_COMPONENT_SWIZZLE_ZERO, VK_COMPONENT_SWIZZLE_ONE};
   const VkComponentSwizzle b[] = {VK_COMPONENT_SWIZZLE_ZERO, VK_COMPONENT_SWIZZLE_ZERO,
      VK_COMPONENT_SWIZZLE_R, VK_COMPONENT_SWIZZLE_ZERO};
   VkComponentSwizzle channels[] = {app.r, app.g, app.b, app.a};
   for (unsigned i = 0; i < 4; ++i) {
      unsigned selector = channels[i] == VK_COMPONENT_SWIZZLE_IDENTITY ?
         VK_COMPONENT_SWIZZLE_R + i : (unsigned)channels[i];
      if (selector >= VK_COMPONENT_SWIZZLE_R && selector <= VK_COMPONENT_SWIZZLE_A)
         channels[i] = blue ? b[selector - VK_COMPONENT_SWIZZLE_R] : rg[selector - VK_COMPONENT_SWIZZLE_R];
      else if (blue)
         channels[i] = VK_COMPONENT_SWIZZLE_ZERO;
   }
   return (VkComponentMapping){channels[0], channels[1], channels[2], channels[3]};
}

static inline VkComponentMapping
quasar_bc_view_mapping(VkFormat source, VkFormat storage, VkComponentMapping app)
{
   /* BC4 lives in the BC3 alpha block; BC5 in the ASTC luminance/alpha endpoints. */
   const bool bc4 = source == VK_FORMAT_BC4_UNORM_BLOCK && storage == VK_FORMAT_BC3_UNORM_BLOCK;
   const bool bc5 = (source == VK_FORMAT_BC5_UNORM_BLOCK || source == VK_FORMAT_BC5_SNORM_BLOCK) &&
                    storage == VK_FORMAT_ASTC_4x4_UNORM_BLOCK;
   if (!bc4 && !bc5)
      return app;
   const VkComponentSwizzle selectors[] = {
      bc4 ? VK_COMPONENT_SWIZZLE_A : VK_COMPONENT_SWIZZLE_R,
      bc4 ? VK_COMPONENT_SWIZZLE_ZERO : VK_COMPONENT_SWIZZLE_A,
      VK_COMPONENT_SWIZZLE_ZERO, VK_COMPONENT_SWIZZLE_ONE,
   };
   VkComponentSwizzle channels[] = {app.r, app.g, app.b, app.a};
   for (unsigned i = 0; i < 4; ++i) {
      unsigned selector = channels[i] == VK_COMPONENT_SWIZZLE_IDENTITY ?
         VK_COMPONENT_SWIZZLE_R + i : (unsigned)channels[i];
      if (selector >= VK_COMPONENT_SWIZZLE_R && selector <= VK_COMPONENT_SWIZZLE_A)
         channels[i] = selectors[selector - VK_COMPONENT_SWIZZLE_R];
   }
   return (VkComponentMapping){channels[0], channels[1], channels[2], channels[3]};
}
#endif
