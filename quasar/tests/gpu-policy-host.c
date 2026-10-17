/* SPDX-License-Identifier: MIT */
#include "quasar_gpu_policy.h"
#include "quasar_bc_format.h"
#include "amdgfxregs.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>

int main(void)
{
   unsigned lod_fields = 0;
   for (unsigned modern = 0; modern < 2; ++modern)
   for (unsigned mip = 0; mip < 16; ++mip)
   for (unsigned lod = 0; lod < 4096; ++lod) {
      uint32_t words[8] = {0x42, 0, 0x91, 0x78, 0x92, 0, 0, 0x39};
      quasar_gpu_descriptor_lod(words, modern, mip, lod);
      assert(words[0] == 0x42 && words[2] == 0x91 && words[3] == 0x78 && words[4] == 0x92 && words[7] == 0x39);
      if (modern) {
         assert(words[1] == S_00A004_MAX_MIP_GFX11(mip));
         assert(words[5] == S_00A014_MIN_LOD_LO_GFX11(lod));
         assert(words[6] == S_00A018_MIN_LOD_HI(lod >> 5));
      } else {
         assert(words[1] == S_00A004_MIN_LOD(lod));
         assert(words[5] == S_00A014_MAX_MIP(mip) && words[6] == 0);
      }
      ++lod_fields;
   }
   unsigned configurations = 0, attributes = 0, capabilities = 0;
   const int requests[] = {INT_MIN, -1, 0, 1, 10, 11, 12, INT_MAX};
   for (unsigned active = 0; active < 2; ++active)
   for (unsigned initial = 0; initial < 2; ++initial)
   for (unsigned core = 0; core < 8; ++core)
   for (unsigned desc = 0; desc < 8; ++desc) {
      struct quasar_gpu_encoding result = quasar_gpu_encoding(103, 110, initial, active,
                                                              requests[core], requests[desc]);
      bool expected_core = initial;
      if (active && requests[core] == 0) expected_core = false;
      if (active && requests[core] == 11) expected_core = true;
      assert(result.modern_core == expected_core);
      if (active && requests[desc] == 10) assert(result.descriptor_level == 103);
      else if (active && requests[desc] == 11) assert(result.descriptor_level == 110);
      else assert(result.descriptor_level == (expected_core ? 110u : 103u));
      ++configurations;
   }
   for (unsigned initial = 0; initial < 2; ++initial)
   for (unsigned request = 0; request < 8; ++request) {
      bool result = quasar_gpu_bool_override(initial, requests[request]);
      assert(result == (requests[request] == 0 ? false : requests[request] == 1 ? true : initial));
   }
   const enum quasar_nsa_boundary boundaries[8] = {
      QUASAR_NSA_KEEP, QUASAR_NSA_KEEP, QUASAR_NSA_KEEP, QUASAR_NSA_KEEP,
      QUASAR_NSA_KEEP, QUASAR_NSA_KEEP, QUASAR_NSA_PAD, QUASAR_NSA_CONSUME};
   for (unsigned input = 0; input < 8; ++input)
      assert(quasar_gpu_nsa_boundary(input & 4, input & 2, input & 1) == boundaries[input]);
   assert(quasar_gpu_legacy_cache_flags(false, 1, 4) == 5);
   assert(quasar_gpu_legacy_cache_flags(true, 1, 4) == 1);
   uint32_t random = 0x12345678;
   for (unsigned sample = 0; sample < 4; ++sample)
   for (unsigned fragment = 0; fragment <= sample; ++fragment)
   for (unsigned force = 0; force < 2; ++force)
   for (unsigned test = 0; test < 1024; ++test) {
      random ^= random << 13; random ^= random >> 17; random ^= random << 5;
      uint32_t mgfx = quasar_gpu_msaa_attribute(random, QUASAR_MSAA_MGFX2, sample, fragment, force);
      uint32_t modern = quasar_gpu_msaa_attribute(random, QUASAR_MSAA_HYBRID, sample, fragment, force);
      assert((mgfx & 0xfff00000) == (random & 0xfff00000));
      assert((modern & 0xfff00000) == (random & 0xfff00000));
      assert((mgfx & 0xfffff) == (sample | (fragment << 3)));
      assert((modern & 0xfffff) == (S_028C74_NUM_FRAGMENTS_GFX11(fragment) |
                                  S_028C74_FORCE_DST_ALPHA_1_GFX11(force) | 0x10));
      assert(quasar_gpu_msaa_attribute(random, QUASAR_MSAA_STANDARD, sample, fragment, force) == random);
      ++attributes;
   }
   for (unsigned hybrid = 0; hybrid < 2; ++hybrid)
   for (unsigned mgfx = 0; mgfx < 2; ++mgfx)
   for (unsigned samples = 1; samples <= 8; samples *= 2) {
      enum quasar_msaa_layout mode = quasar_gpu_msaa_layout(hybrid, mgfx, samples);
      assert(mode == (samples == 1 ? QUASAR_MSAA_STANDARD : mgfx ? QUASAR_MSAA_MGFX2 : hybrid ? QUASAR_MSAA_HYBRID : QUASAR_MSAA_STANDARD));
      for (unsigned fmask = 0; fmask < 2; ++fmask) {
         uint32_t words[8] = {1,2,3,4,5,6,7,8};
         quasar_gpu_msaa_descriptor(words, hybrid, samples, fmask);
         for (unsigned i = 0; i < 6; ++i) assert(words[i] == i + 1);
         if (hybrid && samples > 1 && fmask) assert(words[6] == 0x402 && words[7] == 0);
         else assert(words[6] == 7 && words[7] == 8);
      }
   }
   const VkFormatFeatureFlags2 allowed = VK_FORMAT_FEATURE_2_SAMPLED_IMAGE_BIT |
      VK_FORMAT_FEATURE_2_SAMPLED_IMAGE_FILTER_LINEAR_BIT | VK_FORMAT_FEATURE_2_TRANSFER_SRC_BIT |
      VK_FORMAT_FEATURE_2_TRANSFER_DST_BIT | VK_FORMAT_FEATURE_2_BLIT_SRC_BIT;
   for (unsigned format = VK_FORMAT_BC1_RGB_UNORM_BLOCK; format <= VK_FORMAT_ASTC_12x12_SRGB_BLOCK; ++format)
   for (unsigned fallback = 0; fallback < 2; ++fallback)
   for (unsigned emulate = 0; emulate < 2; ++emulate)
   for (unsigned bit = 0; bit < 64; ++bit) {
      VkFormatFeatureFlags2 flag = UINT64_C(1) << bit;
      struct quasar_format_features result = quasar_bc_capabilities((VkFormat)format, fallback, emulate,
         (struct quasar_format_features){flag, flag, flag});
      bool bc = format >= VK_FORMAT_BC4_UNORM_BLOCK && format <= VK_FORMAT_BC7_SRGB_BLOCK;
      if (fallback && bc) {
         assert(result.linear == 0 && result.buffer == 0);
         assert(result.optimal == (emulate ? flag & allowed : 0));
      } else assert(result.linear == flag && result.optimal == flag && result.buffer == flag);
      ++capabilities;
   }
   for (unsigned options = 0; options < 4; ++options) {
      assert(quasar_bc_carrier(VK_FORMAT_BC4_UNORM_BLOCK, options & 1, options & 2) == VK_FORMAT_R8_UNORM);
      assert(quasar_bc_carrier(VK_FORMAT_BC5_UNORM_BLOCK, options & 1, options & 2) ==
             (options & 1 ? VK_FORMAT_ASTC_4x4_UNORM_BLOCK : VK_FORMAT_R8G8_UNORM));
      assert(quasar_bc_carrier(VK_FORMAT_BC7_SRGB_BLOCK, options & 1, options & 2) ==
             (options ? VK_FORMAT_ASTC_4x4_SRGB_BLOCK : VK_FORMAT_R8G8B8A8_SRGB));
   }
   assert(quasar_texture_native(VK_FORMAT_ASTC_8x8_UNORM_BLOCK, true, false));
   assert(!quasar_texture_native(VK_FORMAT_ASTC_6x6_UNORM_BLOCK, true, false));
   assert(!quasar_texture_native(VK_FORMAT_ASTC_8x8_UNORM_BLOCK, false, true));
   for (unsigned format = VK_FORMAT_UNDEFINED; format <= VK_FORMAT_ASTC_12x12_SRGB_BLOCK + 1; ++format) {
      bool astc_ldr = format >= VK_FORMAT_ASTC_4x4_UNORM_BLOCK && format <= VK_FORMAT_ASTC_12x12_SRGB_BLOCK;
      assert(quasar_texture_native((VkFormat)format, 2, false) == astc_ldr);
      assert(!quasar_texture_native((VkFormat)format, 0, false));
   }
   assert(!quasar_texture_native(VK_FORMAT_ASTC_4x4_SFLOAT_BLOCK, 2, false));
   assert(!quasar_texture_native(VK_FORMAT_ASTC_12x12_SFLOAT_BLOCK, 2, false));
   for (unsigned format = VK_FORMAT_ETC2_R8G8B8_UNORM_BLOCK; format <= VK_FORMAT_EAC_R11G11_SNORM_BLOCK; ++format)
      assert(quasar_texture_native((VkFormat)format, false, true));
   printf("PASS gpu_policy configurations=%u attributes=%u capability_bits=%u nsa_boundaries=8 descriptor_guards=PASS format_targets=PASS\n",
          configurations, attributes, capabilities);
   printf("PASS descriptor_lod field_combinations=%u\n", lod_fields);
}
