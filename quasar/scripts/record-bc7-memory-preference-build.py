"""Verify the final pinned source, ELF exports and unchanged embedded texture shaders."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
import sys

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--session', type=Path, required=True)
p.add_argument('--build', type=Path, required=True)
p.add_argument('--readelf', type=Path, required=True)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
session, build = a.session.resolve(), a.build.resolve()
sha = lambda data: hashlib.sha256(data).hexdigest()
profile = root / 'quasar/radv-integration/vendored-mesa-bc7-memory-preference-20261020/source.json'
parent_profile = root / 'quasar/radv-integration/vendored-mesa-astc-opt-20261019/source.json'
subprocess.run([sys.executable, str(root / 'quasar/scripts/mesa-source.py'), '--profile', str(profile)], check=True)
candidate = session / 'vulkan.quasar.so'
blob = candidate.read_bytes()
assert blob[:6] == b'\x7fELF\x02\x01' and struct.unpack_from('<HH', blob, 16) == (3, 183)
symbols = subprocess.check_output([str(a.readelf), '--dyn-syms', '--wide', str(candidate)], text=True)
exports = sorted(re.findall(r'\s+\d+:\s+[0-9a-f]+\s+\d+\s+(?:FUNC|OBJECT)\s+GLOBAL\s+DEFAULT\s+\d+\s+(\w+)\s*$', symbols, re.M))
assert exports == sorted(['HMI', 'vk_icdGetInstanceProcAddr', 'vk_icdGetPhysicalDeviceProcAddr', 'vk_icdNegotiateLoaderICDInterfaceVersion'])
parent = (root / 'quasar/build-astc-opt-20261019/vulkan.quasar.so').read_bytes()
assert sha(parent) == 'be9474f98cf080e0bfdc4b9dc2e134dfbf9e9df5d18168c304b9960869a1de7a'
prior_shaders = json.loads((root / 'docs/reports/astc-optimization-20261019/embedded-shaders.json').read_bytes())
shaders = []
for row in prior_shaders['shaders']:
    path = build / 'src/amd/vulkan' / row['header']
    words = [int(x, 16) for x in re.findall(r'0x([0-9a-fA-F]{8})', path.read_text())]
    data = struct.pack('<' + 'I' * len(words), *words)
    assert sha(data) == row['after_spirv_sha256'], path.name
    assert data in blob and data in parent, path.name
    shaders.append({'header': path.name, 'bytes': len(data), 'sha256': sha(data), 'unchanged': True})
assert len(shaders) == 34
prior = json.loads(parent_profile.read_bytes())['repository_inputs_sha256']
current = json.loads(profile.read_bytes())['repository_inputs_sha256']
changed = sorted(name for name in prior if current[name] != prior[name])
assert changed == ['mesa/src/amd/vulkan/radv_formats.c', 'mesa/src/amd/vulkan/radv_physical_device.c']
for name in ['aco_ir.cpp', 'aco_ir.h', 'aco_lower_to_hw_instr.cpp', 'instruction_selection/aco_select_nir_intrinsics.cpp']:
    key = 'mesa/src/amd/compiler/' + name
    assert current[key] == prior[key]
console = (root / 'quasar/build-bc7-memory-preference-console-20261020.txt').read_text(encoding='utf-8-sig')
assert '[121/121] Linking target src/amd/vulkan/libvulkan_radeon.so' in console
original_manifest = (build / 'quasar-radv-build-manifest.json').read_bytes()
raw = build / 'src/amd/vulkan/libvulkan_radeon.so'
result = {'status': 'PASS', 'target': 'aarch64-linux-android34', 'fresh_build': False,
          'build_method': '121-step dependency rebuild of the 877-step Android build; rejected ACO POPS edits reverted before the rebuild.',
          'source_profile': profile.relative_to(root).as_posix(), 'source_profile_sha256': sha(profile.read_bytes()),
          'source_inputs': len(current), 'production_delta': changed,
          'parent_astc_driver_sha256': sha(parent), 'exports': exports,
          'stripped': {'sha256': sha(blob), 'bytes': len(blob)},
          'unstripped': {'sha256': sha(raw.read_bytes()), 'bytes': raw.stat().st_size},
          'embedded_shaders_unchanged': len(shaders), 'shaders': shaders,
          'rejected_pops_patch_included': False, 'bc6_astc_carrier_included': False,
          'original_build_manifest_sha256': sha(original_manifest),
          'incremental_build_output_sha256': sha(console.encode()),
          'verifier_sha256': sha(Path(__file__).read_bytes()),
          'gpu_tested': False, 'games_tested': False}
(session / 'build-validation.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
print(json.dumps({'status': 'PASS', 'driver_sha256': sha(blob), 'shaders_unchanged': len(shaders), 'production_files_changed': len(changed)}))
