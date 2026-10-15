"""Verify and package the measured Quasar v0.3.5 performance changes."""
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
folder = root / 'quasar/radv-integration/magellan-quasar4-performance'
profile_path = folder / 'profile.json'
profile = json.loads(profile_path.read_bytes())
parent_path = root / 'quasar/radv-integration/magellan-quasar4-cpu-map/profile.json'
parent = json.loads(parent_path.read_bytes())
if sha(parent_path.read_bytes()) != profile['parent_profile_sha256']:
    raise ValueError('Parent profile changed')
for field in ['base', 'pipeline_cache_abi', 'radv_build_id_override']:
    if profile[field] != parent[field]:
        raise ValueError('Unexpected base/cache change: ' + field)
if profile['series'][:-1] != parent['series'] or profile['series'][-1] != '0039-linear-load-clear-fill.patch':
    raise ValueError('Unexpected patch series')
for name, digest in profile['patch_sha256'].items():
    if sha((folder / name).read_bytes()) != digest:
        raise ValueError('Patch changed: ' + name)
for name, digest in profile['external_quasar_inputs'].items():
    if sha((root / name).read_bytes()) != digest:
        raise ValueError('External input changed: ' + name)
for name, digest in profile['files_lf_sha256'].items():
    f = a.source / name
    actual = sha(f.read_bytes().replace(b'\r\n', b'\n')) if f.exists() else None
    if actual != digest:
        raise ValueError('Frozen Mesa source changed: ' + name)
driver_sha = sha(a.driver.read_bytes())
if driver_sha != profile['device_validation']['driver_sha256']:
    raise ValueError('Driver differs from tested library')
with tempfile.TemporaryDirectory(prefix='quasar-perf-package-') as temp:
    stripped = Path(temp) / 'driver.so'
    subprocess.run([str(a.llvm_bin / 'llvm-strip.exe'), '--strip-unneeded', '-o', str(stripped), str(a.unstripped)], check=True)
    if stripped.read_bytes() != a.driver.read_bytes():
        raise ValueError('Built, stripped and tested libraries differ')
header = subprocess.check_output([str(a.llvm_bin / 'llvm-readelf.exe'), '-h', str(a.driver)], text=True)
if not re.search(r'Machine:\s+AArch64', header) or not re.search(r'Type:\s+DYN', header):
    raise ValueError('Expected an AArch64 shared library')

evidence = root / 'data/devices/SM-S926B/2026-10-15-performance'
native = json.loads((evidence / 'public/native-results.json').read_bytes())
if native['status'] != 'PASS' or native['driver_sha256'] != driver_sha or len(native['records']) != 13:
    raise ValueError('Native evidence mismatch')
for row in native['records']:
    if row['exit_code'] or not row['counters_stable'] or row['driver_sha256'] != driver_sha:
        raise ValueError('Failed native evidence: ' + row['name'])
    for suffix, field in [('json', 'record_sha256'), ('log', 'log_sha256')]:
        if sha((evidence / 'raw' / (row['name'] + '.' + suffix)).read_bytes()) != row[field]:
            raise ValueError('Raw evidence changed: ' + row['name'])
    raw = json.loads((evidence / 'raw' / (row['name'] + '.json')).read_bytes())
    if raw['probe_sha256'] != row['probe_sha256'] or raw['gpu_before'] != raw['gpu_after']:
        raise ValueError('Probe/counter mismatch')
options = json.loads((evidence / 'public/options-performance.json').read_bytes())
if options['status'] != 'PASS':
    raise ValueError('Options tests failed')
for name, digest in options['inputs'].items():
    if sha((root / name).read_bytes()) != digest:
        raise ValueError('Options test source changed: ' + name)
if sha((evidence / 'raw/host-validation.json').read_bytes()) != options['host_validation_sha256']:
    raise ValueError('Host validation changed')
for row in options['runs']:
    for suffix, field in [('json', 'record_sha256'), ('log', 'log_sha256')]:
        if sha((evidence / 'raw' / (row['name'] + '.' + suffix)).read_bytes()) != row[field]:
            raise ValueError('Options measurement changed')
clear = json.loads((evidence / 'public/clear-performance.json').read_bytes())
if clear['status'] != 'PASS' or clear['driver_sha256'] != driver_sha:
    raise ValueError('Clear performance evidence mismatch')

prior = root / 'packages/quasar940-adrenotools/quasar4-cpu-map-20261015'
prior_validation = json.loads((prior / 'package-validation.json').read_bytes())
prior_zip = prior / 'Quasar-v0.3.4-cpu-source-evidence.zip'
if sha(prior_zip.read_bytes()) != prior_validation['source_evidence_zip_sha256']:
    raise ValueError('Parent source/notices archive changed')
with zipfile.ZipFile(prior_zip) as z:
    notices = z.read('THIRD_PARTY_NOTICES.txt')
    licenses = {name: z.read(name) for name in z.namelist() if name.startswith('licenses/')}
notices += ("\nQuasar v0.3.5 linear loadOp clear optimization adapts JimVulkan's experimental "
            "radv_try_fill_clear_color, MIT, commit e4b202ed06e1cf0170d436e01b0ff633036de7d6, "
            "src/amd/vulkan/meta/radv_meta_clear.c. Additional Quasar eligibility guards and tests.\n").encode()
