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
assert '"QUASAR_BC7_ASTC_ONLY", "debug.quasar_bc7_astc_only", 10, 1' in physical_device
assert '"QUASAR_BC7_ASTC_BLOCK", "debug.quasar_bc7_astc_block", 10, 4' in physical_device
assert '"QUASAR_BC6H_RGB9E5", "debug.quasar_bc6h_rgb9e5", 10, 1' in physical_device
begin = text.index('VkFormat\nradv_bc_target_format(')
opening = text.index('{', begin)
end, depth = opening + 1, 1
while depth:
    depth += (text[end] == '{') - (text[end] == '}')
    end += 1
emulation_begin = text.index('VkFormat\nradv_bc_emulation_format(')
emulation_end = text.index('\n\nVkFormat\nradv_bc_target_format(', emulation_begin)
body = text[emulation_begin:emulation_end] + '\n\n' + text[begin:end]
source = r'''
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "quasar_bc_format.h"
#include "quasar_bc_layout.h"
#include "quasar_options.h"
static const char *option;
static int value;
int quasar_cached_integer(const char *name, const char *property, int base, int fallback) {
   (void)property; (void)base;
   return option && !strcmp(name, option) ? value : fallback;
}
enum { AC_XCLIPSE_530 = 530, AC_XCLIPSE_540 = 540, AC_XCLIPSE_920 = 920, AC_XCLIPSE_940 = 940 };
struct radv_physical_device {
   struct { unsigned xclipse_model; } info;
   bool xclipse_bc7_astc_only, xclipse_bc7_astc8, xclipse_bc_astc, xclipse_bc5_astc_3d;
   bool xclipse_bc6h_rgb9e5, native_astc;
   unsigned xclipse_bc7_astc_block;
};
static bool radv_xclipse_is_native_astc(const struct radv_physical_device *p, VkFormat f) {
   if (p->info.xclipse_model == AC_XCLIPSE_530 || p->info.xclipse_model == AC_XCLIPSE_540 ||
       p->info.xclipse_model == AC_XCLIPSE_920)
      return p->native_astc && (f == VK_FORMAT_ASTC_4x4_UNORM_BLOCK || f == VK_FORMAT_ASTC_4x4_SRGB_BLOCK);
   return quasar_texture_native(f, p->native_astc, false) ||
      (p->native_astc && p->xclipse_bc7_astc_only && p->xclipse_bc7_astc_block == 12 &&
       (f == VK_FORMAT_ASTC_12x12_UNORM_BLOCK || f == VK_FORMAT_ASTC_12x12_SRGB_BLOCK));
}
@BODY@
int main(void) {
   const unsigned models[] = {530, 540, 920, 940};
   unsigned cases = 0;
   for (unsigned i = 0; i < 4; ++i) {
      struct radv_physical_device p = {.info.xclipse_model = models[i], .native_astc = true};
      assert(radv_bc_target_format(&p, VK_FORMAT_BC4_UNORM_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_BC3_UNORM_BLOCK);
      assert(radv_bc_target_format(&p, VK_FORMAT_BC7_UNORM_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_ASTC_4x4_UNORM_BLOCK);
      assert(radv_bc_target_format(&p, VK_FORMAT_BC7_SRGB_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_ASTC_4x4_SRGB_BLOCK);
      cases += 3;
      p.native_astc = false;
      assert(radv_bc_target_format(&p, VK_FORMAT_BC7_UNORM_BLOCK, VK_IMAGE_TYPE_2D) != VK_FORMAT_ASTC_4x4_UNORM_BLOCK);
      cases++;
   }
   /* Exercise the complete default selector across models, image types,
    * native format capabilities and explicit memory-profile fixtures. */
   for (unsigned m = 0; m < 4; ++m)
   for (unsigned bits = 0; bits < 128; ++bits)
   for (unsigned type = VK_IMAGE_TYPE_1D; type <= VK_IMAGE_TYPE_3D; ++type)
   for (unsigned f = VK_FORMAT_BC4_UNORM_BLOCK; f <= VK_FORMAT_BC7_SRGB_BLOCK; ++f) {
      struct radv_physical_device q = {
         .info.xclipse_model = models[m], .native_astc = !!(bits & 1),
         .xclipse_bc7_astc8 = !!(bits & 2), .xclipse_bc7_astc_only = !!(bits & 4),
         .xclipse_bc_astc = !!(bits & 8), .xclipse_bc5_astc_3d = !!(bits & 16),
         .xclipse_bc6h_rgb9e5 = !!(bits & 32), .xclipse_bc7_astc_block = bits & 64 ? 12 : 8,
      };
      VkFormat format = (VkFormat)f;
      bool bc7 = format == VK_FORMAT_BC7_UNORM_BLOCK || format == VK_FORMAT_BC7_SRGB_BLOCK;
      bool srgb = format == VK_FORMAT_BC7_SRGB_BLOCK;
      VkFormat expected = quasar_bc_decoded_format(format);
      if (format == VK_FORMAT_BC4_UNORM_BLOCK) {
         expected = VK_FORMAT_BC3_UNORM_BLOCK;
      } else if (format == VK_FORMAT_BC5_UNORM_BLOCK && q.xclipse_bc_astc && q.native_astc &&
                 (type == VK_IMAGE_TYPE_2D || (type == VK_IMAGE_TYPE_3D && q.xclipse_bc5_astc_3d))) {
         expected = VK_FORMAT_ASTC_4x4_UNORM_BLOCK;
      } else if (bc7 && !q.xclipse_bc7_astc8 && type != VK_IMAGE_TYPE_1D && q.native_astc) {
         expected = srgb ? VK_FORMAT_ASTC_4x4_SRGB_BLOCK : VK_FORMAT_ASTC_4x4_UNORM_BLOCK;
      } else if (q.info.xclipse_model != AC_XCLIPSE_530) {
         if (bc7) {
            expected = q.info.xclipse_model == AC_XCLIPSE_940 ?
               (srgb ? VK_FORMAT_BC3_SRGB_BLOCK : VK_FORMAT_BC3_UNORM_BLOCK) : expected;
            if (q.xclipse_bc7_astc8 && q.native_astc && q.info.xclipse_model == AC_XCLIPSE_940 &&
                type != VK_IMAGE_TYPE_1D) {
               expected = srgb ? VK_FORMAT_ASTC_8x8_SRGB_BLOCK : VK_FORMAT_ASTC_8x8_UNORM_BLOCK;
               if (q.xclipse_bc7_astc_only && q.xclipse_bc7_astc_block == 12 && type == VK_IMAGE_TYPE_2D)
                  expected = srgb ? VK_FORMAT_ASTC_12x12_SRGB_BLOCK : VK_FORMAT_ASTC_12x12_UNORM_BLOCK;
            }
         } else if (format == VK_FORMAT_BC5_UNORM_BLOCK && q.xclipse_bc_astc && q.native_astc &&
                    (type == VK_IMAGE_TYPE_2D || (type == VK_IMAGE_TYPE_3D && q.xclipse_bc5_astc_3d))) {
            expected = VK_FORMAT_ASTC_4x4_UNORM_BLOCK;
         } else if (format == VK_FORMAT_BC6H_UFLOAT_BLOCK && q.xclipse_bc6h_rgb9e5) {
            expected = VK_FORMAT_E5B9G9R9_UFLOAT_PACK32;
         }
      }
      assert(radv_bc_target_format(&q, format, (VkImageType)type) == expected);
      ++cases;
   }
   struct radv_physical_device p = {.info.xclipse_model = 940, .native_astc = true};
   option = "QUASAR_940_BCN_EXACT"; value = 1;
   assert(radv_bc_target_format(&p, VK_FORMAT_BC7_UNORM_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_R8G8B8A8_UNORM);
   assert(radv_bc_target_format(&p, VK_FORMAT_BC4_UNORM_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_R8_UNORM);
   option = "QUASAR_BCN_COMPRESSED"; value = 0;
   assert(radv_bc_target_format(&p, VK_FORMAT_BC7_SRGB_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_R8G8B8A8_SRGB);
   assert(radv_bc_target_format(&p, VK_FORMAT_BC4_UNORM_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_R8_UNORM);
   value = 2;
   assert(radv_bc_target_format(&p, VK_FORMAT_BC4_UNORM_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_EAC_R11_UNORM_BLOCK);
   option = "QUASAR_BC7_ASTC4"; value = 0;
   assert(radv_bc_target_format(&p, VK_FORMAT_BC7_UNORM_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_BC3_UNORM_BLOCK);
   option = NULL;
   assert(quasar_bc7_astc_format(VK_FORMAT_BC7_UNORM_BLOCK, 4) == VK_FORMAT_ASTC_4x4_UNORM_BLOCK);
   assert(quasar_bc7_astc_format(VK_FORMAT_BC7_SRGB_BLOCK, 4) == VK_FORMAT_ASTC_4x4_SRGB_BLOCK);
   p.xclipse_bc6h_rgb9e5 = true;
   assert(radv_bc_target_format(&p, VK_FORMAT_BC6H_UFLOAT_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_E5B9G9R9_UFLOAT_PACK32);
   assert(radv_bc_target_format(&p, VK_FORMAT_BC6H_SFLOAT_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_R16G16B16A16_SFLOAT);
   option = "QUASAR_940_BCN_EXACT"; value = 1;
   assert(radv_bc_target_format(&p, VK_FORMAT_BC6H_UFLOAT_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_R16G16B16A16_SFLOAT);
   option = NULL;
   p.xclipse_bc7_astc8 = p.xclipse_bc7_astc_only = true;
   p.xclipse_bc7_astc_block = 12;
   assert(radv_bc_target_format(&p, VK_FORMAT_BC7_UNORM_BLOCK, VK_IMAGE_TYPE_2D) == VK_FORMAT_ASTC_12x12_UNORM_BLOCK);
   assert(radv_bc_target_format(&p, VK_FORMAT_BC7_UNORM_BLOCK, VK_IMAGE_TYPE_3D) == VK_FORMAT_ASTC_8x8_UNORM_BLOCK);
   assert(quasar_bc_decoded_format(VK_FORMAT_BC6H_UFLOAT_BLOCK) == VK_FORMAT_R16G16B16A16_SFLOAT);
   assert(quasar_bc_decoded_format(VK_FORMAT_BC6H_SFLOAT_BLOCK) == VK_FORMAT_R16G16B16A16_SFLOAT);
   printf("bc7_default_policy=PASS cases=%u overrides=9\n", cases);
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
files = [name, 'quasar/include/quasar_bc_layout.h', 'quasar/include/quasar_bc_format.h', 'quasar/include/quasar_options.h',
         'mesa/src/amd/vulkan/radv_physical_device.c', 'quasar/scripts/test-bc7-default-policy.py']
result = {'status': 'PASS', 'result': run.stdout.strip(), 'gpu_tested': False,
          'execution': 'Android arm64 device' if a.cc else 'host',
          'scope': 'Actual target selector with capability fixtures; no game shader or GPU sampling is executed.',
          'source_lf_sha256': {n: hashlib.sha256((root / n).read_bytes().replace(b'\r\n', b'\n')).hexdigest() for n in files}}
(out / 'results.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
print(run.stdout.strip())
