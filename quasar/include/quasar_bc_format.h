/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_BC_FORMAT_H
#define QUASAR_BC_FORMAT_H
#include <stdint.h>
#include <stdbool.h>
#include <vulkan/vulkan_core.h>

enum quasar_texture_decoder { QUASAR_DECODE_ASTC, QUASAR_DECODE_BC, QUASAR_DECODE_ETC };
static inline enum quasar_texture_decoder
quasar_texture_decoder_kind(bool astc, bool bc)
{
   const enum quasar_texture_decoder remaining[2] = {QUASAR_DECODE_ETC, QUASAR_DECODE_BC};
   return astc ? QUASAR_DECODE_ASTC : remaining[bc];
}
static inline VkFormat
quasar_bc_decoded_format(VkFormat compressed)
{
   static const VkFormat decoded[8] = {
      VK_FORMAT_R8_UNORM, VK_FORMAT_R8_SNORM, VK_FORMAT_R8G8_UNORM, VK_FORMAT_R8G8_SNORM,
      VK_FORMAT_R16G16B16A16_SFLOAT, VK_FORMAT_R16G16B16A16_SFLOAT,
      VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R8G8B8A8_SRGB,
   };
   uint32_t index = (uint32_t)compressed - VK_FORMAT_BC4_UNORM_BLOCK;
   return index < 8 ? decoded[index] : VK_FORMAT_UNDEFINED;
}
/* Signed and unsigned BC6H views decode the same blocks differently. */
static inline VkFormat
quasar_bc6h_other_format(VkFormat format)
{
   if (format == VK_FORMAT_BC6H_UFLOAT_BLOCK) return VK_FORMAT_BC6H_SFLOAT_BLOCK;
   if (format == VK_FORMAT_BC6H_SFLOAT_BLOCK) return VK_FORMAT_BC6H_UFLOAT_BLOCK;
   return VK_FORMAT_UNDEFINED;
}

/* A mutable BC6H image can be sampled with either signedness at the same time.
 * The two decodings cannot share a floating-point carrier. */
static inline bool
quasar_bc6h_needs_dual(VkFormat format, bool mutable_format)
{
   return mutable_format && quasar_bc6h_other_format(format) != VK_FORMAT_UNDEFINED;
}

/* A nonempty image format list restricts the formats that may be used for
 * views. Without a list, either BC6H signedness can be requested later. */
static inline bool
quasar_bc6h_needs_dual_for_views(VkFormat format, bool mutable_format,
                                  uint32_t count, const VkFormat *formats)
{
   if (!quasar_bc6h_needs_dual(format, mutable_format))
      return false;
   if (!count || !formats)
      return true;
   const VkFormat other = quasar_bc6h_other_format(format);
   for (uint32_t i = 0; i < count; ++i)
      if (formats[i] == other)
         return true;
   return false;
}

static inline unsigned
quasar_bc_codec(VkFormat compressed)
{
   uint32_t index = (uint32_t)compressed - VK_FORMAT_BC4_UNORM_BLOCK;
   return index < 6 ? index : 6;
}

/* Preferred sampled carriers. A missing carrier leaves the caller's existing
 * policy in control. ASTC 4x4 uses a per-slice encoder for 3D images. */
static inline VkFormat
quasar_bc_preferred_storage(VkFormat compressed, VkImageType type, bool native_astc4)
{
   if (compressed == VK_FORMAT_BC4_UNORM_BLOCK)
      return VK_FORMAT_BC3_UNORM_BLOCK;
   if (native_astc4 && compressed == VK_FORMAT_BC5_UNORM_BLOCK &&
       (type == VK_IMAGE_TYPE_2D || type == VK_IMAGE_TYPE_3D))
      return VK_FORMAT_ASTC_4x4_UNORM_BLOCK;
   if (native_astc4 && (type == VK_IMAGE_TYPE_2D || type == VK_IMAGE_TYPE_3D)) {
      if (compressed == VK_FORMAT_BC7_UNORM_BLOCK) return VK_FORMAT_ASTC_4x4_UNORM_BLOCK;
      if (compressed == VK_FORMAT_BC7_SRGB_BLOCK) return VK_FORMAT_ASTC_4x4_SRGB_BLOCK;
   }
   return VK_FORMAT_UNDEFINED;
}

