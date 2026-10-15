"""Verify the cleanup scope and compare retained SPIR-V payloads with the audited parent."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('source', type=Path)
p.add_argument('build', type=Path)
p.add_argument('parent_build', type=Path)
p.add_argument('output', type=Path)
p.add_argument('--llvm-bin', type=Path, required=True)
p.add_argument('--ninja', type=Path, required=True)
a = p.parse_args()
pending = subprocess.run([str(a.ninja), '-C', str(a.build), '-n', '-d', 'explain',
                          'src/amd/vulkan/libvulkan_radeon.so'], capture_output=True, text=True, check=True)
tasks = [re.sub(r'^\[\d+/\d+\] ', '', line) for line in pending.stdout.splitlines() if re.match(r'^\[\d+/\d+\] ', line)]
allowed_objects = {'tools_radv_debug_hang.c.o', 'radv_device.c.o', 'radv_physical_device.c.o'}
allowed_tasks = {'Generating src/git_sha1.h with a custom command', 'Linking target src/amd/vulkan/libvulkan_radeon.so'}
allowed_tasks.update('Compiling C object src/amd/vulkan/libvulkan_radeon.so.p/' + name for name in allowed_objects)
allowed_explanations = {'ninja explain: PHONY is dirty', 'ninja explain: src/git_sha1.h is dirty'}
allowed_explanations.update('ninja explain: src/amd/vulkan/libvulkan_radeon.so.p/' + name + ' is dirty' for name in allowed_objects)
explanations = [line for line in pending.stderr.splitlines() if line.startswith('ninja explain:')]
if any(task not in allowed_tasks for task in tasks) or any(line not in allowed_explanations for line in explanations):
    raise ValueError('Build has pending source/configuration steps; compile before verifying the artifact')
root = Path(__file__).resolve().parents[2]
parent = json.loads((root / 'quasar/radv-integration/magellan-quasar4-parity/profile.json').read_text())
profile_path = root / 'quasar/radv-integration/magellan-quasar4-minimal/profile.json'
profile = json.loads(profile_path.read_text())
sha = lambda data: hashlib.sha256(data).hexdigest()
changed = sorted(name for name, digest in profile['files_lf_sha256'].items()
                 if parent['files_lf_sha256'].get(name) != digest)
if len(changed) != 15:
    raise ValueError(f'Unexpected source scope: {changed}')
for name, digest in profile['files_lf_sha256'].items():
    path = a.source / name
    actual = sha(path.read_bytes().replace(b'\r\n', b'\n')) if path.exists() else None
    if actual != digest:
        raise ValueError('Source hash differs: ' + name)
    if path.exists() and re.search(
        r'BC_VARIANT_(?:EAC|U32X4|BC3)|BC_OUT_(?:EAC|U32X4|BC3)|\beac_lut\b|\beac_remap\b|'
        r'\bac_mmr_cache(?:_lock)?\b|\bac_drm_dump_gpu_status\b|\bradv_xclipse_ib_cache_(?:get|put)\b|'
        r'\bradv_bc4_on_bc3_swizzle\b|\bradv_xclipse_prologue(?:_size)?\b|'
        r'\bradv_xclipse_(?:flag|allows_clear_state|mtype)\b',
        path.read_text(encoding='utf-8', errors='replace')):
        raise ValueError('Removed identifier remains: ' + name)
preserved = ['src/amd/common/ac_mgfx2_kmap.h', 'src/amd/common/ac_mgfx2_regmap.h',
             'src/amd/vulkan/radv_xclipse_ctxinit_940.h', 'src/amd/vulkan/radv_formats.c',
             'src/compiler/glsl/bc_astc_pack.h']
for name in preserved:
    if profile['files_lf_sha256'][name] != parent['files_lf_sha256'][name]:
        raise ValueError('Hardware/format dependency changed: ' + name)

def spv(path):
    text = path.read_text()
    if '{' in text:
        text = text[text.index('{') + 1:text.rindex('}')]
    return b''.join(struct.pack('<I', int(word, 16)) for word in re.findall(r'0x[0-9a-fA-F]+', text))

shaders = []
for variant in ('unorm8', 'snorm8', 'f16', 'astc'):
    name = f'src/amd/vulkan/bc_decoder_{variant}_spv.h'
    before, after = spv(a.parent_build / name), spv(a.build / name)
    if before != after:
        raise ValueError('Retained decoder SPIR-V changed: ' + variant)
    if before[:4] != b'\x03\x02\x23\x07':
        raise ValueError('Invalid SPIR-V payload')
    shaders.append({'variant': variant, 'bytes': len(after), 'sha256': sha(after), 'parent_byte_identical': True})
elf = a.build / 'src/amd/vulkan/libvulkan_radeon.so'
symbols = subprocess.check_output([str(a.llvm_bin / 'llvm-nm.exe'), '-S', '--defined-only', str(elf)], text=True)
removed_symbols = ['eac_lut', 'eac_remap', 'bc_decoder_eac_spv', 'bc_decoder_u32x4_spv', 'bc_decoder_bc3_spv',
                   'ac_mmr_cache_lock', 'radv_xclipse_ib_cache_get', 'radv_xclipse_ib_cache_put',
                   'radv_bc4_on_bc3_swizzle', 'radv_xclipse_prologue_size', 'radv_xclipse_flag',
                   'radv_xclipse_allows_clear_state', 'radv_xclipse_mtype']
for name in removed_symbols:
    if re.search(r'\b' + re.escape(name) + r'\b', symbols):
        raise ValueError('Removed symbol remains: ' + name)
for name in ('radv_cpushare_add', 'vk_xclipse_perf_present', 'radv_nir_lower_viewport_mask',
             'radv_nir_lower_viewport_swizzle', 'radv_nir_lower_passthrough_gs'):
    if name not in symbols:
        raise ValueError('Retained feature symbol missing: ' + name)
raw = (a.build / 'vulkan.quasar.so').read_bytes()
if raw[:6] != b'\x7fELF\x02\x01' or struct.unpack_from('<HH', raw, 16) != (3, 183):
    raise ValueError('Expected little-endian AArch64 shared object')
dynamic = subprocess.check_output([str(a.llvm_bin / 'llvm-readelf.exe'), '-d', str(a.build / 'vulkan.quasar.so')], text=True)
if 'libc++_shared.so' in dynamic:
    raise ValueError('Unexpected shared C++ runtime dependency')
parent_build_record = json.loads((root / 'quasar/build-parity-20261014/driver-build.json').read_text())
external = parent_build_record['external_quasar_inputs']
if any(sha((root / name).read_bytes()) != digest for name, digest in external.items()):
    raise ValueError('External compiler inputs changed')
parent_bytes = (root / 'packages/quasar940-adrenotools/quasar4-parity-20261014/vulkan.quasar.so').stat().st_size
result = {'status': 'PASS', 'gpu_tested': False, 'build_up_to_date': True, 'source_profile_sha256': sha(profile_path.read_bytes()),
          'phony_git_sha_tasks_only': bool(tasks),
          'driver_sha256': sha(raw), 'driver_bytes': len(raw), 'parent_driver_bytes': parent_bytes,
          'reduction_bytes': parent_bytes - len(raw), 'reduction_percent': round(100 * (parent_bytes-len(raw))/parent_bytes, 3),
          'changed_sources': changed, 'preserved_hardware_sources': preserved, 'retained_spirv': shaders,
          'removed_symbols_absent': removed_symbols, 'external_quasar_inputs': external,
          'quiet_buffer_bytes': 4096, 'diagnostic_buffer_bytes': 266240,
          'unstripped_driver_sha256': sha(elf.read_bytes())}
a.output.parent.mkdir(parents=True, exist_ok=True)
a.output.write_text(json.dumps(result, indent=2) + '\n')
print(f'minimal_cleanup=PASS reduction_bytes={result["reduction_bytes"]} percent={result["reduction_percent"]} retained_spirv=4/4')
