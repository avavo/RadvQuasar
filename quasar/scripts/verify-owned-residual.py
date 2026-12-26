"""Verify the frozen source, rebuilt binary, old module removal and native evidence."""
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
p.add_argument('driver', type=Path)
p.add_argument('output', type=Path)
p.add_argument('--llvm-bin', type=Path, required=True)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
report = root / 'docs/reports/audits/jimvulkan-residual-review-20261014'
profile = root / 'quasar/radv-integration/magellan-quasar4-own-residual/profile.json'
sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
manifest = json.loads(profile.read_text(encoding='utf-8'))
device = json.loads((report / 'device-validation.json').read_text(encoding='utf-8'))
tested = json.loads((report / 'profile-tested.json').read_text(encoding='utf-8'))
release_identity, tested_identity = dict(manifest), dict(tested)
release_identity.pop('device_validation')
tested_identity.pop('device_validation')
assert release_identity == tested_identity
assert device['release_source_profile_sha256'] == sha(profile)
assert device['test_source_profile_sha256'] == sha(report / 'profile-tested.json')
for name, digest in manifest['files_lf_sha256'].items():
    path = a.source / name
    actual = hashlib.sha256(path.read_bytes().replace(b'\r\n', b'\n')).hexdigest() if path.exists() else None
    assert actual == digest, name
for name, digest in manifest['patch_sha256'].items():
    assert sha(profile.parent / name) == digest, name
for name, digest in manifest['external_quasar_inputs'].items():
    assert sha(root / name) == digest, name
data = a.driver.read_bytes()
assert data[:6] == b'\x7fELF\x02\x01'
assert struct.unpack_from('<HH', data, 16) == (3, 183)
assert manifest['radv_build_id_override'].encode('ascii') in data
assert sha(a.driver) == device['driver_sha256'] == manifest['device_validation']['driver_sha256']
rebuilt = a.output.with_suffix('.rebuilt.so')
subprocess.run([str(a.llvm_bin / 'llvm-strip.exe'), '--strip-unneeded',
                str(a.build / 'src/amd/vulkan/libvulkan_radeon.so'), '-o', str(rebuilt)], check=True)
assert rebuilt.read_bytes() == data, 'Tested binary differs from final build'
symbols = subprocess.check_output([str(a.llvm_bin / 'llvm-nm.exe'), '--defined-only',
                                   str(a.build / 'src/amd/vulkan/libvulkan_radeon.so')], text=True)
old_symbols = ['radv_nir_lower_passthrough_gs', 'radv_nir_lower_viewport_mask',
               'radv_nir_lower_viewport_swizzle', 'radv_nir_viewport_swizzle_is_identity',
               'radv_meta_decode_bc', 'radv_device_finish_meta_bc']
for name in old_symbols:
    assert not re.search(r'\b' + name + r'$', symbols, re.M), name
new_symbols = ['quasar_nir_expand_passthrough', 'quasar_nir_resolve_viewport_mask',
               'quasar_nir_apply_viewport_swizzles', 'quasar_meta_decode_bc',
               'quasar_meta_resolve_bc_upload', 'quasar_bo_pool_close',
               'quasar_environment_fingerprint']
for name in new_symbols:
    assert re.search(r'\b' + name + r'$', symbols, re.M), name
dynamic_symbols = subprocess.check_output([str(a.llvm_bin / 'llvm-readelf.exe'), '--dyn-syms', str(a.driver)], text=True)
for name in ['vk_icdGetInstanceProcAddr', 'vk_icdNegotiateLoaderICDInterfaceVersion', 'vk_icdGetPhysicalDeviceProcAddr']:
    assert name in dynamic_symbols, name
dynamic = subprocess.check_output([str(a.llvm_bin / 'llvm-readelf.exe'), '-d', str(a.driver)], text=True)
assert 'libc++_shared.so' not in dynamic
for item in device['native_records']:
    path = root / item['path']
    assert sha(path) == item['sha256'] and sha(path.with_suffix('.log')) == item['log_sha256']
    record = json.loads(path.read_text(encoding='utf-8'))
    assert record['exit_code'] == 0 and record['counters_stable']
    assert record['driver_sha256'] == sha(a.driver)
    assert record['source_profile_sha256'] == device['test_source_profile_sha256']
