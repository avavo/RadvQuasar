#include <stdio.h>
#include <stdbool.h>
#include <vulkan/vulkan_core.h>
struct radv_physical_device { bool xclipse_bc_astc, xclipse_native_astc; };
#include "astc_policy_actual.h"

int main(void)
{
    const VkFormat source[] = {VK_FORMAT_BC1_RGBA_UNORM_BLOCK, VK_FORMAT_BC3_UNORM_BLOCK,
        VK_FORMAT_BC4_UNORM_BLOCK, VK_FORMAT_BC4_SNORM_BLOCK, VK_FORMAT_BC5_UNORM_BLOCK,
        VK_FORMAT_BC5_SNORM_BLOCK, VK_FORMAT_BC6H_UFLOAT_BLOCK, VK_FORMAT_BC6H_SFLOAT_BLOCK,
        VK_FORMAT_BC7_UNORM_BLOCK, VK_FORMAT_BC7_SRGB_BLOCK};
    const VkFormat fallback[] = {VK_FORMAT_UNDEFINED, VK_FORMAT_UNDEFINED, VK_FORMAT_R8_UNORM,
        VK_FORMAT_R8_SNORM, VK_FORMAT_R8G8_UNORM, VK_FORMAT_R8G8_SNORM,
        VK_FORMAT_R16G16B16A16_SFLOAT, VK_FORMAT_R16G16B16A16_SFLOAT,
        VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R8G8B8A8_SRGB};
    unsigned cases = 0, wrong = 0;
    for (unsigned flags = 0; flags < 4; flags++) {
        struct radv_physical_device pdev = {flags & 1, flags & 2};
        for (unsigned type = 0; type < 3; type++) {
            for (unsigned f = 0; f < 10; f++) {
                VkFormat expected = fallback[f];
                if (flags == 3 && type == VK_IMAGE_TYPE_2D && (f == 2 || f == 4 || f == 8 || f == 9))
                    expected = f == 9 ? VK_FORMAT_ASTC_4x4_SRGB_BLOCK : VK_FORMAT_ASTC_4x4_UNORM_BLOCK;
                wrong += radv_bc_target_format(&pdev, source[f], type) != expected;
                cases++;
            }
        }
        for (VkFormat f = VK_FORMAT_ASTC_4x4_UNORM_BLOCK; f <= VK_FORMAT_ASTC_12x12_SRGB_BLOCK; f++) {
            bool expected = (flags & 2) && (f == VK_FORMAT_ASTC_4x4_UNORM_BLOCK || f == VK_FORMAT_ASTC_4x4_SRGB_BLOCK);
            wrong += radv_xclipse_is_native_astc(&pdev, f) != expected;
            cases++;
        }
        wrong += radv_xclipse_is_native_astc(&pdev, VK_FORMAT_ASTC_4x4_SFLOAT_BLOCK);
        cases++;
    }
    for (unsigned dual = 0; dual < 2; dual++) {
        const VkComponentSwizzle semantic[4] = {VK_COMPONENT_SWIZZLE_R,VK_COMPONENT_SWIZZLE_G,VK_COMPONENT_SWIZZLE_B,VK_COMPONENT_SWIZZLE_A};
        const VkComponentSwizzle mapped[4] = {VK_COMPONENT_SWIZZLE_R,dual ? VK_COMPONENT_SWIZZLE_A : VK_COMPONENT_SWIZZLE_ZERO,VK_COMPONENT_SWIZZLE_ZERO,VK_COMPONENT_SWIZZLE_ONE};
        for (unsigned c = 0; c < 4; c++) {
            for (VkComponentSwizzle s = VK_COMPONENT_SWIZZLE_IDENTITY; s <= VK_COMPONENT_SWIZZLE_A; s++) {
                VkComponentSwizzle expected = s;
                if (s == VK_COMPONENT_SWIZZLE_IDENTITY) expected = mapped[c];
                else for (unsigned x = 0; x < 4; x++) if (s == semantic[x]) expected = mapped[x];
                wrong += radv_bc_astc_component(s, semantic[c], dual) != expected;
                cases++;
            }
        }
    }
    printf("astc_policy=%s cases=%u wrong=%u gpu_tested=0\n", wrong ? "FAIL" : "PASS", cases, wrong);
    return wrong ? 1 : 0;
}
