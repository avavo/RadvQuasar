"""Package the Quasar diagnostics replacement driver, requiring recorded proof for GPU-tested status."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import struct
import subprocess
import zipfile

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--build', type=Path, required=True)
p.add_argument('--validation', type=Path, required=True)
p.add_argument('--host-validation', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
p.add_argument('--llvm-bin', type=Path, required=True)
p.add_argument('--device-evidence', type=Path, required=True, help='Verified native records and pixel readbacks')
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
profile = root / 'quasar/radv-integration/magellan-quasar4-own-diag/profile.json'
manifest = json.loads(profile.read_text(encoding='utf-8'))
validation = json.loads(a.validation.read_text(encoding='utf-8'))
host = json.loads(a.host_validation.read_text(encoding='utf-8'))
source = Path(json.loads((a.build / 'quasar-radv-build-manifest.json').read_text(encoding='utf-8-sig'))['source'])
sha = lambda data: hashlib.sha256(data).hexdigest()
library = a.build / 'vulkan.quasar.so'
data = library.read_bytes()
if validation['status'] != 'PASS' or host['status'] != 'PASS' or not validation['build_up_to_date']:
    raise ValueError('Missing replacement/build/host validation')
if sha(data) != validation['driver_sha256'] or sha(profile.read_bytes()) != validation['source_profile_sha256']:
    raise ValueError('Validated artifact/profile changed')
if sha((root / 'quasar/src/quasar_diagnostics.c').read_bytes()) != host['module_sha256']:
    raise ValueError('Host-tested module changed')
if sha((root / 'quasar/include/quasar_diagnostics.h').read_bytes()) != host['header_sha256']:
    raise ValueError('Host-tested header changed')
if sha((root / 'quasar/tests/diagnostics-host.cpp').read_bytes()) != host['harness_sha256']:
    raise ValueError('Host harness changed')
if host['cases'] != 9 or host['threads'] != 64:
    raise ValueError('Host coverage incomplete')
for name, digest in manifest['files_lf_sha256'].items():
    path = source / name
    actual = sha(path.read_bytes().replace(b'\r\n',b'\n')) if path.exists() else None
    if actual != digest:
        raise ValueError('Source changed: ' + name)
for name, digest in manifest['patch_sha256'].items():
    if sha((profile.parent / name).read_bytes()) != digest:
        raise ValueError('Patch changed: ' + name)
for name, digest in validation['external_quasar_inputs'].items():
    if sha((root / name).read_bytes()) != digest:
        raise ValueError('External input changed: ' + name)
device = None
if a.device_evidence:
    device = json.loads((a.device_evidence / 'validation.json').read_text(encoding='utf-8'))
    declared = manifest['device_validation']
    if device['status'] != 'PASS' or not device['gpu_tested'] or declared['status'] != 'PASS' or not declared['gpu_tested']:
        raise ValueError('Missing native device validation')
    if not sha(data) == device['driver_sha256'] == declared['driver_sha256']:
        raise ValueError('GPU-tested driver differs')
    if sha(profile.read_bytes()) != device['release_source_profile_sha256']:
        raise ValueError('Device release profile differs')
    tested = a.device_evidence / 'profile-tested.json'
    if not sha(tested.read_bytes()) == device['test_source_profile_sha256'] == declared['test_source_profile_sha256']:
        raise ValueError('Tested source profile differs')
    tested_manifest = json.loads(tested.read_text(encoding='utf-8'))
    release_manifest = dict(manifest)
    tested_manifest.pop('device_validation')
    release_manifest.pop('device_validation')
    if tested_manifest != release_manifest or not device['metadata_only_profile_update']:
        raise ValueError('Source changed after GPU tests')
    if len(device['passed_records']) != 53 or len({item['name'] for item in device['passed_records']}) != 53:
        raise ValueError('Native control coverage incomplete')
    if device['native_bc123_exact_pairs'] != 8 or device['astc_option_exact_pairs'] != 8 or device['astc_shader_exact_pairs'] != 6:
        raise ValueError('Pixel comparison coverage incomplete')
    for item in device['passed_records']:
        record_path = a.device_evidence / (item['name'] + '.json')
        log_path = a.device_evidence / (item['name'] + '.log')
        if sha(record_path.read_bytes()) != item['record_sha256'] or sha(log_path.read_bytes()) != item['log_sha256']:
            raise ValueError('Native evidence changed: ' + item['name'])
        record = json.loads(record_path.read_text(encoding='utf-8'))
        if sha((a.device_evidence / (item['name'] + '.android.log')).read_bytes()) != item['android_log_sha256'] or record['android_log_sha256'] != item['android_log_sha256']:
            raise ValueError('Native Android evidence changed')
        if record['exit_code'] or not record['counters_stable'] or record['driver_sha256'] != sha(data):
            raise ValueError('Invalid native execution')
        if record['source_profile_sha256'] != device['test_source_profile_sha256'] or record['counters_before'] != device['counters'] or record['counters_after'] != device['counters']:
            raise ValueError('Native profile/counters differ')
    for item in device['native_readbacks'] + device['astc_artifacts'] + device['skipped_artifacts'] + device['platform_probe_artifacts']:
        if sha((a.device_evidence / item['path']).read_bytes()) != item['sha256']:
            raise ValueError('Pixel/skip evidence changed: ' + item['path'])
    if sha((a.device_evidence / 'bc123-review.json').read_bytes()) != device['bc123_review_sha256']:
        raise ValueError('Native BC1-BC3 review changed')
if data[:6] != b'\x7fELF\x02\x01' or struct.unpack_from('<HH',data,16) != (3,183):
    raise ValueError('Expected little-endian AArch64 shared object')
symbols = subprocess.check_output([str(a.llvm_bin / 'llvm-readelf.exe'),'--dyn-syms',str(library)],text=True)
for name in ('vk_icdGetInstanceProcAddr','vk_icdNegotiateLoaderICDInterfaceVersion','vk_icdGetPhysicalDeviceProcAddr'):
    if name not in symbols:
        raise ValueError('ICD entrypoint missing: ' + name)
dynamic = subprocess.check_output([str(a.llvm_bin / 'llvm-readelf.exe'),'-d',str(library)],text=True)
if 'libc++_shared.so' in dynamic:
    raise ValueError('Unexpected shared C++ runtime dependency')
if a.output.exists():
    raise ValueError('Choose a fresh package output')
a.output.mkdir(parents=True)
parent_meta = root / 'packages/quasar940-adrenotools/quasar4-parity-20261014/meta.json'
meta = json.loads(parent_meta.read_text(encoding='utf-8'))
attribution = meta['description'].partition('\n\nPVRTC1 decoder/reference attribution:')[2]
meta.update(name='Quasar 4 Diagnósticos próprios — candidato', packageVersion='Quasar-v0.2.9-own-diag-candidate-20261014',
            description='Xclipse 940 / MAGELLAN. Candidate code cleanup build. Android build and host resource tests passed. GPU, game and CTS validation remain pending for this binary. BC1-BC3 native, BC4-BC7 GPU compute decode; ASTC optional.\n\nPVRTC1 decoder/reference attribution:' + attribution)
if device:
    meta.update(name='Quasar 4 Diagnósticos próprios', packageVersion='Quasar-v0.2.9-own-diag-20261014',
        description='Xclipse 940 / MAGELLAN. Six old diagnostics files replaced with the Quasar diagnostics module; the old implementation is removed. Per-thread accounting and separate CPU/elapsed clocks. Exact binary passed 53 native controls on SM-S926B, eight BC1-BC3 pixel comparisons with Samsung and eight ASTC-option comparisons with Minimal. GPU fault counters remained unchanged. BC1-BC3 native, BC4-BC7 GPU compute decode; ASTC optional. Game, CTS and physical scanout validation are not claimed.\n\nPVRTC1 decoder/reference attribution:' + attribution)
meta_bytes = (json.dumps(meta,indent=2,ensure_ascii=False)+'\n').encode()
(a.output / 'meta.json').write_bytes(meta_bytes)
shutil.copy2(library, a.output / library.name)

def archive(path, entries):
    with zipfile.ZipFile(path,'w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
        for name, blob in sorted(entries.items()):
            entry = zipfile.ZipInfo(name,date_time=(2026,10,14,0,0,0))
            entry.compress_type = zipfile.ZIP_DEFLATED
            entry.external_attr = 0o644 << 16
            z.writestr(entry,blob)
    with zipfile.ZipFile(path) as z:
        if z.testzip() is not None:
            raise ValueError('ZIP CRC failed')

driver_zip = a.output / ('Quasar-v0.2.9-own-diag-AdrenoTools.zip' if device else 'Quasar-v0.2.9-own-diag-candidate-AdrenoTools.zip')
archive(driver_zip, {'meta.json':meta_bytes,'vulkan.quasar.so':data})
with zipfile.ZipFile(driver_zip) as z:
    if set(z.namelist()) != {'meta.json','vulkan.quasar.so'} or z.read('vulkan.quasar.so') != data:
        raise ValueError('AdrenoTools archive bytes differ')
entries = {'profile.json':profile.read_bytes(),'replacement-validation.json':a.validation.read_bytes(),
           'host-validation.json':a.host_validation.read_bytes(),'README.md':profile.with_name('README.md').read_bytes()}
for name in manifest['series']:
    path = (profile.parent / name).resolve()
    entries['repository/' + path.relative_to(root).as_posix()] = path.read_bytes()
for name in manifest['files_lf_sha256']:
    path = source / name
    if path.is_file():
        entries['prepared-mesa/' + name] = path.read_bytes().replace(b'\r\n',b'\n')
for name in validation['external_quasar_inputs']:
    entries['repository/' + name] = (root / name).read_bytes()
for name in ('prepare-quasar4-own-diag.py','build-quasar4-own-diag.ps1','build-radv-android.ps1',
             'verify-mesa-series.py','verify-quasar-diagnostics.py','test-quasar-diagnostics.py','package-quasar4-own-diag.py'):
    entries['repository/quasar/scripts/' + name] = (root / 'quasar/scripts' / name).read_bytes()
for name in ('LICENSE','NOTICE.md','quasar/tests/diagnostics-host.cpp',
             'quasar/radv-integration/magellan-quasar4-own-diag/profile.json',
             'quasar/radv-integration/magellan-quasar4-own-diag/README.md'):
    entries['repository/' + name] = (root / name).read_bytes()
if device:
    for path in a.device_evidence.rglob('*'):
        if path.is_file():
            entries['gpu-evidence/' + path.relative_to(a.device_evidence).as_posix()] = path.read_bytes()
    for name in ('summarize-own-diag-device.py','review-bc123-device.py','build-parity-probes.py','build-bcn-pattern-probe.ps1'):
        entries['repository/quasar/scripts/' + name] = (root / 'quasar/scripts' / name).read_bytes()
    for name in ('run-device.py','device-tests.py','own-device-tests.py','native-bc123.py','astc-ab.py','profile-tested.json','driver-build.json'):
        entries['laboratory/' + name] = (root / 'quasar/build-own-diag-20261014' / name).read_bytes()
    external_probe_tools = {}
    for manifest_path in (root / 'quasar/build-own-diag-20261014/parity-probes-build.json', root / 'quasar/build-parity-final-bcn-filter-20261014/build-manifest.json', root / 'quasar/build-own-diag-20261014/clock-probe-build.json'):
        probe_manifest = json.loads(manifest_path.read_text(encoding='utf-8-sig'))
        for item in probe_manifest['inputs']:
            path = Path(item['path'])
            if sha(path.read_bytes()) != item['sha256']:
                raise ValueError('Probe source changed')
            if path.resolve().is_relative_to(root.resolve()):
                entries['repository/' + path.resolve().relative_to(root.resolve()).as_posix()] = path.read_bytes()
            else:
                external_probe_tools[path.name] = {'sha256':item['sha256']}
                if path.suffix == '.h':
                    name = 'probe-external-includes/' + item['sha256'][:12] + '-' + path.name
                    entries[name] = path.read_bytes()
                    external_probe_tools[path.name]['archive_path'] = name
        entries['laboratory/' + manifest_path.parent.name + '-' + manifest_path.name] = manifest_path.read_bytes()
    entries['laboratory/external-probe-inputs.json'] = (json.dumps(external_probe_tools,indent=2)+'\n').encode()
source_zip = a.output / 'Quasar-v0.2.9-own-diag-source-evidence.zip'
archive(source_zip,entries)
for path, name in ((profile,'profile.json'),(a.validation,'replacement-validation.json'),(a.host_validation,'host-validation.json')):
    shutil.copy2(path,a.output / name)
result = {'status':'CANDIDATE', 'build_tested':True,'host_tested':True,'gpu_tested':False,'game_tested':False,'cts_tested':False,
          'driver_sha256':sha(data),'driver_bytes':len(data),'profile_sha256':sha(profile.read_bytes()),
          'adrenotools_zip_sha256':sha(driver_zip.read_bytes()),'source_evidence_zip_sha256':sha(source_zip.read_bytes()),
          'archive_root_entries':['meta.json','vulkan.quasar.so'],'delivery':'LOCAL_ONLY'}
if device:
    result.update(status='PASS', gpu_tested=True, device_validation_sha256=sha((a.device_evidence / 'validation.json').read_bytes()),
        test_source_profile_sha256=device['test_source_profile_sha256'], metadata_only_profile_update=True,
        native_passed_records=53, native_bc123_exact_pairs=8, astc_option_exact_pairs=8, astc_shader_exact_pairs=6)
    shutil.copy2(a.device_evidence / 'validation.json', a.output / 'gpu-validation.json')
(a.output / 'elf-dynamic.txt').write_text(dynamic)
(a.output / 'package.json').write_text(json.dumps(result,indent=2)+'\n')
print(f'quasar_diagnostics_package={result["status"]} driver={result["driver_sha256"][:12]} ZIP={driver_zip}')
