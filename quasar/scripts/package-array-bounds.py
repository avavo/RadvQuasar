"""Verify and package the measured Quasar v0.3.7 compute change."""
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
p.add_argument('--upstream-bounds', type=Path, required=True)
p.add_argument('--llvm-bin', type=Path, required=True)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
sha = lambda data: hashlib.sha256(data).hexdigest()
folder = root / 'quasar/radv-integration/magellan-quasar4-array-bounds'
profile_path = folder / 'profile.json'
profile = json.loads(profile_path.read_bytes())
parent_path = root / 'quasar/radv-integration/magellan-quasar4-compute-perf/profile.json'
parent = json.loads(parent_path.read_bytes())
if sha(parent_path.read_bytes()) != profile['parent_profile_sha256']:
    raise ValueError('Parent profile changed')
if any(profile[k] != parent[k] for k in ['base', 'radv_build_id_override', 'external_quasar_inputs']):
    raise ValueError('Unexpected base/build ID/external change')
expected_series = [n if n.startswith('../') else '../magellan-quasar4-compute-perf/' + n for n in parent['series']]
if profile['series'] != expected_series + ['0041-resolve-array-index-bounds.patch']:
    raise ValueError('Unexpected patch series')
if profile['pipeline_cache_abi'] != 'quasar-array-bounds-abi-v6':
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
if b'quasar-array-bounds-abi-v6\0' not in a.driver.read_bytes():
    raise ValueError('New cache ABI absent from library')

evidence = root / 'data/devices/SM-S926B/2026-10-15-array-bounds'
native = json.loads((evidence / 'public/native-results.json').read_bytes())
perf_path = evidence / 'public/compute-performance.json'
perf = json.loads(perf_path.read_bytes())
if native['status'] != 'PASS' or native['driver_sha256'] != driver_sha or len(native['records']) != 17:
    raise ValueError('Native evidence mismatch')
if sha(perf_path.read_bytes()) != profile['performance_evidence_sha256'] or perf['driver_sha256'] != driver_sha:
    raise ValueError('Performance evidence changed')
for name, digest in native['test_inputs'].items():
    if sha((root / name).read_bytes()) != digest:
        raise ValueError('Test input changed: ' + name)
layout = json.loads((evidence / 'public/compiler-layout.json').read_bytes())
if sha((evidence / 'public/compiler-layout.json').read_bytes()) != profile['compiler_layout_evidence_sha256']:
    raise ValueError('Compiler layout evidence changed')
records = {r['name']: r for r in native['records'] + perf['records'] + [layout['baseline']['record']]}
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
for mode, prefix, expected_driver in [('baseline', 'v036', perf['baseline_driver_sha256']), ('candidate', 'bounds', driver_sha)]:
    values = []
    for i in [1, 2, 3]:
        name = f'idle-{prefix}-{i}'
        raw = json.loads((evidence / 'raw' / (name + '.json')).read_bytes())
        text = (evidence / 'raw' / (name + '.log')).read_text()
        if raw['driver_sha256'] != expected_driver or float(raw['temperature_before']) > 50:
            raise ValueError('Performance driver/temperature mismatch')
        expected_env = {'MESA_SHADER_CACHE_DISABLE': 'true', 'QUASAR_NBODY_BATCH': '8',
                        'QUASAR_NBODY_SHARED': '1024', 'QUASAR_NBODY_ONLY_HEAVY': '1'}
        if any(raw['environment'].get(k) != v for k, v in expected_env.items()):
            raise ValueError('Performance protocol mismatch')
        samples = [dict(re.findall(r'(\w+)=([^ ]+)', line)) for line in text.splitlines() if line.startswith('nbody_sample')][1:]
        if len(samples) != 7 or any(row['gpu_clock_raw'] != '800000' or row['gpu_max_clock_raw'] != '800000' for row in samples):
            raise ValueError('Measured GPU clock mismatch')
        values.append(float(re.findall(r'nbody_bench=PASS[^\n]*gpu_ms=([\d.]+)', text)[0]))
    if values != perf[mode + '_runs_ms'] or statistics.median(values) != perf[mode + '_median_ms']:
        raise ValueError('Performance summary mismatch')
reduction = 100 * (1 - perf['candidate_median_ms'] / perf['baseline_median_ms'])
if abs(reduction - perf['reduction_percent']) > 1e-8:
    raise ValueError('Reduction mismatch')
for mode, expected in [('baseline', [16384, 16384, 16384]), ('candidate', [2048, 4096, 4096])]:
    row = layout[mode]['record']
    text = (evidence / 'raw' / (row['name'] + '.log')).read_text()
    actual = [int(v) for v in re.findall(r'shared_size: (\d+)', text)]
    if actual != expected or layout[mode]['shared_size_bytes'] != expected:
        raise ValueError('Compiled shared allocation mismatch')
if layout['cache_uuid']['baseline'] == layout['cache_uuid']['candidate']:
    raise ValueError('Cache identities must differ')
bounds_name = 'src/compiler/nir/nir_split_vars.c'
upstream_bounds = a.upstream_bounds.read_bytes().replace(b'\r\n', b'\n')
if sha(upstream_bounds) != profile['pre_patch_files_lf_sha256'][bounds_name]:
    raise ValueError('Original upstream bounds source changed')
