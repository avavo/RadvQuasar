"""Compare BC7 target selection with the earlier revision and cover compact 12x12 storage."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--output', type=Path, required=True)
p.add_argument('--zig', type=Path, required=True)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
out = a.output.resolve()
out.mkdir(parents=True, exist_ok=False)
name = 'mesa/src/amd/vulkan/radv_formats.c'
prior = subprocess.check_output(['git', 'show', '9fa22be4b:' + name], cwd=root).decode()
current = (root / name).read_text(encoding='utf-8')


def body(text, signature):
    begin = text.index(signature)
    opening = text.index('{', begin)
    end, depth = opening + 1, 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[begin:end]


source = r'''
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "quasar_bc_format.h"
#include "quasar_bc_layout.h"
#include "quasar_device_contract.h"
struct radv_physical_device {
   struct { unsigned xclipse_model; } info;
   bool xclipse_bc7_astc8, xclipse_bc7_alias, xclipse_bc_astc;
   bool xclipse_bc5_astc_3d, xclipse_bc6h_rgb9e5, native_astc;
   bool xclipse_bc7_astc_only;
   unsigned xclipse_bc7_astc_block;
};
static unsigned mode;
static bool exact_srgb;
static bool quasar_ram_enabled(void) { return false; }
static bool quasar_bcn_memory_profile_explicit(void) { return false; }
static int quasar_cached_integer(const char *name, const char *property, int base, int fallback) {
   (void)property; (void)base;
   if (!strcmp(name, "QUASAR_BCN_COMPRESSED")) return mode;
   return fallback;
}
static VkFormat radv_bc_emulation_format(VkFormat f) {
   return mode == 2 && exact_srgb && f == VK_FORMAT_BC7_SRGB_BLOCK ?
      VK_FORMAT_R8G8B8A8_SRGB : quasar_bc_storage(f, mode);
}
static bool radv_xclipse_is_native_astc(const struct radv_physical_device *pdev, VkFormat f) {
   const bool compact12 = pdev->native_astc && pdev->xclipse_bc7_astc_only &&
      pdev->xclipse_bc7_astc_block == 12 &&
      (f == VK_FORMAT_ASTC_12x12_UNORM_BLOCK || f == VK_FORMAT_ASTC_12x12_SRGB_BLOCK);
   return compact12 || quasar_texture_native(f, pdev->native_astc, false);
}
@PRIOR@
@CURRENT@
int main(void) {
   unsigned cases = 0, differences = 0, bc5_overrides = 0;
   for (mode = 0; mode < 4; ++mode)
   for (unsigned bits = 0; bits < 512; ++bits)
   for (unsigned type = VK_IMAGE_TYPE_1D; type <= VK_IMAGE_TYPE_3D; ++type)
   for (unsigned format = VK_FORMAT_BC4_UNORM_BLOCK; format <= VK_FORMAT_BC7_SRGB_BLOCK; ++format) {
      struct radv_physical_device pdev = {
         .xclipse_bc7_astc8 = bits & 1, .xclipse_bc7_alias = bits & 2,
         .xclipse_bc_astc = bits & 4, .xclipse_bc5_astc_3d = bits & 8,
         .xclipse_bc6h_rgb9e5 = bits & 16, .native_astc = bits & 32,
         .xclipse_bc7_astc_only = bits & 128,
         .xclipse_bc7_astc_block = bits & 256 ? 12 : 8,
      };
      exact_srgb = bits & 64;
      VkFormat old = prior_target(&pdev, format, type);
      VkFormat actual = current_target(&pdev, format, type);
      bool compact12 = pdev.xclipse_bc7_astc8 && pdev.xclipse_bc7_astc_only &&
         pdev.xclipse_bc7_astc_block == 12 && pdev.native_astc && type == VK_IMAGE_TYPE_2D &&
         (format == VK_FORMAT_BC7_UNORM_BLOCK || format == VK_FORMAT_BC7_SRGB_BLOCK);
      if (format == VK_FORMAT_BC5_UNORM_BLOCK && old == VK_FORMAT_ASTC_4x4_UNORM_BLOCK && actual != old) {
         assert(actual == quasar_bc_storage(format, mode));
         ++bc5_overrides;
      } else if (compact12) {
         assert(actual == (format == VK_FORMAT_BC7_SRGB_BLOCK ? VK_FORMAT_ASTC_12x12_SRGB_BLOCK : VK_FORMAT_ASTC_12x12_UNORM_BLOCK));
         assert(old == (format == VK_FORMAT_BC7_SRGB_BLOCK ? VK_FORMAT_ASTC_8x8_SRGB_BLOCK : VK_FORMAT_ASTC_8x8_UNORM_BLOCK));
         ++differences;
      } else {
         assert(actual == old);
      }
      ++cases;
   }
   assert(cases == 49152 && differences == 256 && bc5_overrides == 768);
   printf("bc7_memory_target=PASS cases=%u compact12=%u bc5_overrides=%u baseline_compatible=%u\n",
          cases, differences, bc5_overrides, cases - differences - bc5_overrides);
   return 0;
}
'''
old_body = body(prior, 'VkFormat\nradv_bc_target_format(').replace('radv_bc_target_format(', 'prior_target(', 1)
new_body = body(current, 'VkFormat\nradv_bc_target_format(').replace('radv_bc_target_format(', 'current_target(', 1)
source = source.replace('@PRIOR@', old_body).replace('@CURRENT@', new_body)
generated, binary = out / 'selection.c', out / 'selection.exe'
generated.write_text(source, encoding='utf-8', newline='\n')
command = [str(a.zig), 'cc', '-std=c11', '-O2', '-UNDEBUG', '-Wall', '-Wextra', '-Werror',
           '-I' + str(root / 'quasar/include'), '-I' + str(root / 'mesa/include'), str(generated), '-o', str(binary)]
subprocess.run(command, check=True)
run = subprocess.run([str(binary)], capture_output=True, text=True, check=True)
files = [name, 'quasar/include/quasar_bc_format.h', 'quasar/include/quasar_bc_layout.h',
         'quasar/scripts/test-bc7-option-conflict.py']
result = {'status': 'PASS', 'result': run.stdout.strip(), 'baseline_commit': '9fa22be4b',
          'scope': 'Actual target selector; runtime and native capabilities are host fixtures.',
          'gpu_tested': False, 'source_lf_sha256': {
              n: hashlib.sha256((root / n).read_bytes().replace(b'\r\n', b'\n')).hexdigest() for n in files},
          'baseline_body_sha256': hashlib.sha256(old_body.encode()).hexdigest(),
          'candidate_body_sha256': hashlib.sha256(new_body.encode()).hexdigest()}
(out / 'results.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
print(run.stdout.strip())
