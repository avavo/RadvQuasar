"""Exercise the default BC7 carrier and the opt-in ASTC 12x12 policy."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--output', type=Path, required=True)
p.add_argument('--zig', type=Path)
p.add_argument('--host-cc', type=Path, help='Host C compiler for the selector regression test.')
p.add_argument('--cc', type=Path, help='Optional Android clang for running the selector harness on a device.')
p.add_argument('--adb', type=Path)
p.add_argument('--serial')
a = p.parse_args()
if not a.zig and not a.cc and not a.host_cc:
    p.error('provide --zig, --host-cc or --cc')
if a.cc and (not a.adb or not a.serial):
    p.error('--cc requires --adb and --serial')
root = Path(__file__).resolve().parents[2]
out = a.output.resolve()
out.mkdir(parents=True, exist_ok=False)
name = 'mesa/src/amd/vulkan/radv_formats.c'
text = (root / name).read_text(encoding='utf-8')
physical_device = (root / 'mesa/src/amd/vulkan/radv_physical_device.c').read_text(encoding='utf-8')
assert 'if (quasar_bcn_memory_profile_explicit())' in physical_device
assert 'pdev->xclipse_bc7_astc_only = profile != QUASAR_BCN_PROFILE_FIDELITY;' in physical_device
assert 'pdev->xclipse_bc7_astc_block = profile == QUASAR_BCN_PROFILE_ASTC_12 ? 12 : 8;' in physical_device
assert 'pdev->xclipse_bc7_astc8 = profile != QUASAR_BCN_PROFILE_FIDELITY;' in physical_device
assert '"QUASAR_940_BCN_EXACT", "debug.quasar_940_bcn_exact", 10, 0' in text
assert 'bcn_exact_940' in physical_device
begin = text.index('VkFormat\nradv_bc_target_format(')
opening = text.index('{', begin)
end, depth = opening + 1, 1
while depth:
    depth += (text[end] == '{') - (text[end] == '}')
    end += 1
body = text[begin:end]
source = r'''
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "quasar_bc_format.h"
#include "quasar_bc_layout.h"
#include "quasar_options.h"
static int opt_astc12;
static int exact_override = -1;
int quasar_cached_integer(const char *environment, const char *property, int base, int fallback) {
   (void)property; (void)base;
   if (!strcmp(environment, "QUASAR_ASTC_12")) return opt_astc12;
   if (!strcmp(environment, "QUASAR_940_BCN_EXACT") && exact_override >= 0) return exact_override;
   return fallback;
}
enum { AC_XCLIPSE_OTHER = 0, AC_XCLIPSE_530 = 530, AC_XCLIPSE_540 = 540,
       AC_XCLIPSE_920 = 920, AC_XCLIPSE_940 = 940 };
struct radv_physical_device {
   struct { unsigned xclipse_model; } info;
   bool xclipse_bc7_astc_only, xclipse_bc7_astc8, xclipse_bc7_alias, xclipse_bc_astc;
   bool xclipse_bc5_alias, xclipse_bc5_astc_3d, xclipse_bc6h_rgb9e5;
   bool xclipse_native_astc, native_astc;
   unsigned xclipse_bc7_astc_block;
};
static unsigned mode;
static bool exact_srgb;
static VkFormat radv_bc_emulation_format(VkFormat f) {
   if (mode == 2 && exact_srgb && f == VK_FORMAT_BC7_SRGB_BLOCK)
      return VK_FORMAT_R8G8B8A8_SRGB;
   if ((f == VK_FORMAT_BC7_UNORM_BLOCK || f == VK_FORMAT_BC7_SRGB_BLOCK) &&
       !quasar_cached_integer("QUASAR_BC7_BC3", "debug.quasar_bc7_bc3", 10, 1))
      return quasar_bc_decoded_format(f);
   return quasar_bc_storage(f, mode);
}
static bool radv_xclipse_is_native_astc(const struct radv_physical_device *pdev, VkFormat f) {
   const bool compact12 = pdev->native_astc && pdev->xclipse_bc7_astc_only &&
      pdev->xclipse_bc7_astc_block == 12 &&
      (f == VK_FORMAT_ASTC_12x12_UNORM_BLOCK || f == VK_FORMAT_ASTC_12x12_SRGB_BLOCK);
   return compact12 || quasar_texture_native(f, pdev->native_astc, false);
}
static void apply_memory_profile(struct radv_physical_device *pdev) {
   unsigned profile = quasar_bcn_memory_profile();
   pdev->xclipse_bc7_astc_only = profile != QUASAR_BCN_PROFILE_FIDELITY;
   pdev->xclipse_bc7_astc_block = profile == QUASAR_BCN_PROFILE_ASTC_12 ? 12 : 8;
   pdev->xclipse_bc7_astc8 = profile != QUASAR_BCN_PROFILE_FIDELITY;
}
@BODY@
int main(void) {
   unsigned cases = 0, astc8 = 0, bc3 = 0;
   assert(quasar_bcn_memory_profile() == QUASAR_BCN_PROFILE_FIDELITY);
   assert(!quasar_bcn_memory_profile_explicit());
   mode = 1;
   exact_srgb = false;
   exact_override = -1;
   struct radv_physical_device x940 = {
      .info = {.xclipse_model = AC_XCLIPSE_940}, .native_astc = true,
      .xclipse_bc7_alias = true,
   };
   assert(radv_bc_target_format(&x940, VK_FORMAT_BC7_UNORM_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_BC3_UNORM_BLOCK);
   assert(radv_bc_target_format(&x940, VK_FORMAT_BC7_SRGB_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_BC3_SRGB_BLOCK);
   assert(quasar_bc_alias_format(VK_FORMAT_BC7_UNORM_BLOCK, VK_FORMAT_BC3_UNORM_BLOCK, false,
                                 x940.xclipse_bc7_alias, false));
   exact_override = 1;
   assert(radv_bc_target_format(&x940, VK_FORMAT_BC7_UNORM_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_R8G8B8A8_UNORM);
   assert(!quasar_bc_alias_format(VK_FORMAT_BC7_UNORM_BLOCK,
                                  radv_bc_target_format(&x940, VK_FORMAT_BC7_UNORM_BLOCK, VK_IMAGE_TYPE_2D),
                                  false, x940.xclipse_bc7_alias, false));
   exact_override = 0;
   mode = 2;
   exact_srgb = false;
   struct radv_physical_device profile = {.native_astc = true};
   apply_memory_profile(&profile);
   assert(radv_bc_target_format(&profile, VK_FORMAT_BC7_UNORM_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_BC3_UNORM_BLOCK);
   opt_astc12 = 1;
   assert(quasar_bcn_memory_profile() == QUASAR_BCN_PROFILE_ASTC_12);
   assert(quasar_bcn_memory_profile_explicit());
   apply_memory_profile(&profile);
   assert(radv_bc_target_format(&profile, VK_FORMAT_BC7_UNORM_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_ASTC_12x12_UNORM_BLOCK);
   assert(radv_bc_target_format(&profile, VK_FORMAT_BC4_UNORM_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_EAC_R11_UNORM_BLOCK);
   opt_astc12 = 0;
   assert(!quasar_bcn_memory_profile_explicit());
   for (mode = 0; mode < 4; ++mode)
   for (unsigned bits = 0; bits < 256; ++bits)
   for (unsigned type = VK_IMAGE_TYPE_1D; type <= VK_IMAGE_TYPE_3D; ++type)
   for (unsigned f = VK_FORMAT_BC4_UNORM_BLOCK; f <= VK_FORMAT_BC7_SRGB_BLOCK; ++f) {
      VkFormat format = (VkFormat)f;
      struct radv_physical_device pdev = {
         .info = {.xclipse_model = AC_XCLIPSE_OTHER},
         .xclipse_bc7_astc8 = bits & 1, .xclipse_bc7_alias = bits & 2,
         .xclipse_bc_astc = bits & 4, .xclipse_bc5_astc_3d = bits & 8,
         .xclipse_bc6h_rgb9e5 = bits & 16, .native_astc = bits & 32,
      };
      exact_srgb = bits & 64;
      VkFormat storage = radv_bc_emulation_format(format), expected = storage;
      if (pdev.xclipse_bc6h_rgb9e5 && format == VK_FORMAT_BC6H_UFLOAT_BLOCK)
         expected = VK_FORMAT_E5B9G9R9_UFLOAT_PACK32;
      if (pdev.xclipse_bc_astc && pdev.native_astc && format == VK_FORMAT_BC5_UNORM_BLOCK &&
          (type == VK_IMAGE_TYPE_2D || (type == VK_IMAGE_TYPE_3D && pdev.xclipse_bc5_astc_3d)))
         expected = VK_FORMAT_ASTC_4x4_UNORM_BLOCK;
      if (pdev.xclipse_bc7_astc8 && pdev.native_astc && type != VK_IMAGE_TYPE_1D &&
          (format == VK_FORMAT_BC7_UNORM_BLOCK || format == VK_FORMAT_BC7_SRGB_BLOCK)) {
         expected = format == VK_FORMAT_BC7_UNORM_BLOCK ? VK_FORMAT_ASTC_8x8_UNORM_BLOCK : VK_FORMAT_ASTC_8x8_SRGB_BLOCK;
         ++astc8;
      }
      VkFormat actual = radv_bc_target_format(&pdev, format, (VkImageType)type);
      assert(actual == expected);
      bc3 += actual == VK_FORMAT_BC3_UNORM_BLOCK || actual == VK_FORMAT_BC3_SRGB_BLOCK;
      ++cases;
   }
   assert(cases == 24576 && astc8 == 1024 && bc3 > 0);
   assert(quasar_bc_storage(VK_FORMAT_BC7_UNORM_BLOCK, 1) == VK_FORMAT_BC3_UNORM_BLOCK);
   assert(quasar_bc_storage(VK_FORMAT_BC7_SRGB_BLOCK, 1) == VK_FORMAT_BC3_SRGB_BLOCK);
   assert(quasar_bc_storage(VK_FORMAT_BC7_UNORM_BLOCK, 0) == VK_FORMAT_R8G8B8A8_UNORM);
   assert(quasar_bc_storage(VK_FORMAT_BC6H_UFLOAT_BLOCK, 1) == VK_FORMAT_R16G16B16A16_SFLOAT);
   /* RAM keeps its BC4/BC5 compressed carriers, while BC7 defaults to BC3
    * instead of the visibly lossy ASTC 12x12 path. */
   mode = 2;
   exact_srgb = false;
   struct radv_physical_device ram = {.native_astc = true};
   assert(radv_bc_target_format(&ram, VK_FORMAT_BC7_UNORM_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_BC3_UNORM_BLOCK);
   assert(radv_bc_target_format(&ram, VK_FORMAT_BC7_SRGB_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_BC3_SRGB_BLOCK);
   assert(radv_bc_target_format(&ram, VK_FORMAT_BC4_UNORM_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_EAC_R11_UNORM_BLOCK);
   assert(radv_bc_target_format(&ram, VK_FORMAT_BC5_UNORM_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_EAC_R11G11_UNORM_BLOCK);
   ram.xclipse_bc7_astc8 = true;
   ram.xclipse_bc7_astc_only = true;
   ram.xclipse_bc7_astc_block = 8;
   assert(radv_bc_target_format(&ram, VK_FORMAT_BC7_UNORM_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_ASTC_8x8_UNORM_BLOCK);
   ram.xclipse_bc7_astc_block = 12;
   assert(radv_bc_target_format(&ram, VK_FORMAT_BC7_UNORM_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_ASTC_12x12_UNORM_BLOCK);
   printf("bc7_default_policy=PASS cases=%u astc8_priority=%u bc3=%u\n", cases, astc8, bc3);
   return 0;
}
'''.replace('@BODY@', body)
generated, binary = out / 'selection.c', out / 'selection.exe'
generated.write_text(source, encoding='utf-8', newline='\n')
if a.host_cc:
    subprocess.run([str(a.host_cc), '-std=c11', '-O2', '-UNDEBUG', '-Wall', '-Wextra', '-Werror',
                    '-I' + str(root / 'quasar/include'), '-I' + str(root / 'mesa/include'),
                    str(generated), '-o', str(binary)], check=True)
    run = subprocess.run([str(binary)], capture_output=True, text=True, check=True)
elif a.cc:
    subprocess.run([str(a.cc), '--target=aarch64-linux-android34', '-std=c11', '-O2', '-UNDEBUG',
                    '-Wall', '-Wextra', '-Werror', '-I' + str(root / 'quasar/include'),
                    '-I' + str(root / 'mesa/include'), str(generated), '-o', str(binary)], check=True)
    remote = '/data/local/tmp/quasar-bc7-default-policy'
    adb = [str(a.adb), '-s', a.serial]
    subprocess.run([*adb, 'push', str(binary), remote], check=True, capture_output=True, text=True)
    subprocess.run([*adb, 'shell', 'chmod', '700', remote], check=True, capture_output=True, text=True)
    run = subprocess.run([*adb, 'shell', remote], capture_output=True, text=True)
    if run.returncode:
        raise RuntimeError(run.stdout + run.stderr)
else:
    subprocess.run([str(a.zig), 'cc', '-std=c11', '-O2', '-UNDEBUG', '-Wall', '-Wextra', '-Werror',
                    '-I' + str(root / 'quasar/include'), '-I' + str(root / 'mesa/include'),
                    str(generated), '-o', str(binary)], check=True)
    run = subprocess.run([str(binary)], capture_output=True, text=True, check=True)
files = [name, 'quasar/include/quasar_bc_format.h', 'quasar/include/quasar_options.h',
         'mesa/src/amd/vulkan/radv_physical_device.c', 'quasar/scripts/test-bc7-default-policy.py']
result = {'status': 'PASS', 'result': run.stdout.strip(), 'gpu_tested': False,
          'execution': 'Android arm64 device' if a.cc else 'host',
          'scope': 'Actual target selector with capability fixtures; no game shader or GPU sampling is executed.',
          'source_lf_sha256': {n: hashlib.sha256((root / n).read_bytes().replace(b'\r\n', b'\n')).hexdigest() for n in files}}
(out / 'results.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
print(run.stdout.strip())
