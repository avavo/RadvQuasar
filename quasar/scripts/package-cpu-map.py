"""Verify and package the tested v0.3.4 CPU register-map optimization."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import zipfile

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('source', type=Path)
p.add_argument('unstripped', type=Path)
p.add_argument('driver', type=Path)
p.add_argument('output', type=Path)
p.add_argument('--llvm-bin', type=Path, required=True)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
sha = lambda data: hashlib.sha256(data).hexdigest()
profile_path = root / 'quasar/radv-integration/magellan-quasar4-cpu-map/profile.json'
profile = json.loads(profile_path.read_bytes())
parent_path = root / 'quasar/radv-integration/magellan-quasar4-swapchain-usage/profile.json'
parent = json.loads(parent_path.read_bytes())
if sha(parent_path.read_bytes()) != profile['parent_profile_sha256']:
    raise ValueError('Parent profile changed')
for key in ['base', 'series', 'patch_sha256', 'files_lf_sha256', 'pipeline_cache_abi', 'radv_build_id_override']:
    if profile[key] != parent[key]:
        raise ValueError('Unexpected Mesa/cache change: ' + key)
changed = [name for name, digest in profile['external_quasar_inputs'].items()
           if parent['external_quasar_inputs'].get(name) != digest]
if changed != ['quasar/include/quasar_register_map.h']:
    raise ValueError('Unexpected external production change')
if set(profile['series']) != set(profile['patch_sha256']):
    raise ValueError('Every patch must be pinned')
for name, digest in profile['patch_sha256'].items():
    if sha((profile_path.parent / name).read_bytes()) != digest:
        raise ValueError('Patch changed: ' + name)
for name, digest in profile['external_quasar_inputs'].items():
    if sha((root / name).read_bytes()) != digest:
        raise ValueError('External input changed: ' + name)
for name, digest in profile['files_lf_sha256'].items():
    f = a.source / name
    actual = sha(f.read_bytes().replace(b'\r\n', b'\n')) if f.exists() else None
    if actual != digest:
        raise ValueError('Prepared Mesa source changed: ' + name)
driver_sha = sha(a.driver.read_bytes())
if driver_sha != profile['device_validation']['driver_sha256']:
    raise ValueError('Driver differs from tested binary')
with tempfile.TemporaryDirectory(prefix='quasar-cpu-map-') as temp:
    stripped = Path(temp) / 'driver.so'
    subprocess.run([str(a.llvm_bin / 'llvm-strip.exe'), '--strip-unneeded', '-o', str(stripped),
                    str(a.unstripped)], check=True)
    if stripped.read_bytes() != a.driver.read_bytes():
        raise ValueError('Built and tested libraries differ')
header = subprocess.check_output([str(a.llvm_bin / 'llvm-readelf.exe'), '-h', str(a.driver)], text=True)
if not re.search(r'Machine:\s+AArch64', header) or not re.search(r'Type:\s+DYN', header):
    raise ValueError('Expected an AArch64 shared library')

evidence = root / 'data/devices/SM-S926B/2026-10-15-cpu-map'
register = json.loads((evidence / 'public/register-map.json').read_bytes())
if register['status'] != 'PASS' or register['addresses_checked'] != 332800:
    raise ValueError('Register-map equivalence test failed')
for field, name in [('reference_header_sha256', 'quasar/tests/fixtures/register-map-v033.h'),
                    ('production_header_sha256', 'quasar/include/quasar_register_map.h'),
                    ('test_source_sha256', 'quasar/tests/register-map-perf.c')]:
    if register[field] != sha((root / name).read_bytes()):
        raise ValueError('Register test source changed: ' + name)
if register['original_log_sha256'] != sha((evidence / 'raw/register-map-perf.log').read_bytes()):
    raise ValueError('Register test evidence changed')
native = json.loads((evidence / 'public/native-results.json').read_bytes())
if native['driver_sha256'] != driver_sha:
    raise ValueError('Native test binary mismatch')
for row in native['records']:
    if row['exit_code'] or not row['counters_stable']:
        raise ValueError('Native test failed: ' + row['name'])
    for suffix, field in [('json', 'original_record_sha256'), ('log', 'original_log_sha256')]:
        if sha((evidence / 'raw' / (row['name'] + '.' + suffix)).read_bytes()) != row[field]:
            raise ValueError('Native evidence changed: ' + row['name'])
    if row['name'].startswith('direct-swapchain-'):
        if row['driver_sha256'] != driver_sha:
            raise ValueError('Swapchain binary mismatch')
        frames = [line for line in row['observed'] if line.startswith('gpu_only_frame=')]
        if len(frames) != 8 or not all('wrong=0 consumer=PASS' in line for line in frames):
            raise ValueError('Swapchain frame check failed')
        if 'ahb_query protected=1 usage=0x4200 cpu_bits=0x0' not in row['observed']:
            raise ValueError('Protected usage changed')

a.output.mkdir(parents=True, exist_ok=False)
baseline = root / 'packages/quasar940-adrenotools/quasar4-swapchain-usage-20261015'
prior = json.loads((baseline / 'package-validation.json').read_bytes())
prior_source = baseline / 'Quasar-v0.3.3-swapchain-source-evidence.zip'
if sha(prior_source.read_bytes()) != prior['source_evidence_zip_sha256']:
    raise ValueError('Baseline source/notices archive changed')
with zipfile.ZipFile(prior_source) as z:
    notices = z.read('THIRD_PARTY_NOTICES.txt')
    licenses = {name: z.read(name) for name in z.namelist() if name.startswith('licenses/')}
meta = json.loads((baseline / 'meta.json').read_bytes())
attribution = meta['description'].partition('\n\nPVRTC1 decoder/reference attribution:')[2]
meta.update(name='Quasar-v0.3.4-cpu', packageVersion='Quasar-v0.3.4-cpu-20261015',
            description='Xclipse 940. Replaces binary-search register-address translation with equivalent direct tables. 332800 equivalence checks passed; isolated CPU lookup microbenchmark about 9.6x faster. Render/readback/guard checks and GPU-only swapchains passed, GPU fault counters stable. No overall FPS gain established; FauxVkTest v0.3.4 validation pending. Retains v0.3.3 swapchain fix. Mesa/BCn migration deferred. Based on Mesa and JimVulkan/radv-xclipse, MIT.\n\nPVRTC1 decoder/reference attribution:' + attribution)
meta_blob = (json.dumps(meta, ensure_ascii=False, indent=2) + '\n').encode()

def archive(path, entries):
    with zipfile.ZipFile(path, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name, data in sorted(entries.items()):
            item = zipfile.ZipInfo(name, date_time=(2026, 10, 15, 0, 0, 0))
            item.compress_type = zipfile.ZIP_DEFLATED
            item.external_attr = 0o644 << 16
            z.writestr(item, data)
    with zipfile.ZipFile(path) as z:
        if z.testzip() is not None:
            raise ValueError('ZIP verification failed')

driver_zip = a.output / 'Quasar-v0.3.4-cpu.zip'
archive(driver_zip, {'meta.json': meta_blob, 'vulkan.quasar.so': a.driver.read_bytes(),
                     'THIRD_PARTY_NOTICES.txt': notices})
entries = {'profile.json': profile_path.read_bytes(), 'THIRD_PARTY_NOTICES.txt': notices, **licenses}
for name in profile['series']:
    f = (profile_path.parent / name).resolve()
    entries['repository/' + f.relative_to(root).as_posix()] = f.read_bytes()
for name in profile['external_quasar_inputs']:
    entries['repository/' + name] = (root / name).read_bytes()
for name, digest in profile['files_lf_sha256'].items():
    if digest is not None:
        entries['prepared-mesa/' + name] = (a.source / name).read_bytes().replace(b'\r\n', b'\n')
for f in (evidence / 'public').glob('*.json'):
    entries['evidence/' + f.name] = f.read_bytes()
for name in ['quasar/tests/register-map-perf.c', 'quasar/tests/fixtures/register-map-v033.h',
             'quasar/scripts/package-cpu-map.py', 'quasar/scripts/build-radv-android.ps1',
             'quasar/tools/vk-renderpass-throughput-bench.c', 'quasar/tools/vk-gpu-only-swapchain-probe.c',
             'quasar/tools/vk-image-memory-probe.c', 'quasar/tools/vk-scenes.c', 'quasar/tools/vk-async-upload.inc',
             'quasar/radv-integration/magellan-quasar4-cpu-map/README.md']:
    entries['repository/' + name] = (root / name).read_bytes()
source_zip = a.output / 'Quasar-v0.3.4-cpu-source-evidence.zip'
archive(source_zip, entries)
for name, data in [('meta.json', meta_blob), ('profile.json', profile_path.read_bytes()),
                   ('THIRD_PARTY_NOTICES.txt', notices)]:
    (a.output / name).write_bytes(data)
shutil.copyfile(a.driver, a.output / 'vulkan.quasar.so')
result = {'version': 'v0.3.4', 'status': profile['status'], 'driver_sha256': driver_sha,
          'driver_bytes': a.driver.stat().st_size, 'source_profile_sha256': sha(profile_path.read_bytes()),
          'adrenotools_zip_sha256': sha(driver_zip.read_bytes()),
          'source_evidence_zip_sha256': sha(source_zip.read_bytes()),
          'patches_verified': len(profile['series']), 'source_entries_verified': len(profile['files_lf_sha256']),
          'external_inputs_verified': len(profile['external_quasar_inputs']),
          'rebuilt_equals_tested_binary': True, 'fauxvktest': 'PENDING_USER_TEST',
          'overall_fps_gain_established': False, 'physical_scanout_tested': False,
          'game_tested': False, 'cts_tested': False, 'delivery': 'LOCAL_ONLY'}
(a.output / 'package-validation.json').write_bytes((json.dumps(result, indent=2) + '\n').encode())
print(json.dumps(result, indent=2))
