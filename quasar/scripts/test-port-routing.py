"""Compare actual format/copy/descriptor/register paths against the saved preceding profile."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--baseline', type=Path, required=True)
p.add_argument('--zig', type=Path, required=True)
p.add_argument('--ndk', type=Path, required=True)
p.add_argument('--mesa-build', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
a.output.mkdir(parents=True, exist_ok=False)
inputs = {}

def read(name, prior=False):
    data = ((a.baseline if prior else root) / name).read_bytes().replace(b'\r\n', b'\n')
    inputs[('baseline/' if prior else '') + name] = hashlib.sha256(data).hexdigest()
    return data.decode()

def block(text, marker):
    begin = text.index(marker)
    cursor = text.index('{', begin)
    end, depth = cursor + 1, 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[begin:end]

parts = {}
format_path = 'mesa/src/amd/vulkan/radv_formats.c'
current_formats = read(format_path)
for prior, label in [(True, 'baseline'), (False, 'candidate')]:
    formats = read(format_path, prior)
    image = read('mesa/src/amd/vulkan/radv_image.c', prior)
    views = read('mesa/src/amd/vulkan/radv_image_view.c', prior)
    copy = read('mesa/src/amd/vulkan/meta/radv_meta_copy.c', prior)
    copy = block(copy, 'radv_CmdCopyImage2_impl(')
    cmd = read('mesa/src/amd/vulkan/radv_cmd_buffer.c', prior)
    parts[label + '_emulated'] = block(formats, 'bool\nradv_is_format_emulated(').replace('radv_is_format_emulated(', label + '_emulated(', 1)
    parts[label + '_plane'] = block(image, 'static VkFormat\nradv_image_get_plane_format(').replace('radv_image_get_plane_format(', label + '_plane(', 1).replace('radv_is_format_emulated(', label + '_emulated(')
    parts[label + '_gs'] = block(cmd, 'static void\nradv_emit_vgt_gs_out(').replace('radv_emit_vgt_gs_out(', label + '_gs(', 1)
    init = block(views, 'void\nradv_image_view_init(')
    tail = init[init.index('bool enable_compression ='):]
    loop = block(tail, 'for (unsigned i = 0; i < plane_count; ++i)')
    parts[label + '_views'] = 'static void ' + label + '_views(struct radv_image_view *iview, struct radv_device *device, VkComponentMapping components, unsigned plane_count, bool disable_compression, bool enable_compression, const VkImageViewSlicedCreateInfoEXT *sliced_3d) {\n' + 'bool gfx103_mall_non_temporal=false, fmask_as_storage_image=false, gfx6_bc_1d_workaround=false;\n' + loop + '\n}'
    if prior and 'switch (decoder)' not in copy:
        dispatch = block(copy, 'if (format_layout == UTIL_FORMAT_LAYOUT_ASTC)')
        remaining = copy[copy.index(dispatch) + len(dispatch):]
        dispatch += ' ' + block(remaining, 'else')
    else:
        dispatch = block(copy, 'switch (decoder)')
    decl = re.search(r'const enum [^;]+ (?:format_layout|decoder) = [^;]+;', copy)[0]
    decl = decl.replace('dst_image->vk.format', 'format')
    finish_call = copy.index('quasar_meta_finish_bc_upload(')
    finish_begin = copy.rfind('if (', 0, finish_call)
    finish = copy[finish_begin:copy.index(';', finish_call) + 1]
    parts[label + '_copy'] = 'static void ' + label + '_copy(VkFormat format, unsigned flags) {\n' + '''
       struct radv_image src={.xclipse_bc_alias=flags&1}, dst={.vk={.format=format},.xclipse_bc_alias=flags&2};
       struct radv_image *src_image=&src,*dst_image=&dst;
       bool carrier_blocks=flags&4; void *cmd_buffer=NULL; (void)src_image; (void)carrier_blocks;
       VkImageCopy2 region={.dstOffset={7,11,13},.dstSubresource={.aspectMask=VK_IMAGE_ASPECT_COLOR_BIT,.mipLevel=3,.baseArrayLayer=5,.layerCount=2}};
       VkCopyImageInfo2 copy={.dstImageLayout=VK_IMAGE_LAYOUT_GENERAL,.regionCount=1,.pRegions=&region};
       const VkCopyImageInfo2 *pCopyImageInfo=&copy; unsigned r=0;
       VkExtent3D dst_extent={23,17,9};
    ''' + decl + '\n' + dispatch + '\n' + finish + '\n}'

common = []
for name in ['radv_bc_emulation_format']:
    body = block(current_formats, 'VkFormat\n' + name + '(')
    assert body == block(read(format_path, True), 'VkFormat\n' + name + '(')
    common.append(body)
# Carrier selection intentionally differs from the baseline and has separate policy tests.
common.append(block(current_formats, 'VkFormat\nradv_bc_target_format('))
common.append(block(current_formats, 'bool\nradv_xclipse_is_native_astc('))
common.append(block(current_formats, 'static bool\nradv_xclipse_is_native_etc2('))
common.append(block(current_formats, 'enum quasar_texture_decoder\nradv_format_decoder('))
for path, name in [('mesa/src/vulkan/runtime/vk_texcompress_astc.h','vk_texcompress_astc_emulation_format'),
                   ('mesa/src/vulkan/runtime/vk_texcompress_etc2.h','vk_texcompress_etc2_emulation_format')]:
    common.insert(0, block(read(path), 'static inline VkFormat\n' + name + '('))
vk = read('mesa/include/vulkan/vulkan_core.h')
enum = vk[vk.index('typedef enum VkFormat {'):vk.index('} VkFormat;')]
names = re.findall(r'^\s*(VK_FORMAT_[A-Za-z0-9_]+)\s*=', enum, re.M)
names = [n for n in names if n != 'VK_FORMAT_MAX_ENUM']
formats = 'static const VkFormat formats[]={' + ','.join(names) + '};\n'
formats += 'static const VkFormat astc_formats[]={' + ','.join(n for n in names if n.startswith('VK_FORMAT_ASTC_')) + '};\n'
template = read('quasar/tests/port-routing-host.c.in')
source = template.replace('@FORMATS@', formats).replace('@COMMON@', '\n'.join(common)).replace('@FUNCTIONS@', '\n\n'.join(parts.values()))
path = a.output / 'routing.c'
path.write_text(source, encoding='utf-8', newline='\n')
binary = a.output / 'routing.exe'
command = [str(a.zig), 'cc', '-std=c11', '-O2', '-UNDEBUG', '-Wall', '-Wextra', '-Werror',
           '-I' + str(root / 'quasar/include'), '-I' + str(root / 'mesa/include'),
           '-I' + str(root / 'mesa/src/amd/common'), '-I' + str(a.mesa_build / 'src/amd/common'),
           str(path), '-o', str(binary)]
build = subprocess.run(command, capture_output=True, text=True)
(a.output / 'build.log').write_text(build.stdout + build.stderr)
if build.returncode:
    raise RuntimeError(build.stderr)
run = subprocess.run([str(binary)], capture_output=True, text=True)
(a.output / 'validation.log').write_text(run.stdout + run.stderr)
if run.returncode or not run.stdout.startswith('PASS '):
    raise RuntimeError(run.stdout + run.stderr)
print(run.stdout.strip(), flush=True)

canonical = read('mesa/include/android_stub/android/sync.h')
prior = read('mesa/include/android_stub/sync/sync.h', True)
baseline_forwarded = prior.strip() == '#include "../android/sync.h"'
assert baseline_forwarded or prior == canonical
assert read('mesa/include/android_stub/sync/sync.h').strip() == '#include "../android/sync.h"'
compiler = a.ndk / 'toolchains/llvm/prebuilt/windows-x86_64/bin/clang.exe'
old = a.output / 'baseline-sync.h'
old.write_text((canonical if baseline_forwarded else prior).replace('"../ndk/sync.h"', '"' + (root / 'mesa/include/android_stub/ndk/sync.h').as_posix() + '"'), newline='\n')
records = []
for language in ['c', 'c++']:
    outputs = []
    for legacy in [old, root / 'mesa/include/android_stub/sync/sync.h']:
        for reverse in [False, True]:
            includes = [legacy, root / 'mesa/include/android_stub/android/sync.h']
            if reverse: includes.reverse()
            code = '\n'.join('#include "' + f.resolve().as_posix() + '"' for f in includes) + '\n'
            code += 'static int (*wait_fn)(int,int)=sync_wait; static int (*merge_fn)(const char*,int,int)=sync_merge;\n'
            cmd = [str(compiler), '--target=aarch64-linux-android34', '-x', language, '-E', '-P', '-']
            result = subprocess.run(cmd, input=code, capture_output=True, text=True)
            if result.returncode: raise RuntimeError(result.stderr)
            check = subprocess.run([str(compiler), '--target=aarch64-linux-android34', '-x', language,
                                    '-fsyntax-only', '-'], input=code, capture_output=True, text=True)
            if check.returncode: raise RuntimeError(check.stderr)
            outputs.append('\n'.join(line.strip() for line in result.stdout.splitlines() if line.strip()))
    for index, output in enumerate(outputs):
        (a.output / (language.replace('+', 'x') + '-header-' + str(index) + '.i')).write_text(output)
    assert len(set(outputs)) == 1, 'Forwarded sync header changes preprocessed declarations'
    records.append({'language': language, 'status': 'PASS', 'include_orders': 2,
                    'syntax_checked': True, 'normalization': 'Strip blank lines and line-edge whitespace only.',
                    'preprocessed_sha256': hashlib.sha256(outputs[0].encode()).hexdigest()})
for name in ['quasar/include/quasar_register_policy.h', 'quasar/include/quasar_bc_format.h', 'quasar/scripts/test-port-routing.py']:
    read(name)
(a.output / 'summary.json').write_text(json.dumps({'status': 'PASS', 'gpu_work_submitted': False,
    'method': 'Actual previous/current C bodies and call blocks; AMD registers and real ASTC/ETC/BC mappings; Vulkan format-name layout fixture and external dependency mocks.',
    'result': run.stdout.strip(), 'header_forwarding': records, 'inputs_lf_sha256': inputs,
    'generated_source_sha256': hashlib.sha256(path.read_bytes()).hexdigest(),
    'binary_sha256': hashlib.sha256(binary.read_bytes()).hexdigest()}, indent=2) + '\n', encoding='utf-8', newline='\n')
print('PASS sync_header canonical_notices_preserved=1 C_and_CXX=1 include_orders=2', flush=True)
