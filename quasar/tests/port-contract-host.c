/* SPDX-License-Identifier: MIT */
#include "quasar_bc_layout.h"
#include "quasar_bc_format.h"
#include "quasar_device_contract.h"
#undef NDEBUG
#include <assert.h>
#include <stdio.h>

static unsigned
sample(VkComponentSwizzle swizzle, unsigned identity, const unsigned rgba[4])
{
   if (swizzle == VK_COMPONENT_SWIZZLE_ZERO) return 0;
   if (swizzle == VK_COMPONENT_SWIZZLE_ONE) return 255;
   return rgba[swizzle == VK_COMPONENT_SWIZZLE_IDENTITY ? identity : swizzle - VK_COMPONENT_SWIZZLE_R];
}

int main(void)
{
   unsigned mappings = 0, addresses = 0, mutations = 0;
   for (unsigned type = 0; type < 3; ++type) {
      for (unsigned native = 0; native < 2; ++native) {
         assert(quasar_bc_preferred_storage(VK_FORMAT_BC4_UNORM_BLOCK, type, native) == VK_FORMAT_BC3_UNORM_BLOCK);
         assert(quasar_bc_preferred_storage(VK_FORMAT_BC4_SNORM_BLOCK, type, native) == VK_FORMAT_UNDEFINED);
         assert(quasar_bc_preferred_storage(VK_FORMAT_BC5_UNORM_BLOCK, type, native) ==
                (native && type != VK_IMAGE_TYPE_1D ? VK_FORMAT_ASTC_4x4_UNORM_BLOCK : VK_FORMAT_UNDEFINED));
         assert(quasar_bc_preferred_storage(VK_FORMAT_BC5_SNORM_BLOCK, type, native) == VK_FORMAT_UNDEFINED);
         assert(quasar_bc_preferred_storage(VK_FORMAT_BC7_UNORM_BLOCK, type, native) ==
                (native && type != VK_IMAGE_TYPE_1D ? VK_FORMAT_ASTC_4x4_UNORM_BLOCK : VK_FORMAT_UNDEFINED));
         assert(quasar_bc_preferred_storage(VK_FORMAT_BC7_SRGB_BLOCK, type, native) ==
                (native && type != VK_IMAGE_TYPE_1D ? VK_FORMAT_ASTC_4x4_SRGB_BLOCK : VK_FORMAT_UNDEFINED));
         assert(quasar_bc_preferred_storage(VK_FORMAT_BC6H_SFLOAT_BLOCK, type, native) == VK_FORMAT_UNDEFINED);
         assert(quasar_bc_preferred_storage(VK_FORMAT_BC6H_UFLOAT_BLOCK, type, native) == VK_FORMAT_UNDEFINED);
      }
   }
   assert(!quasar_bc6h_split_size_eligible(0, 4096));
   assert(!quasar_bc6h_split_size_eligible(63, 64));
   assert(quasar_bc6h_split_size_eligible(64, 64));
   assert(quasar_bc6h_split_size_eligible(UINT32_MAX, UINT32_MAX));
   const unsigned logical[4] = {73, 0, 0, 255}, carrier[4] = {29, 41, 97, 73};
   for (unsigned r = 0; r < 7; ++r)
   for (unsigned g = 0; g < 7; ++g)
   for (unsigned b = 0; b < 7; ++b)
   for (unsigned a = 0; a < 7; ++a) {
      VkComponentMapping app = {r, g, b, a};
      VkComponentMapping result = quasar_bc_view_mapping(VK_FORMAT_BC4_UNORM_BLOCK, VK_FORMAT_BC3_UNORM_BLOCK, app);
      VkComponentSwizzle in[4] = {app.r, app.g, app.b, app.a}, out[4] = {result.r, result.g, result.b, result.a};
      for (unsigned c = 0; c < 4; ++c) assert(sample(in[c], c, logical) == sample(out[c], c, carrier));
      const unsigned rgba[4] = {73, 41, 97, 255}, rg[4] = {73, 41, 0, 255}, blue[4] = {97, 0, 0, 0};
      VkComponentMapping split_rg = quasar_bc6h_split_mapping(app, false);
      VkComponentMapping split_b = quasar_bc6h_split_mapping(app, true);
      VkComponentSwizzle out_rg[] = {split_rg.r, split_rg.g, split_rg.b, split_rg.a};
      VkComponentSwizzle out_b[] = {split_b.r, split_b.g, split_b.b, split_b.a};
      for (unsigned c = 0; c < 4; ++c)
         assert(sample(in[c], c, rgba) == (sample(out_rg[c], c, rg) | sample(out_b[c], c, blue)));
      VkComponentMapping untouched = quasar_bc_view_mapping(VK_FORMAT_BC4_UNORM_BLOCK, VK_FORMAT_R8_UNORM, app);
      assert(untouched.r == app.r && untouched.g == app.g && untouched.b == app.b && untouched.a == app.a);
      ++mappings;
   }
   for (unsigned flags = 0; flags < 8; ++flags) {
      assert(quasar_bc_alias_format(VK_FORMAT_BC5_UNORM_BLOCK, VK_FORMAT_EAC_R11G11_UNORM_BLOCK, flags & 1, flags & 2, flags & 4) == !!(flags & 1));
      assert(quasar_bc_alias_format(VK_FORMAT_BC7_SRGB_BLOCK, VK_FORMAT_BC3_SRGB_BLOCK, flags & 1, flags & 2, flags & 4) == !!(flags & 2));
      assert(quasar_bc_alias_format(VK_FORMAT_BC5_UNORM_BLOCK, VK_FORMAT_ASTC_4x4_UNORM_BLOCK, flags & 1, flags & 2, flags & 4) == !!(flags & 4));
      assert(!quasar_bc_alias_format(VK_FORMAT_BC7_UNORM_BLOCK, VK_FORMAT_ASTC_4x4_UNORM_BLOCK, flags & 1, flags & 2, flags & 4));
      assert(!quasar_bc_alias_format(VK_FORMAT_BC7_SRGB_BLOCK, VK_FORMAT_BC3_UNORM_BLOCK, flags & 1, flags & 2, flags & 4));
      assert(!quasar_bc_alias_format(VK_FORMAT_BC5_UNORM_BLOCK, VK_FORMAT_R8G8_UNORM, flags & 1, flags & 2, flags & 4));
   }
   uint64_t offsets[16] = {0, 2048, 3072}; uint32_t pitches[16] = {64, 32, 16};
   struct quasar_bc_layout layout = {.allocation=8192, .surface=8192, .slice=4096, .block_bytes=16,
      .block_width=4, .block_height=4, .alignment=12, .swizzle=3, .pitch=64, .height=32,
      .levels=16, .mip_offsets=offsets, .mip_pitches=pitches};
   assert(quasar_bc_layout_equal(&layout, &layout));
   for (unsigned field = 0; field < 12; ++field) {
      struct quasar_bc_layout other = layout;
      switch (field) {
      case 0: ++other.allocation; break; case 1: ++other.surface; break;
      case 2: ++other.slice; break; case 3: ++other.block_bytes; break;
      case 4: ++other.block_width; break; case 5: ++other.block_height; break;
      case 6: ++other.alignment; break; case 7: ++other.swizzle; break;
      case 8: ++other.pitch; break; case 9: ++other.height; break;
      case 10: other.linear = true; break; case 11: --other.levels; break;
      }
      assert(!quasar_bc_layout_equal(&layout, &other)); ++mutations;
   }
   for (unsigned level = 0; level < 16; ++level) {
      uint64_t changed_offsets[16]; uint32_t changed_pitches[16];
      memcpy(changed_offsets, offsets, sizeof(offsets)); memcpy(changed_pitches, pitches, sizeof(pitches));
      struct quasar_bc_layout other = layout;
      other.mip_offsets = changed_offsets; other.mip_pitches = changed_pitches;
      ++changed_offsets[level]; assert(!quasar_bc_layout_equal(&layout, &other));
      --changed_offsets[level]; ++changed_pitches[level]; assert(!quasar_bc_layout_equal(&layout, &other));
      mutations += 2;
   }
   assert(quasar_soc_identify(0x73a0, 0x02600200, NULL) == QUASAR_SOC_940);
   assert(quasar_soc_identify(0x73a0, 0, "s5e9945") == QUASAR_SOC_940);
   assert(quasar_soc_identify(0x73a0, 0x00600201, NULL) == QUASAR_SOC_920);
   assert(quasar_soc_identify(0x73a0, 0x01300100, NULL) == QUASAR_SOC_530);
   assert(quasar_soc_identify(0x73a0, 0x03300100, NULL) == QUASAR_SOC_550);
   assert(quasar_soc_identify(0x73a0, 0x03600200, NULL) == QUASAR_SOC_950);
   assert(quasar_soc_identify(0x73a0, 0x04600200, NULL) == QUASAR_SOC_960);
   assert(quasar_soc_identify(0x73a0, 0, "s5e8865") == QUASAR_SOC_550);
   assert(quasar_soc_identify(0x73a0, 0, "s5e9955") == QUASAR_SOC_950);
   assert(quasar_soc_identify(0x73a0, 0, "s5e9965") == QUASAR_SOC_960);
   assert(quasar_soc_identify(0x73a0, 0x01600000, NULL) == QUASAR_SOC_SGPU_UNKNOWN);
   assert(quasar_soc_identify(0x744c, 0x02600200, "s5e9945") == QUASAR_SOC_OTHER);
   const uint32_t upper[] = {0, 1, 0xffff, 0xffffffff};
   const uint64_t low[] = {0, 1, 4095, 0xffffefff, 0xfffff000, 0xffffffff};
   const uint64_t sizes[] = {0, 1, 4096, 0x100000000ull, UINT64_MAX};
   for (unsigned u = 0; u < 4; ++u)
   for (unsigned l = 0; l < 6; ++l)
   for (unsigned z = 0; z < 5; ++z) {
      uint64_t address = ((uint64_t)upper[u] << 32) | low[l];
      bool expected = sizes[z] <= 0x100000000ull - low[l];
      assert(quasar_va32_contains(address, sizes[z], upper[u]) == expected);
      assert(!quasar_va32_contains(address, sizes[z], upper[u] ^ 1));
      ++addresses;
   }
   for (unsigned domain = 0; domain < 16; ++domain) {
      assert(quasar_memory_domain(domain, true, 4, 8) == domain);
      unsigned mapped = quasar_memory_domain(domain, false, 4, 8);
      assert(!(mapped & 4)); assert((mapped & ~12u) == (domain & ~12u));
      assert((mapped & 8) == ((domain & 12) ? 8u : 0u));
   }
   for (unsigned dedicated = 0; dedicated < 2; ++dedicated)
   for (unsigned visible = 0; visible < 2; ++visible) {
      struct quasar_memory_contract gpu = quasar_device_memory(0x73a0, dedicated, visible, 128, 8192);
      assert(!gpu.expose_vram && gpu.largest_heap_kb == 8192);
      gpu = quasar_device_memory(0x744c, dedicated, visible, 128, 8192);
      assert(gpu.expose_vram == !!visible && gpu.largest_heap_kb == (dedicated ? 128u : 8192u));
   }
   assert(quasar_bo_residency(false, false) == QUASAR_BO_SUBMIT);
   assert(quasar_bo_residency(false, true) == QUASAR_BO_KERNEL);
   assert(quasar_bo_residency(true, true) == QUASAR_BO_VIRTUAL);
   for (unsigned soc = QUASAR_SOC_OTHER; soc <= QUASAR_SOC_SGPU_UNKNOWN; ++soc) {
      assert(!quasar_import_kernel_resident((enum quasar_soc)soc, false));
      assert(quasar_import_kernel_resident((enum quasar_soc)soc, true));
   }
   assert(quasar_isa_level(103, 110, true) == 110 && quasar_isa_level(103, 110, false) == 103);
   assert(quasar_image_needs_metadata(103, 90, 120, 0, false));
   assert(!quasar_image_needs_metadata(103, 90, 120, 0, true));
   assert(!quasar_image_needs_metadata(103, 90, 120, 1, false));
   printf("PASS port_contract mappings=%u address_ranges=%u layout_mutations=%u\n", mappings, addresses, mutations);
}
