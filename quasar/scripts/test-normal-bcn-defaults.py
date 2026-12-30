"""Check production BC6/BC7 selection and compare unchanged carriers with the preceding source."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--output', type=Path, required=True)
p.add_argument('--zig', type=Path, required=True)
p.add_argument('--baseline-ref', default='fd7045a01')
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
out = a.output.resolve()
out.mkdir(parents=True, exist_ok=False)
name = 'mesa/src/amd/vulkan/radv_formats.c'
current = (root / name).read_text(encoding='utf-8')
baseline = subprocess.check_output(['git', 'rev-parse', a.baseline_ref], cwd=root, text=True).strip()
prior = subprocess.check_output(['git', 'show', baseline + ':' + name], cwd=root).decode('utf-8')

def function(text, signature):
    begin = text.index(signature)
    end, depth = text.index('{', begin) + 1, 1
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
#include "quasar_device_contract.h"
#define QUASAR_BCN_COMPRESSED_DEFAULT 1
struct radv_physical_device {
   struct { unsigned xclipse_model; bool xclipse_astc_ldr; } info;
   bool xclipse_bc7_astc8, xclipse_bc7_astc_only, xclipse_bc7_alias, xclipse_bc_astc;
   bool xclipse_bc5_astc_3d, xclipse_bc6h_rgb9e5;
   unsigned xclipse_native_astc, xclipse_bc7_astc_block;
};
static unsigned mode;
static bool exact_srgb, exact_signed, bc3;
static bool quasar_ram_enabled(void) { return false; }
static bool quasar_bcn_memory_profile_explicit(void) { return false; }
static int quasar_cached_integer(const char *name, const char *property, int base, int fallback) {
   (void)property; (void)base;
   if (!strcmp(name, "QUASAR_BCN_COMPRESSED")) return mode;
   if (!strcmp(name, "RADV_XCLIPSE_BCSNORM_EXACT")) return exact_signed;
   if (!strcmp(name, "RADV_XCLIPSE_BC7SRGB_RGBA8")) return exact_srgb;
   if (!strcmp(name, "QUASAR_BC7_BC3")) return bc3;
   return fallback;
}
'''
source += function(current, 'bool\nradv_xclipse_is_native_astc(') + '\n'
source += function(prior, 'VkFormat\nradv_bc_emulation_format(').replace('radv_bc_emulation_format(', 'prior_storage(', 1) + '\n'
source += function(prior, 'VkFormat\nradv_bc_target_format(').replace('radv_bc_target_format(', 'prior_target(', 1).replace('radv_bc_emulation_format(', 'prior_storage(') + '\n'
source += function(current, 'VkFormat\nradv_bc_emulation_format(') + '\n'
source += function(current, 'VkFormat\nradv_bc_target_format(') + '\n'
source += r'''
int main(void) {
   unsigned cases = 0, changes = 0;
   for (mode = 0; mode < 4; ++mode)
   for (unsigned bits = 0; bits < 1024; ++bits)
   for (unsigned native = 0; native < 3; ++native)
   for (unsigned type = VK_IMAGE_TYPE_1D; type <= VK_IMAGE_TYPE_3D; ++type)
   for (unsigned f = VK_FORMAT_BC4_UNORM_BLOCK; f <= VK_FORMAT_BC7_SRGB_BLOCK; ++f) {
      VkFormat format = (VkFormat)f;
      struct radv_physical_device d = {
         .xclipse_bc7_astc8 = bits & 1, .xclipse_bc7_astc_only = bits & 2,
         .xclipse_bc7_alias = bits & 4, .xclipse_bc_astc = bits & 8,
         .xclipse_bc5_astc_3d = bits & 16, .xclipse_bc6h_rgb9e5 = bits & 32,
         .xclipse_native_astc = native, .xclipse_bc7_astc_block = bits & 512 ? 12 : 8,
      };
      exact_srgb = bits & 64; exact_signed = bits & 128; bc3 = bits & 256;
      VkFormat old = prior_target(&d, format, (VkImageType)type);
      VkFormat actual = radv_bc_target_format(&d, format, (VkImageType)type);
      bool changed = !bc3 && (format == VK_FORMAT_BC7_UNORM_BLOCK || format == VK_FORMAT_BC7_SRGB_BLOCK) &&
         (old == VK_FORMAT_BC3_UNORM_BLOCK || old == VK_FORMAT_BC3_SRGB_BLOCK);
      if (changed && actual != old) { assert(actual == quasar_bc_decoded_format(format)); changes++; }
      else if (format == VK_FORMAT_BC5_UNORM_BLOCK && old == VK_FORMAT_ASTC_4x4_UNORM_BLOCK)
         assert(actual == quasar_bc_storage(format, mode));
      else assert(actual == old);
      cases++;
   }
   assert(cases == 294912 && changes > 0);
   mode = 2; bc3 = exact_srgb = exact_signed = false;
   struct radv_physical_device d = { .xclipse_native_astc = 1, .xclipse_bc_astc = true };
#define TARGET(f) radv_bc_target_format(&d, VK_FORMAT_##f, VK_IMAGE_TYPE_2D)
   assert(TARGET(BC7_UNORM_BLOCK) == VK_FORMAT_R8G8B8A8_UNORM);
   assert(TARGET(BC7_SRGB_BLOCK) == VK_FORMAT_R8G8B8A8_SRGB);
   assert(TARGET(BC6H_UFLOAT_BLOCK) == VK_FORMAT_R16G16B16A16_SFLOAT);
   assert(TARGET(BC6H_SFLOAT_BLOCK) == VK_FORMAT_R16G16B16A16_SFLOAT);
   assert(TARGET(BC4_UNORM_BLOCK) == VK_FORMAT_EAC_R11_UNORM_BLOCK);
   assert(TARGET(BC5_UNORM_BLOCK) == VK_FORMAT_EAC_R11G11_UNORM_BLOCK);
   d.xclipse_bc7_astc8 = d.xclipse_bc7_astc_only = true;
   d.xclipse_bc7_astc_block = 8;
   assert(TARGET(BC7_UNORM_BLOCK) == VK_FORMAT_ASTC_8x8_UNORM_BLOCK);
   d.xclipse_bc7_astc_block = 12;
   assert(TARGET(BC7_UNORM_BLOCK) == VK_FORMAT_ASTC_12x12_UNORM_BLOCK);
   assert(TARGET(BC7_SRGB_BLOCK) == VK_FORMAT_ASTC_12x12_SRGB_BLOCK);
   assert(radv_bc_target_format(&d, VK_FORMAT_BC7_UNORM_BLOCK, VK_IMAGE_TYPE_1D) == VK_FORMAT_R8G8B8A8_UNORM);
   assert(radv_bc_target_format(&d, VK_FORMAT_BC7_UNORM_BLOCK, VK_IMAGE_TYPE_3D) == VK_FORMAT_ASTC_8x8_UNORM_BLOCK);
   d.xclipse_bc6h_rgb9e5 = true;
   assert(TARGET(BC6H_UFLOAT_BLOCK) == VK_FORMAT_E5B9G9R9_UFLOAT_PACK32);
   assert(TARGET(BC6H_SFLOAT_BLOCK) == VK_FORMAT_R16G16B16A16_SFLOAT);
   puts("explicit_compression=PASS BC6H=RGBA16F BC7=RGBA8 BC5=EAC optin_astc8_astc12_rgb9e5=PASS");
   printf("normal_bcn_policy=PASS cases=%u intentional_BC7_changes=%u\n", cases, changes);
}
'''
generated, binary = out / 'selection.c', out / 'selection.exe'
generated.write_text(source, encoding='utf-8', newline='\n')
command = [str(a.zig), 'cc', '-std=c11', '-O2', '-UNDEBUG', '-Wall', '-Wextra', '-Werror',
           '-I' + str(root / 'quasar/include'), '-I' + str(root / 'mesa/include'), str(generated), '-o', str(binary)]
subprocess.run(command, check=True)
run = subprocess.run([str(binary)], capture_output=True, text=True, check=True)
profile_path = root / 'quasar/radv-integration/vendored-mesa-v058-r18/source.json'
profile = json.loads(profile_path.read_bytes())
physical = (root / 'mesa/src/amd/vulkan/radv_physical_device.c').read_text(encoding='utf-8')
assert re.search(r'^#define QUASAR_BC5_ASTC_DEFAULT 1$', physical, re.M)
assert '"QUASAR_BC7_ASTC4", "debug.quasar_bc7_astc4", 10, 1' in current
assert '"QUASAR_BC6H_RGB9E5", "debug.quasar_bc6h_rgb9e5", 10, 1' in physical
assert profile['profile'] == 'vendored-mesa-v058-r18'
files = [name, 'quasar/include/quasar_bc_format.h', 'mesa/src/amd/vulkan/radv_physical_device.c',
         'quasar/scripts/test-normal-bcn-defaults.py']
result = dict(status='PASS', result=run.stdout.strip(), baseline_commit=baseline, gpu_tested=False,
              scope='Actual emulation, target and native-ASTC functions; capability/option fixtures. BC4/5 and opt-in behavior compared with the preceding source.',
              profile_sha256=hashlib.sha256(profile_path.read_bytes()).hexdigest(),
              source_lf_sha256={n: hashlib.sha256((root / n).read_bytes().replace(b'\r\n', b'\n')).hexdigest() for n in files})
(out / 'results.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8', newline='\n')
print(run.stdout.strip())