if sha(upstream_bounds) != profile['upstream_original_identity']['lf_sha256'] or profile['upstream_original_identity']['commit'] != profile['base']:
    raise ValueError('Upstream source identity mismatch')

prior = root / 'packages/quasar940-adrenotools/quasar4-compute-perf-20261015'
prior_validation = json.loads((prior / 'package-validation.json').read_bytes())
prior_zip = prior / 'Quasar-v0.3.6-compute-source-evidence.zip'
if sha(prior_zip.read_bytes()) != prior_validation['source_evidence_zip_sha256']:
    raise ValueError('Parent source/notices archive changed')
with zipfile.ZipFile(prior_zip) as z:
    notices = z.read('THIRD_PARTY_NOTICES.txt')
    licenses = {n: z.read(n) for n in z.namelist() if n.startswith('licenses/')}
    with tempfile.TemporaryDirectory(prefix='quasar-compute-replay-') as temp:
        for name in profile['changed_from_parent']:
            f = Path(temp) / name
            f.parent.mkdir(parents=True, exist_ok=True)
            f.write_bytes(upstream_bounds if name == bounds_name else z.read('prepared-mesa/' + name))
        subprocess.run(['git', '-C', temp, 'apply', '--check', str(folder / profile['series'][-1])], check=True)
        subprocess.run(['git', '-C', temp, 'apply', str(folder / profile['series'][-1])], check=True)
        for name in profile['changed_from_parent']:
            if sha((Path(temp) / name).read_bytes().replace(b'\r\n', b'\n')) != profile['files_lf_sha256'][name]:
                raise ValueError('Patch replay differs: ' + name)
notices += b'\nQuasar v0.3.7 resolves bit-exact mov/vec chains before Mesa NIR array-bound analysis and advances the compiler cache ABI. Existing Mesa authorship and license notices remain.\n'
meta = json.loads((prior / 'meta.json').read_bytes())
attribution = meta['description'].partition('\n\nPVRTC1 decoder/reference attribution:')[2]
meta.update(name='Quasar-v0.3.7-bounds', packageVersion='Quasar-v0.3.7-bounds-20261015', description='Xclipse 940. Fix NIR array-index bound analysis through bit-exact mov/vec chains. N-body shared allocation drops from 16KiB to 4KiB at group 256. Three matched-clock comparisons reduced isolated heavy velocity compute GPU time by 11.1% versus v0.3.6; not whole-frame FPS. Twenty new shared/private array cases and native HDR, OIT, clear, draw, compute and GPU-only presentation checks passed. New pipeline cache identity. Faux v0.3.7 and games pending. Same Mesa base and BCn. Based on Mesa and JimVulkan/radv-xclipse, MIT.\n\nPVRTC1 decoder/reference attribution:' + attribution)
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
driver_zip = a.output / 'Quasar-v0.3.7-bounds.zip'
archive(driver_zip, {'meta.json': meta_blob, 'vulkan.quasar.so': a.driver.read_bytes(), 'THIRD_PARTY_NOTICES.txt': notices})
entries = {'profile.json': profile_path.read_bytes(), 'THIRD_PARTY_NOTICES.txt': notices, 'upstream-base/' + bounds_name: upstream_bounds, **licenses}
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
          'quasar/scripts/package-array-bounds.py', 'quasar/scripts/build-radv-android.ps1',
          'quasar/tests/graphics/scenes/perf-hdr-pattern.frag', 'quasar/tests/graphics/scenes/perf-hdr-blur.frag',
          'quasar/tests/graphics/scenes/fstri.vert', 'quasar/tests/graphics/scenes/perf-solid.frag',
          'quasar/radv-integration/magellan-quasar4-array-bounds/README.md',
          'data/devices/SM-S926B/2026-10-15-array-bounds/README.md']
for name in extras:
    entries['repository/' + name] = (root / name).read_bytes()
source_zip = a.output / 'Quasar-v0.3.7-bounds-source-evidence.zip'
archive(source_zip, entries)
for name, data in [('meta.json', meta_blob), ('profile.json', profile_path.read_bytes()), ('THIRD_PARTY_NOTICES.txt', notices)]:
    (a.output / name).write_bytes(data)
shutil.copyfile(a.driver, a.output / 'vulkan.quasar.so')
result = {'version': 'v0.3.7', 'status': profile['status'], 'driver_sha256': driver_sha,
          'driver_bytes': a.driver.stat().st_size, 'source_profile_sha256': sha(profile_path.read_bytes()),
          'adrenotools_zip_sha256': sha(driver_zip.read_bytes()), 'source_evidence_zip_sha256': sha(source_zip.read_bytes()),
          'patches_verified': len(profile['series']), 'source_entries_verified': len(profile['files_lf_sha256']),
          'external_inputs_verified': len(profile['external_quasar_inputs']), 'rebuilt_equals_tested_binary': True,
          'native_records_verified': len(native['records']), 'unique_raw_records_verified': len(records),
          'last_patch_replay_verified': True, 'cache_uuid': layout['cache_uuid'], 'elf_needed': needed,
          'fauxvktest': 'PENDING_USER_TEST', 'overall_fps_gain_established': False, 'game_tested': False,
          'cts_tested': False, 'physical_scanout_tested': False, 'delivery': 'LOCAL_ONLY'}
(a.output / 'package-validation.json').write_text(json.dumps(result, indent=2) + '\n', newline='\n')
print(json.dumps(result, indent=2))
