/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "quasar_bc_format.h"

enum { AC_XCLIPSE_530 = 530, AC_XCLIPSE_540 = 540, AC_XCLIPSE_920 = 920, AC_XCLIPSE_940 = 940 };
struct radv_physical_device {
   struct { unsigned xclipse_model; bool xclipse_astc_ldr; } info;
   bool xclipse_native_astc, xclipse_bc7_astc8, xclipse_bc7_astc_only;
   bool xclipse_bc_astc, xclipse_bc5_astc_3d, xclipse_bc6h_rgb9e5;
   unsigned xclipse_bc7_astc_block;
};

static const char *option;
static int value;
static bool quasar_ram_enabled(void) { return false; }
static bool quasar_bcn_memory_profile_explicit(void)
{
   return option && !strcmp(option, "QUASAR_ASTC_12") && value == 1;
}
static int
quasar_cached_integer(const char *name, const char *property, int base, int fallback)
{
   (void)property;
   (void)base;
   return option && !strcmp(option, name) ? value : fallback;
}
bool radv_xclipse_is_native_astc(const struct radv_physical_device *, VkFormat);
#include "astc_policy_actual.h"

int main(void)
{
   unsigned cases = 0;
   const unsigned models[] = {530, 540, 920, 940};
   for (unsigned m = 0; m < 4; ++m) {
      for (unsigned native = 0; native < 2; ++native) {
         struct radv_physical_device p = {.info.xclipse_model = models[m], .xclipse_native_astc = native,
            .xclipse_bc_astc = true, .xclipse_bc5_astc_3d = true};
         for (unsigned type = 0; type < 3; ++type) {
            assert(radv_bc_target_format(&p, VK_FORMAT_BC4_UNORM_BLOCK, type) == VK_FORMAT_BC3_UNORM_BLOCK);
            ++cases;
            assert((radv_bc_target_format(&p, VK_FORMAT_BC5_UNORM_BLOCK, type) ==
                    VK_FORMAT_ASTC_4x4_UNORM_BLOCK) == (native && type != VK_IMAGE_TYPE_1D));
            assert(radv_bc_target_format(&p, VK_FORMAT_BC5_SNORM_BLOCK, type) != VK_FORMAT_ASTC_4x4_UNORM_BLOCK);
            cases += 2;
            for (unsigned srgb = 0; srgb < 2; ++srgb) {
               VkFormat source = srgb ? VK_FORMAT_BC7_SRGB_BLOCK : VK_FORMAT_BC7_UNORM_BLOCK;
               VkFormat astc = srgb ? VK_FORMAT_ASTC_4x4_SRGB_BLOCK : VK_FORMAT_ASTC_4x4_UNORM_BLOCK;
               bool supported = native && type != VK_IMAGE_TYPE_1D;
               VkFormat result = radv_bc_target_format(&p, source, type);
               assert((result == astc) == supported);
               ++cases;
            }
         }
      }
   }
   struct radv_physical_device p = {.info.xclipse_model = AC_XCLIPSE_940, .xclipse_native_astc = true};
   option = "QUASAR_940_BCN_EXACT"; value = 1;
   assert(radv_bc_target_format(&p, VK_FORMAT_BC7_UNORM_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_R8G8B8A8_UNORM);
   assert(radv_bc_target_format(&p, VK_FORMAT_BC4_UNORM_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_R8_UNORM);
   option = "QUASAR_BCN_COMPRESSED"; value = 0;
   assert(radv_bc_target_format(&p, VK_FORMAT_BC7_SRGB_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_R8G8B8A8_SRGB);
   assert(radv_bc_target_format(&p, VK_FORMAT_BC4_UNORM_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_R8_UNORM);
   option = "QUASAR_BC7_ASTC4"; value = 0;
   assert(radv_bc_target_format(&p, VK_FORMAT_BC7_UNORM_BLOCK, VK_IMAGE_TYPE_2D) != VK_FORMAT_ASTC_4x4_UNORM_BLOCK);
   option = "QUASAR_BC7_BC3"; value = 1;
   for (unsigned m = 0; m < 4; ++m) {
      p.info.xclipse_model = models[m];
      assert(radv_bc_target_format(&p, VK_FORMAT_BC7_UNORM_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_BC3_UNORM_BLOCK);
      assert(radv_bc_target_format(&p, VK_FORMAT_BC7_SRGB_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_BC3_SRGB_BLOCK);
      cases += 2;
   }
   p.info.xclipse_model = AC_XCLIPSE_940;
   p.xclipse_bc7_astc8 = true;
   p.xclipse_bc7_astc_block = 8;
   option = "QUASAR_BC7_BC3"; value = 1;
   assert(radv_bc_target_format(&p, VK_FORMAT_BC7_UNORM_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_ASTC_8x8_UNORM_BLOCK);
   option = "QUASAR_940_BCN_EXACT"; value = 1;
   assert(radv_bc_target_format(&p, VK_FORMAT_BC7_UNORM_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_R8G8B8A8_UNORM);
   p.xclipse_bc7_astc8 = false;
   option = "QUASAR_BCN_COMPRESSED"; value = 0;
   p.xclipse_bc_astc = true;
   assert(radv_bc_target_format(&p, VK_FORMAT_BC5_UNORM_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_R8G8_UNORM);
   option = NULL;
   p.xclipse_bc5_astc_3d = false;
   assert(radv_bc_target_format(&p, VK_FORMAT_BC5_UNORM_BLOCK, VK_IMAGE_TYPE_3D) != VK_FORMAT_ASTC_4x4_UNORM_BLOCK);
   option = "QUASAR_ASTC_12"; value = 1;
   assert(radv_bc_target_format(&p, VK_FORMAT_BC7_UNORM_BLOCK, VK_IMAGE_TYPE_2D) != VK_FORMAT_ASTC_4x4_UNORM_BLOCK);
   p.info.xclipse_model = AC_XCLIPSE_530;
   option = "QUASAR_530_BCN_EXACT"; value = 1;
   assert(radv_bc_target_format(&p, VK_FORMAT_BC5_UNORM_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_R8G8_UNORM);
   assert(radv_bc_target_format(&p, VK_FORMAT_BC7_UNORM_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_R8G8B8A8_UNORM);
   printf("PASS bcn_default_policy cases=%u overrides=8 gpu_tested=0\n", cases);
   return 0;
}