meta = json.loads((prior / 'meta.json').read_bytes())
attribution = meta['description'].partition('\n\nPVRTC1 decoder/reference attribution:')[2]
meta.update(name='Quasar-v0.3.5-perf', packageVersion='Quasar-v0.3.5-perf-20261015',
            description='Xclipse 940. Faster eligible complete linear attachment loadOp clears (>=1MiB), adapted from JimVulkan; concurrent option-cache hits no longer acquire a global lock. Isolated large linear-clear GPU times reduced about 23-40%; not overall FPS. Native clear, draw, HDR, compute and GPU-only presentation probes passed with readback and stable fault counters. Faux v0.3.5 and games pending. Same Mesa base and BCn as v0.3.4; Mesa/BCn migration deferred. Based on Mesa and JimVulkan/radv-xclipse, MIT.\n\nPVRTC1 decoder/reference attribution:' + attribution)
meta_blob = (json.dumps(meta, ensure_ascii=False, indent=2) + '\n').encode()

def archive(path, entries):
    with zipfile.ZipFile(path, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name, data in sorted(entries.items()):
            info = zipfile.ZipInfo(name, date_time=(2026, 10, 15, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o644 << 16
            z.writestr(info, data)
    with zipfile.ZipFile(path) as z:
        if z.testzip() is not None:
            raise ValueError('ZIP verification failed')

a.output.mkdir(parents=True, exist_ok=False)
driver_zip = a.output / 'Quasar-v0.3.5-perf.zip'
archive(driver_zip, {'meta.json': meta_blob, 'vulkan.quasar.so': a.driver.read_bytes(), 'THIRD_PARTY_NOTICES.txt': notices})
entries = {'profile.json': profile_path.read_bytes(), 'THIRD_PARTY_NOTICES.txt': notices, **licenses}
for name in profile['series']:
    f = (folder / name).resolve()
    entries['repository/' + f.relative_to(root).as_posix()] = f.read_bytes()
for name in profile['external_quasar_inputs']:
    entries['repository/' + name] = (root / name).read_bytes()
for name, digest in profile['files_lf_sha256'].items():
    if digest is not None:
        entries['prepared-mesa/' + name] = (a.source / name).read_bytes().replace(b'\r\n', b'\n')
for f in (evidence / 'public').glob('*.json'):
    entries['evidence/' + f.name] = f.read_bytes()
extras = ['quasar/tests/options-host.c', 'quasar/tests/options-perf.c', 'quasar/tests/fixtures/options-v034.c',
          'quasar/scripts/test-quasar-options.py', 'quasar/scripts/package-performance.py', 'quasar/scripts/build-radv-android.ps1',
          'quasar/tools/vk-renderpass-throughput-bench.c', 'quasar/tools/vk-gpu-only-swapchain-probe.c',
          'quasar/tools/vk-linear-clear-probe.c', 'quasar/tools/vk-hdr-throughput-bench.c', 'quasar/tools/vk-nbody-throughput-bench.c',
          'quasar/tools/vk-image-memory-probe.c', 'quasar/tools/vk-scenes.c', 'quasar/tools/vk-async-upload.inc',
          'quasar/tests/graphics/scenes/perf-hdr-pattern.frag', 'quasar/tests/graphics/scenes/perf-hdr-blur.frag',
          'quasar/tests/graphics/scenes/fstri.vert', 'quasar/tests/graphics/scenes/perf-solid.frag',
          'quasar/radv-integration/magellan-quasar4-performance/README.md',
          'data/devices/SM-S926B/2026-10-15-performance/README.md']
for name in extras:
    entries['repository/' + name] = (root / name).read_bytes()
source_zip = a.output / 'Quasar-v0.3.5-perf-source-evidence.zip'
archive(source_zip, entries)
for name, data in [('meta.json', meta_blob), ('profile.json', profile_path.read_bytes()), ('THIRD_PARTY_NOTICES.txt', notices)]:
    (a.output / name).write_bytes(data)
shutil.copyfile(a.driver, a.output / 'vulkan.quasar.so')
result = {'version': 'v0.3.5', 'status': profile['status'], 'driver_sha256': driver_sha,
          'driver_bytes': a.driver.stat().st_size, 'source_profile_sha256': sha(profile_path.read_bytes()),
          'adrenotools_zip_sha256': sha(driver_zip.read_bytes()), 'source_evidence_zip_sha256': sha(source_zip.read_bytes()),
          'patches_verified': len(profile['series']), 'source_entries_verified': len(profile['files_lf_sha256']),
          'external_inputs_verified': len(profile['external_quasar_inputs']), 'rebuilt_equals_tested_binary': True,
          'native_records_verified': len(native['records']), 'fauxvktest': 'PENDING_USER_TEST',
          'overall_fps_gain_established': False, 'game_tested': False, 'cts_tested': False,
          'physical_scanout_tested': False, 'delivery': 'LOCAL_ONLY'}
(a.output / 'package-validation.json').write_text(json.dumps(result, indent=2) + '\n', newline='\n')
print(json.dumps(result, indent=2))
