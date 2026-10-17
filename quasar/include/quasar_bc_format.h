/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_BC_FORMAT_H
#define QUASAR_BC_FORMAT_H
#include <stdint.h>
#include <stdbool.h>
#include <vulkan/vulkan_core.h>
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
static inline unsigned
quasar_bc_codec(VkFormat compressed)
{
   uint32_t index = (uint32_t)compressed - VK_FORMAT_BC4_UNORM_BLOCK;
   return index < 6 ? index : 6;
}

static inline VkFormat
quasar_bc_storage(VkFormat compressed, unsigned mode)
{
   if (mode == 1 && compressed == VK_FORMAT_BC4_UNORM_BLOCK)
      return VK_FORMAT_BC3_UNORM_BLOCK;
   if (mode == 2) {
      switch (compressed) {
      case VK_FORMAT_BC4_UNORM_BLOCK:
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