static inline VkFormat
quasar_bc_storage(VkFormat compressed, unsigned mode)
{
   if (mode == 1) {
      if (compressed == VK_FORMAT_BC4_UNORM_BLOCK || compressed == VK_FORMAT_BC7_UNORM_BLOCK)
         return VK_FORMAT_BC3_UNORM_BLOCK;
      if (compressed == VK_FORMAT_BC7_SRGB_BLOCK)
         return VK_FORMAT_BC3_SRGB_BLOCK;
   }
   if (mode == 2) {
      switch (compressed) {
      /* EAC R11 keeps BC4's 8-byte blocks so the carrier can share the BC4 storage (BC3 is lossless
       * for BC4 but twice its size plus the original plane). */
      case VK_FORMAT_BC4_UNORM_BLOCK: return VK_FORMAT_EAC_R11_UNORM_BLOCK;
      case VK_FORMAT_BC7_UNORM_BLOCK: return VK_FORMAT_BC3_UNORM_BLOCK;
      case VK_FORMAT_BC7_SRGB_BLOCK: return VK_FORMAT_BC3_SRGB_BLOCK;
      case VK_FORMAT_BC5_UNORM_BLOCK: return VK_FORMAT_EAC_R11G11_UNORM_BLOCK;
      case VK_FORMAT_BC4_SNORM_BLOCK: return VK_FORMAT_EAC_R11_SNORM_BLOCK;
      case VK_FORMAT_BC5_SNORM_BLOCK: return VK_FORMAT_EAC_R11G11_SNORM_BLOCK;
      default: break;
      }
   }
   return quasar_bc_decoded_format(compressed);
}

static inline VkFormat
quasar_bc_carrier(VkFormat compressed, bool astc_bc5, bool astc_bc7)
{
   const struct { VkFormat source, target; bool enabled; } alternatives[] = {
      {VK_FORMAT_BC5_UNORM_BLOCK, VK_FORMAT_ASTC_4x4_UNORM_BLOCK, astc_bc5},
      {VK_FORMAT_BC7_UNORM_BLOCK, VK_FORMAT_ASTC_4x4_UNORM_BLOCK, astc_bc5 || astc_bc7},
      {VK_FORMAT_BC7_SRGB_BLOCK, VK_FORMAT_ASTC_4x4_SRGB_BLOCK, astc_bc5 || astc_bc7},
   };
   for (unsigned i = 0; i < sizeof(alternatives) / sizeof(alternatives[0]); ++i)
      if (alternatives[i].source == compressed && alternatives[i].enabled)
         return alternatives[i].target;
   return quasar_bc_decoded_format(compressed);
}

static inline bool
quasar_texture_native(VkFormat format, unsigned astc, bool etc2)
{
   static const VkFormat astc_formats[] = {
      VK_FORMAT_ASTC_4x4_UNORM_BLOCK, VK_FORMAT_ASTC_4x4_SRGB_BLOCK,
      VK_FORMAT_ASTC_8x8_UNORM_BLOCK, VK_FORMAT_ASTC_8x8_SRGB_BLOCK,
   };
   if (etc2 && (uint32_t)format - VK_FORMAT_ETC2_R8G8B8_UNORM_BLOCK < 10) return true;
   if (astc == 2 && (uint32_t)format - VK_FORMAT_ASTC_4x4_UNORM_BLOCK < 28) return true;
   if (astc)
      for (unsigned i = 0; i < sizeof(astc_formats) / sizeof(astc_formats[0]); ++i)
         if (format == astc_formats[i]) return true;
   return false;
}

