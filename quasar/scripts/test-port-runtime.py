"""Compare the actual compiler-key bodies and verify consolidated runtime paths."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--baseline', type=Path, required=True)
p.add_argument('--mesa-build', type=Path, required=True)
p.add_argument('--zig', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
a.output.mkdir(parents=True, exist_ok=False)
inputs = {}

def read(name, prior=False):
    data = ((a.baseline if prior else root) / name).read_bytes().replace(b'\r\n', b'\n')
    inputs[('baseline/' if prior else '') + name] = hashlib.sha256(data).hexdigest()
    return data.decode()

def block(text, signature):
    begin = text.index(signature)
    opening = text.index('{', begin)
    end, depth = opening + 1, 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[begin:end]

header = 'mesa/src/amd/common/ac_gpu_info.h'
gpu = 'mesa/src/amd/common/ac_gpu_info.c'
prior_header = read(header, True)
current_header = read(header)
assert block(prior_header, 'struct ac_compiler_info {') == block(current_header, 'struct ac_compiler_info {')
prior_type = block(prior_header, 'struct radeon_info {').replace('struct radeon_info', 'struct prior_info', 1) + ';'
prior = block(read(gpu, True), 'void\nac_fill_compiler_info(').replace('ac_fill_compiler_info(', 'prior_fill(', 1).replace('struct radeon_info *info', 'struct prior_info *info')
current = block(read(gpu), 'void\nac_fill_compiler_info(').replace('ac_fill_compiler_info(', 'current_fill(', 1)
fields = sorted(set(re.findall(r'(?<![A-Za-z0-9_])info->(\w+)', prior)) - {'compiler_info', 'desc_gfx_level', 'gfx_level', 'family'})
assert 'desc_gfx_level' not in block(current_header, 'struct radeon_info {')
assignments = '\n'.join('      left.' + field + ' = right.' + field + ';' for field in fields)
drm = read('mesa/include/drm-uapi/amdgpu_drm.h')
constants = '\n'.join(re.search(r'^#define\s+' + name + r'\s+[^\n]+', drm, re.M)[0] for name in [
    'AMDGPU_VRAM_TYPE_DDR3', 'AMDGPU_VRAM_TYPE_GDDR6', 'AMDGPU_IDS_FLAGS_CONFORMANT_TRUNC_COORD'])
source = r'''
#include "ac_gpu_info.h"
#include "quasar_gpu_policy.h"
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
@CONSTANTS@
struct drm_amdgpu_info_device { uint32_t num_shader_visible_vgprs; uint64_t ids_flags; };
@PRIOR_TYPE@
@PRIOR@
@CURRENT@
int main(void) {
   _Static_assert(sizeof(struct ac_compiler_info) == 64, "compiler key bytes");
   _Static_assert(offsetof(struct ac_compiler_info, desc_gfx_level) == 4, "descriptor offset");
   const enum amd_gfx_level levels[] = {GFX6, GFX7, GFX8, GFX9, GFX10, GFX10_3, GFX11, GFX11_5, GFX11_7, GFX12};
   const enum quasar_soc models[] = {QUASAR_SOC_OTHER, QUASAR_SOC_940, QUASAR_SOC_SGPU_UNKNOWN};
   unsigned cases = 0;
   for (unsigned family = CHIP_UNKNOWN; family < CHIP_LAST; ++family)
   for (unsigned generation = 0; generation < sizeof(levels)/sizeof(levels[0]); ++generation)
   for (unsigned descriptor = 0; descriptor < sizeof(levels)/sizeof(levels[0]); ++descriptor)
   for (unsigned flags = 0; flags < 64; ++flags) {
      struct radeon_info right = {0}; struct prior_info left = {0};
      right.family = left.family = family;
      right.gfx_level = left.gfx_level = levels[generation];
      right.compiler_info.desc_gfx_level = left.desc_gfx_level = levels[descriptor];
      right.xclipse_model = models[flags % 3];
      right.gfx11_shader_core = flags & 1;
      right.has_graphics = flags & 2;
      right.has_distributed_tess = flags & 4;
      right.max_se = flags % 4 + 1;
      right.vram_type = flags & 8 ? AMDGPU_VRAM_TYPE_DDR3 : AMDGPU_VRAM_TYPE_GDDR6;
      right.hs_offchip_workgroup_dw_size = 8192 + flags * 4;
      @ASSIGNMENTS@
      struct drm_amdgpu_info_device kernel = {0};
      kernel.num_shader_visible_vgprs = flags & 16 ? 768 : 0;
      kernel.ids_flags = flags & 32 ? AMDGPU_IDS_FLAGS_CONFORMANT_TRUNC_COORD : 0;
      prior_fill(&left, flags & 8 ? &kernel : NULL, flags & 16);
      current_fill(&right, flags & 8 ? &kernel : NULL, flags & 16);
      assert(!memcmp(&left.compiler_info, &right.compiler_info, 64));
      assert(right.compiler_info.desc_gfx_level == levels[descriptor]);
      prior_fill(&left, &kernel, false); current_fill(&right, &kernel, false);
      assert(!memcmp(&left.compiler_info, &right.compiler_info, 64));
      ++cases;
   }
   printf("runtime=PASS compiler_key_pairs=%u repeat_initialization=1 compiler_bytes=64 descriptor_offset=4\n", cases);
   return 0;
}
'''
for key, value in [('PRIOR_TYPE', prior_type), ('PRIOR', prior), ('CURRENT', current), ('ASSIGNMENTS', assignments), ('CONSTANTS', constants)]:
    source = source.replace('@' + key + '@', value)
generated = a.output / 'runtime.c'
generated.write_text(source, encoding='utf-8', newline='\n')
binary = a.output / 'runtime.exe'
cmd = [str(a.zig), 'cc', '-std=c11', '-O2', '-UNDEBUG', '-Wall', '-Wextra', '-Werror',
       '-I' + str(root / 'quasar/include'), '-I' + str(root / 'mesa/include'),
       '-I' + str(root / 'mesa/src'), '-I' + str(root / 'mesa/src/amd/common'),
       '-I' + str(a.mesa_build / 'src'),
       '-I' + str(a.mesa_build / 'src/amd/common'), str(generated), '-o', str(binary)]
build = subprocess.run(cmd, capture_output=True, text=True)
(a.output / 'build.log').write_text(build.stdout + build.stderr)
if build.returncode: raise RuntimeError(build.stderr)
run = subprocess.run([str(binary)], capture_output=True, text=True)
(a.output / 'run.log').write_text(run.stdout + run.stderr)
if run.returncode: raise RuntimeError(run.stdout + run.stderr)

checks = []
android = 'mesa/src/vulkan/runtime/vk_android.c'
signature = 'VKAPI_ATTR VkResult VKAPI_CALL\nvk_common_QueueSignalReleaseImageANDROID('
old_common = block(read(android, True), signature)
new_common = block(read(android), signature)
insertion = '   quasar_profile_frame(device->xclipse_adpf, vk_xclipse_adpf_frame);\n\n'
assert new_common.count(insertion) == 1 and new_common.replace(insertion, '') == old_common
old_wrapper = block(read('mesa/src/amd/vulkan/radv_android.c', True), 'VKAPI_ATTR VkResult VKAPI_CALL\nradv_QueueSignalReleaseImageANDROID(')
assert 'quasar_profile_frame(queue->vk.base.device->xclipse_adpf, vk_xclipse_adpf_frame);' in old_wrapper
assert 'radv_QueueSignalReleaseImageANDROID' not in read('mesa/src/amd/vulkan/radv_android.c')
assert new_common.index(insertion) < new_common.index('vk_anb_semaphore_init_once(queue, device)')
checks.append('Android: same frame marker precedes the byte-identical common release body; redundant RADV entrypoint removed.')
option = 'mesa/src/util/os_misc.c'
old_getter = block(read(option, True), 'static const char *\nos_get_android_option_uncached(')
new_getter = block(read(option), 'static const char *\nos_get_android_option(')
assert old_getter.replace('os_get_android_option_uncached(', 'os_get_android_option(', 1) == new_getter
assert 'opt = quasar_cache_option(name, os_get_android_option);' in read(option)
assert 'os_get_android_option_uncached' not in read(option)
checks.append('Android property getter is byte-identical after restoring upstream name; same cache call moved to caller.')
gralloc = 'mesa/src/util/u_gralloc/u_gralloc_fallback.c'
assert read(gralloc, True).replace('HAS_SAMSUNG_GRALLOC', 'QUASAR_GRALLOC_LAYOUT') == read(gralloc)
checks.append('Gralloc parser/call unchanged; build namespace only.')
for name in ['quasar/include/quasar_device_contract.h', 'quasar/scripts/test-port-runtime.py']:
    read(name)
(a.output / 'summary.json').write_text(json.dumps({'status': 'PASS', 'gpu_work_submitted': False,
    'result': run.stdout.strip(), 'structural_checks': checks, 'inputs_lf_sha256': inputs,
    'binary_sha256': hashlib.sha256(binary.read_bytes()).hexdigest(),
    'limits': ['Compiler-key execution is on the host with actual types/bodies; dependencies are headers, not a GPU.',
               'Structural checks do not execute Android fences, gralloc allocation or compositor presentation.']}, indent=2) + '\n', encoding='utf-8', newline='\n')
print(run.stdout.strip())
print('runtime structural checks PASS:', len(checks))