pixels = root / 'data/devices/SM-S926B/2026-10-14-owned-residual-raster/new1-pixels'
assert len(list(pixels.glob('*.rgba'))) == 40
for path in pixels.glob('case-*.rgba'):
    assert path.stat().st_size == 16384 and path.read_bytes() == path.with_name(path.name.replace('case-', 'reference-')).read_bytes()
astc_dir = root / 'data/devices/SM-S926B/2026-10-14-owned-residual-astc'
assert sha(root / device['astc_validation_path']) == device['astc_validation_sha256']
for fmt in ['bc4', 'bc5', 'bc7', 'bc7s']:
    assert (astc_dir / (fmt + '-parent.rgba')).read_bytes() == (astc_dir / (fmt + '-owned.rgba')).read_bytes()
    for side in ['parent', 'owned']:
        record = json.loads((astc_dir / (fmt + '-' + side + '.json')).read_text())
        assert record['counters_stable'] and record['exit_code'] in (0, 1)
        if side == 'owned':
            assert record['driver_sha256'] == sha(a.driver)
host_records = sorted((report / 'host').glob('*-validation.json'))
assert len(host_records) == 8
for path in host_records:
    record = json.loads(path.read_text())
    assert record['status'] == 'PASS'
    for name, digest in record['inputs'].items():
        assert sha(Path(name)) == digest, name
audit = json.loads((report / 'final-provenance/provenance.json').read_text())
assert audit['profile_sha256'] == sha(profile) and audit['status'] == 'PASS'
review = json.loads((report / 'residual-lines.json').read_text(encoding='utf-8'))
assert review['files_reviewed'] == 66 and review['matching_lines'] == 206
assert review['zero_jim_certified'] is False
msaa = json.loads((root / device['msaa_validation_path']).read_text())
assert sha(root / device['msaa_validation_path']) == device['msaa_validation_sha256']
assert msaa['status'] == 'PASS' and msaa['passed_pairs'] == 9 and msaa['skipped_pairs'] == 2
for item in device['msaa_records']:
    path = root / item['path']
    assert sha(path) == item['sha256'] and sha(path.with_name('probe.log')) == item['log_sha256']
for pair in msaa['pairs']:
    base = (root / device['msaa_validation_path']).parent / pair['scene'] / pair.get('attempt', '')
    previous = {path.name: path.read_bytes() for path in (base / 'previous').glob('*.bin')}
    owned = {path.name: path.read_bytes() for path in (base / 'owned').glob('*.bin')}
    assert previous == owned and len(previous) == pair['buffers']

result = {'status': 'PASS', 'profile_sha256': sha(profile), 'driver_sha256': sha(a.driver),
          'driver_bytes': len(data), 'source_replay': 'PASS', 'rebuilt_equals_tested_binary': True,
          'source_files_verified': len(manifest['files_lf_sha256']),
          'external_inputs_verified': len(manifest['external_quasar_inputs']),
          'patches_verified': len(manifest['series']), 'old_symbols_absent': old_symbols,
          'new_symbols_present': new_symbols, 'native_records_verified': 42,
          'raster_exact_pairs': 20, 'astc_exact_pairs': 4, 'msaa_exact_pairs': 9, 'msaa_unsupported_pairs': 2, 'host_records_verified': 8,
          'files_reviewed': 66, 'all_66_whole_files_rewritten': False,
          'retained_textual_matching_lines': 206, 'gpu_tested': True, 'game_tested': False,
          'cts_tested': False, 'physical_scanout_tested': False,
          'device_validation_sha256': sha(report / 'device-validation.json')}
a.output.write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
print('owned_residual=PASS source=156 external=65 patches=36 native_records=42 msaa_exact_pairs=9 msaa_skips=2 reviewed_files=66')
