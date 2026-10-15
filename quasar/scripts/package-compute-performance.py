"""Verify and package the measured Quasar v0.3.6 compute change."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import statistics
import subprocess
import tempfile
import zipfile

p = argparse.ArgumentParser(description=__doc__)
for name in ['source', 'unstripped', 'driver', 'output']:
    p.add_argument(name, type=Path)
p.add_argument('--llvm-bin', type=Path, required=True)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
sha = lambda data: hashlib.sha256(data).hexdigest()
folder = root / 'quasar/radv-integration/magellan-quasar4-compute-perf'
profile_path = folder / 'profile.json'
profile = json.loads(profile_path.read_bytes())
parent_path = root / 'quasar/radv-integration/magellan-quasar4-performance/profile.json'
parent = json.loads(parent_path.read_bytes())
if sha(parent_path.read_bytes()) != profile['parent_profile_sha256']:
    raise ValueError('Parent profile changed')
if any(profile[k] != parent[k] for k in ['base', 'radv_build_id_override', 'external_quasar_inputs']):
    raise ValueError('Unexpected base/build ID/external change')
expected_series = [n if n.startswith('../') else '../magellan-quasar4-performance/' + n for n in parent['series']]
if profile['series'] != expected_series + ['0040-xclipse940-compute-unroll.patch']:
    raise ValueError('Unexpected patch series')
if profile['pipeline_cache_abi'] != 'quasar-compute-unroll-abi-v5':
    raise ValueError('Expected new compiler cache ABI')
for name, digest in profile['patch_sha256'].items():
    if sha((folder / name).read_bytes()) != digest:
        raise ValueError('Patch changed: ' + name)
for name, digest in profile['external_quasar_inputs'].items():
    if sha((root / name).read_bytes()) != digest:
        raise ValueError('External source changed: ' + name)
for name, digest in profile['files_lf_sha256'].items():
    f = a.source / name
    if (sha(f.read_bytes().replace(b'\r\n', b'\n')) if f.exists() else None) != digest:
        raise ValueError('Prepared Mesa source changed: ' + name)

driver_sha = sha(a.driver.read_bytes())
if driver_sha != profile['device_validation']['driver_sha256']:
    raise ValueError('Driver differs from tested library')
with tempfile.TemporaryDirectory(prefix='quasar-compute-package-') as temp:
    stripped = Path(temp) / 'driver.so'
    subprocess.run([str(a.llvm_bin / 'llvm-strip.exe'), '--strip-unneeded', '-o', str(stripped), str(a.unstripped)], check=True)
    if stripped.read_bytes() != a.driver.read_bytes():
        raise ValueError('Unstripped and tested binaries differ')
header = subprocess.check_output([str(a.llvm_bin / 'llvm-readelf.exe'), '-h', str(a.driver)], text=True)
dynamic = subprocess.check_output([str(a.llvm_bin / 'llvm-readelf.exe'), '-d', str(a.driver)], text=True)
if not re.search(r'Machine:\s+AArch64', header) or not re.search(r'Type:\s+DYN', header):
    raise ValueError('Expected AArch64 shared library')
needed = re.findall(r'\(NEEDED\).*?\[(.*?)\]', dynamic)
if set(needed) != {'libhardware.so', 'liblog.so', 'libnativewindow.so', 'libsync.so', 'libm.so', 'libdl.so', 'libc.so'}:
    raise ValueError('Unexpected dependencies: ' + str(needed))
if b'quasar-compute-unroll-abi-v5\0' not in a.driver.read_bytes():
    raise ValueError('New cache ABI absent from library')

evidence = root / 'data/devices/SM-S926B/2026-10-15-compute-performance'
native = json.loads((evidence / 'public/native-results.json').read_bytes())
perf_path = evidence / 'public/compute-performance.json'
perf = json.loads(perf_path.read_bytes())
if native['status'] != 'PASS' or native['driver_sha256'] != driver_sha or len(native['records']) != 15:
    raise ValueError('Native evidence mismatch')
if sha(perf_path.read_bytes()) != profile['performance_evidence_sha256'] or perf['driver_sha256'] != driver_sha:
    raise ValueError('Performance evidence changed')
for name, digest in native['test_inputs'].items():
    if sha((root / name).read_bytes()) != digest:
        raise ValueError('Test input changed: ' + name)
records = {r['name']: r for r in native['records'] + perf['records']}
for name, row in records.items():
    if row['exit_code'] or not row['counters_stable'] or row['concurrent_faux']:
        raise ValueError('Failed/concurrent evidence: ' + name)
    for suffix, field in [('json', 'record_sha256'), ('log', 'log_sha256')]:
        if sha((evidence / 'raw' / (name + '.' + suffix)).read_bytes()) != row[field]:
            raise ValueError('Raw record changed: ' + name)
    raw = json.loads((evidence / 'raw' / (name + '.json')).read_bytes())
    if raw['driver_sha256'] != row['driver_sha256'] or raw['probe_sha256'] != row['probe_sha256']:
        raise ValueError('Binary identity mismatch: ' + name)
    if raw['gpu_before'] != raw['gpu_after'] or raw['concurrent_faux_before'] or raw['concurrent_faux_after']:
        raise ValueError('Fault/concurrency mismatch: ' + name)
for j, case in enumerate(perf['cases']):
    for mode, expected_driver in [('baseline', perf['baseline_driver_sha256']), ('candidate', driver_sha)]:
        values = []
        for i in [1, 2, 3]:
            name = f'batch-1024-{mode}-{i}'
            raw = json.loads((evidence / 'raw' / (name + '.json')).read_bytes())
            text = (evidence / 'raw' / (name + '.log')).read_text()
            if raw['driver_sha256'] != expected_driver or float(raw['temperature_before']) > 50:
                raise ValueError('Performance driver/temperature mismatch')
            env = raw['environment']
            if any(env.get(k) != v for k, v in {'MESA_SHADER_CACHE_DISABLE': 'true', 'QUASAR_NBODY_BATCH': '32', 'QUASAR_NBODY_SHARED': '1024', 'QUASAR_NBODY_HEAVY': '1'}.items()):
                raise ValueError('Performance protocol mismatch')
            values.append(float(re.findall(r'nbody_bench=PASS[^\n]*gpu_ms=([\d.]+)', text)[j]))
        if values != case[mode + '_runs_ms'] or statistics.median(values) != case[mode + '_median_ms']:
            raise ValueError('Performance summary mismatch')
    reduction = 100 * (1 - case['candidate_median_ms'] / case['baseline_median_ms'])
    if abs(reduction - case['reduction_percent']) > 1e-8:
        raise ValueError('Reduction mismatch')
if perf['cache_uuid']['baseline'] == perf['cache_uuid']['candidate']:
    raise ValueError('Cache identities must differ')

prior = root / 'packages/quasar940-adrenotools/quasar4-performance-20261015'
prior_validation = json.loads((prior / 'package-validation.json').read_bytes())
prior_zip = prior / 'Quasar-v0.3.5-perf-source-evidence.zip'
if sha(prior_zip.read_bytes()) != prior_validation['source_evidence_zip_sha256']:
    raise ValueError('Parent source/notices archive changed')
with zipfile.ZipFile(prior_zip) as z:
    notices = z.read('THIRD_PARTY_NOTICES.txt')
    licenses = {n: z.read(n) for n in z.namelist() if n.startswith('licenses/')}
    with tempfile.TemporaryDirectory(prefix='quasar-compute-replay-') as temp:
        for name in profile['changed_from_parent']:
            f = Path(temp) / name
            f.parent.mkdir(parents=True, exist_ok=True)
            f.write_bytes(z.read('prepared-mesa/' + name))
        subprocess.run(['git', '-C', temp, 'apply', '--check', str(folder / profile['series'][-1])], check=True)
        subprocess.run(['git', '-C', temp, 'apply', str(folder / profile['series'][-1])], check=True)
        for name in profile['changed_from_parent']:
            if sha((Path(temp) / name).read_bytes().replace(b'\r\n', b'\n')) != profile['files_lf_sha256'][name]:
                raise ValueError('Patch replay differs: ' + name)
notices += b'\nQuasar v0.3.6 changes the Xclipse940 compute NIR aggressive unroll limit to 256 and advances the cache ABI; Mesa compiler passes remain upstream code.\n'
meta = json.loads((prior / 'meta.json').read_bytes())
attribution = meta['description'].partition('\n\nPVRTC1 decoder/reference attribution:')[2]
meta.update(name='Quasar-v0.3.6-compute', packageVersion='Quasar-v0.3.6-compute-20261015', description='Xclipse 940. Compute aggressive loop unroll limit 256; new pipeline cache identity. Repeated isolated N-body velocity compute with 256 threads and shared array 1024 took 15.4% less GPU time at 18432 particles and 18.0% less at 36864, against v0.3.5. Not whole-frame FPS; Faux v0.3.6 and games pending. Native compute, OIT resolve, HDR, clear, draw and GPU-only presentation checks passed. Preserves v0.3.5 changes. Same Mesa base and BCn; migration deferred. Based on Mesa and JimVulkan/radv-xclipse, MIT.\n\nPVRTC1 decoder/reference attribution:' + attribution)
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
driver_zip = a.output / 'Quasar-v0.3.6-compute.zip'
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
extras = [*native['test_inputs'], 'quasar/tools/vk-async-upload.inc',
          'quasar/scripts/package-compute-performance.py', 'quasar/scripts/build-radv-android.ps1',
          'quasar/tests/graphics/scenes/perf-hdr-pattern.frag', 'quasar/tests/graphics/scenes/perf-hdr-blur.frag',
          'quasar/tests/graphics/scenes/fstri.vert', 'quasar/tests/graphics/scenes/perf-solid.frag',
          'quasar/radv-integration/magellan-quasar4-compute-perf/README.md',
          'data/devices/SM-S926B/2026-10-15-compute-performance/README.md']
for name in extras:
    entries['repository/' + name] = (root / name).read_bytes()
source_zip = a.output / 'Quasar-v0.3.6-compute-source-evidence.zip'
archive(source_zip, entries)
for name, data in [('meta.json', meta_blob), ('profile.json', profile_path.read_bytes()), ('THIRD_PARTY_NOTICES.txt', notices)]:
    (a.output / name).write_bytes(data)
shutil.copyfile(a.driver, a.output / 'vulkan.quasar.so')
result = {'version': 'v0.3.6', 'status': profile['status'], 'driver_sha256': driver_sha,
          'driver_bytes': a.driver.stat().st_size, 'source_profile_sha256': sha(profile_path.read_bytes()),
          'adrenotools_zip_sha256': sha(driver_zip.read_bytes()), 'source_evidence_zip_sha256': sha(source_zip.read_bytes()),
          'patches_verified': len(profile['series']), 'source_entries_verified': len(profile['files_lf_sha256']),
          'external_inputs_verified': len(profile['external_quasar_inputs']), 'rebuilt_equals_tested_binary': True,
          'native_records_verified': len(native['records']), 'unique_raw_records_verified': len(records),
          'last_patch_replay_verified': True, 'cache_uuid': perf['cache_uuid'], 'elf_needed': needed,
          'fauxvktest': 'PENDING_USER_TEST', 'overall_fps_gain_established': False, 'game_tested': False,
          'cts_tested': False, 'physical_scanout_tested': False, 'delivery': 'LOCAL_ONLY'}
(a.output / 'package-validation.json').write_text(json.dumps(result, indent=2) + '\n', newline='\n')
print(json.dumps(result, indent=2))