static inline VkFormat
quasar_bc7_astc8_format(VkFormat format, bool enabled)
{
   if (enabled && format == VK_FORMAT_BC7_UNORM_BLOCK) return VK_FORMAT_ASTC_8x8_UNORM_BLOCK;
   if (enabled && format == VK_FORMAT_BC7_SRGB_BLOCK) return VK_FORMAT_ASTC_8x8_SRGB_BLOCK;
   return VK_FORMAT_UNDEFINED;
}

static inline VkFormat
quasar_bc7_astc_format(VkFormat format, unsigned block)
{
   if (block == 4 && format == VK_FORMAT_BC7_UNORM_BLOCK) return VK_FORMAT_ASTC_4x4_UNORM_BLOCK;
   if (block == 4 && format == VK_FORMAT_BC7_SRGB_BLOCK) return VK_FORMAT_ASTC_4x4_SRGB_BLOCK;
   if (block == 12 && format == VK_FORMAT_BC7_UNORM_BLOCK) return VK_FORMAT_ASTC_12x12_UNORM_BLOCK;
   if (block == 12 && format == VK_FORMAT_BC7_SRGB_BLOCK) return VK_FORMAT_ASTC_12x12_SRGB_BLOCK;
   return quasar_bc7_astc8_format(format, true);
}

static inline VkFormat
quasar_bc7_view_format(VkFormat requested, VkFormat storage)
{
   if (requested != VK_FORMAT_BC7_UNORM_BLOCK && requested != VK_FORMAT_BC7_SRGB_BLOCK) return storage;
   const struct { VkFormat linear, srgb; } pairs[] = {
      {VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R8G8B8A8_SRGB},
      {VK_FORMAT_BC3_UNORM_BLOCK, VK_FORMAT_BC3_SRGB_BLOCK},
      {VK_FORMAT_ASTC_4x4_UNORM_BLOCK, VK_FORMAT_ASTC_4x4_SRGB_BLOCK},
      {VK_FORMAT_ASTC_8x8_UNORM_BLOCK, VK_FORMAT_ASTC_8x8_SRGB_BLOCK},
      {VK_FORMAT_ASTC_12x12_UNORM_BLOCK, VK_FORMAT_ASTC_12x12_SRGB_BLOCK},
   };
   for (unsigned i = 0; i < sizeof(pairs)/sizeof(pairs[0]); i++)
      if (storage == pairs[i].linear || storage == pairs[i].srgb)
         return requested == VK_FORMAT_BC7_SRGB_BLOCK ? pairs[i].srgb : pairs[i].linear;
   return storage;
}

struct quasar_format_features {
   VkFormatFeatureFlags2 linear, optimal, buffer;
};
static inline struct quasar_format_features
quasar_bc_capabilities(VkFormat compressed, bool fallback_required, bool emulate,
                       struct quasar_format_features hardware)
{
   if (!fallback_required || quasar_bc_decoded_format(compressed) == VK_FORMAT_UNDEFINED)
      return hardware;
   static const VkFormatFeatureFlags2 permitted[] = {
      VK_FORMAT_FEATURE_2_SAMPLED_IMAGE_BIT, VK_FORMAT_FEATURE_2_SAMPLED_IMAGE_FILTER_LINEAR_BIT,
      VK_FORMAT_FEATURE_2_TRANSFER_SRC_BIT, VK_FORMAT_FEATURE_2_TRANSFER_DST_BIT,
      VK_FORMAT_FEATURE_2_BLIT_SRC_BIT,
   };
   VkFormatFeatureFlags2 available = 0;
   if (emulate)
      for (unsigned i = 0; i < sizeof(permitted) / sizeof(permitted[0]); ++i)
         available |= hardware.optimal & permitted[i];
   struct quasar_format_features result = {0, available, 0};
   return result;
}
#endif
