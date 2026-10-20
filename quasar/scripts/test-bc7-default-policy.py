"""Exercise the actual BC selector with the default BC3 and ASTC8 precedence policy."""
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
text = (root / name).read_text(encoding='utf-8')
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
#include "quasar_bc_format.h"
struct radv_physical_device {
   bool xclipse_bc7_astc8, xclipse_bc7_alias, xclipse_bc_astc;
   bool xclipse_bc5_astc_3d, xclipse_bc6h_rgb9e5, native_astc;
};
static unsigned mode;
static bool exact_srgb;
static VkFormat radv_bc_emulation_format(VkFormat f) {
   return mode == 2 && exact_srgb && f == VK_FORMAT_BC7_SRGB_BLOCK ?
      VK_FORMAT_R8G8B8A8_SRGB : quasar_bc_storage(f, mode);
}
static bool radv_xclipse_is_native_astc(const struct radv_physical_device *pdev, VkFormat f) {
   return quasar_texture_native(f, pdev->native_astc, false);
}
@BODY@
int main(void) {
   unsigned cases = 0, astc8 = 0, bc3 = 0;
   for (mode = 0; mode < 4; ++mode)
   for (unsigned bits = 0; bits < 256; ++bits)
   for (unsigned type = VK_IMAGE_TYPE_1D; type <= VK_IMAGE_TYPE_3D; ++type)
   for (unsigned f = VK_FORMAT_BC4_UNORM_BLOCK; f <= VK_FORMAT_BC7_SRGB_BLOCK; ++f) {
      VkFormat format = (VkFormat)f;
      struct radv_physical_device pdev = {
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
   printf("bc7_default_policy=PASS cases=%u astc8_priority=%u bc3=%u\n", cases, astc8, bc3);
   return 0;
}
'''.replace('@BODY@', body)
generated, binary = out / 'selection.c', out / 'selection.exe'
generated.write_text(source, encoding='utf-8', newline='\n')
subprocess.run([str(a.zig), 'cc', '-std=c11', '-O2', '-UNDEBUG', '-Wall', '-Wextra', '-Werror',
                '-I' + str(root / 'quasar/include'), '-I' + str(root / 'mesa/include'),
                str(generated), '-o', str(binary)], check=True)
run = subprocess.run([str(binary)], capture_output=True, text=True, check=True)
files = [name, 'quasar/include/quasar_bc_format.h', 'mesa/src/amd/vulkan/radv_physical_device.c',
         'quasar/scripts/test-bc7-default-policy.py']
result = {'status': 'PASS', 'result': run.stdout.strip(), 'gpu_tested': False,
          'scope': 'Actual target selector with host capability fixtures; device defaults need separate validation.',
          'source_lf_sha256': {n: hashlib.sha256((root / n).read_bytes().replace(b'\r\n', b'\n')).hexdigest() for n in files}}
(out / 'results.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
print(run.stdout.strip())
