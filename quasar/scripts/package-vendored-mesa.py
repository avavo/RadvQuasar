"""Package the tested vendored Mesa build with complete source and public evidence."""
import argparse
import datetime
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser(description=__doc__)
for name in ['driver', 'unstripped', 'llvm_bin', 'private_evidence', 'output']:
    parser.add_argument('--' + name.replace('_', '-'), type=Path, required=True)
parser.add_argument('--refresh-evidence', action='store_true')
parser.add_argument('--version', default='0.4.0')
parser.add_argument('--name', default='Quasar-v0.4.0-mesa')
parser.add_argument('--description')
parser.add_argument('--source-profile', type=Path, default=ROOT / 'quasar/radv-integration/vendored-mesa-20261015/source.json')
parser.add_argument('--public-evidence', type=Path, default=ROOT / 'data/devices/SM-S926B/2026-10-15-mesa-runtime/public')
parser.add_argument('--include', type=Path, action='append', default=[])
parser.add_argument('--regression-private', type=Path)
parser.add_argument('--date', type=datetime.date.fromisoformat, default=datetime.date(2026, 10, 15))
args = parser.parse_args()
if not re.fullmatch(r'[A-Za-z0-9_.-]+', args.name) or not re.fullmatch(r'\d+\.\d+\.\d+', args.version):
    parser.error('Invalid version/package name')
if args.version != '0.4.0' and not args.description:
    parser.error('--description is required for a new release')
sha = lambda data: hashlib.sha256(data).hexdigest()
profile_path = args.source_profile.resolve()
subprocess.run([sys.executable, str(ROOT / 'quasar/scripts/mesa-source.py'), '--profile', str(profile_path)], check=True)
profile = json.loads(profile_path.read_bytes())
public = args.public_evidence.resolve()
native = json.loads((public / 'native-results.json').read_bytes())
performance = json.loads((public / 'upload-performance.json').read_bytes())
experiments = json.loads((public / 'compressed-carriers.json').read_bytes())
driver_sha = sha(args.driver.read_bytes())
if tuple(map(int, args.version.split('.'))) >= (0, 4, 2):
    if not args.regression_private:
        raise SystemExit('--regression-private is required for the expanded regression gate')
    seeded = json.loads((public / 'seeded-regression.json').read_bytes())
    if seeded['status'] != 'PASS' or seeded['candidate_driver_sha256'] != driver_sha or seeded['cases_per_driver'] < 500:
        raise SystemExit('Expanded regression incomplete or bound to another driver')
    for row in seeded['records']:
        for extension, key in [('json', 'source_record_sha256'), ('log', 'source_log_sha256')]:
            raw = args.regression_private / (row['name'] + '.' + extension)
            if sha(raw.read_bytes()) != row[key]:
                raise SystemExit('Expanded regression evidence changed: ' + row['name'])
        if row['status'] != 'PASS' or not row['fault_counters_stable'] or row['concurrent_faux_after']:
            raise SystemExit('Failed expanded regression case')
    broad = json.loads((public / 'broader-native-regression.json').read_bytes())
    if broad['candidate_driver_sha256'] != driver_sha or broad['cases'] < 140 or any(r['status'] == 'FAIL' for r in broad['records']):
        raise SystemExit('Broader regression incomplete or failed')
if native['status'] != 'PASS' or native['driver_sha256'] != driver_sha or native['bcn_matrix_cases'] != 120 or native['wrapper_imagecopy_cases'] != 18:
    raise SystemExit('Native validation differs from this driver')
if performance['driver_sha256'] != driver_sha:
    raise SystemExit('Performance validation differs')
if tuple(map(int, args.version.split('.'))) >= (0, 4, 4):
    memory = json.loads((public / 'memory-pressure.json').read_bytes())
    paired = json.loads((public / 'paired-performance.json').read_bytes())
    if any(r['status'] != 'PASS' or r['candidate_driver_sha256'] != driver_sha for r in [memory, paired]):
        raise SystemExit('Memory/performance evidence missing or mismatched')
    for row in memory['controls']:
        label = {'baseline': 'release-lifetime-old', 'candidate': 'release-lifetime-new'}[row['side']]
        for extension, key in [('json', 'source_record_sha256'), ('log', 'source_log_sha256')]:
            if sha((args.private_evidence / (label + '.' + extension)).read_bytes()) != row[key]:
                raise SystemExit('Memory evidence changed: ' + label)
    for name, digest in memory['host_input_sha256'].items():
        if sha((ROOT / name).read_bytes()) != digest:
            raise SystemExit('Memory host input changed: ' + name)
    if sha((ROOT / 'quasar/tools/vk-memory-lifetime-probe.c').read_bytes()) != memory['probe_source_sha256']:
        raise SystemExit('Memory probe source changed')
    if paired['trials'] < 3 or paired['runs'] != paired['trials'] * 21 or len(paired['summary']) != 19:
        raise SystemExit('Paired performance matrix incomplete')
    if sha((ROOT / 'quasar/scripts/run-driver-performance.py').read_bytes()) != paired['source_runner_sha256']:
        raise SystemExit('Performance runner changed')
    for row in paired['records']:
        for extension, key in [('json', 'source_record_sha256'), ('log', 'log_sha256')]:
            if sha((args.private_evidence / 'performance-final' / (row['name'] + '.' + extension)).read_bytes()) != row[key]:
                raise SystemExit('Paired performance evidence changed: ' + row['name'])
    bc1 = json.loads((public / 'bc1-review.json').read_bytes())
    if bc1['status'] != 'PASS' or bc1['candidate_driver_sha256'] != driver_sha or bc1['matrix_pairs'] != 116 or bc1['real_asset_pairs'] != 14:
        raise SystemExit('BC1 review incomplete or mismatched')
    for name, digest in bc1['source_sha256'].items():
        if sha((ROOT / name).read_bytes()) != digest:
            raise SystemExit('BC1 review input changed: ' + name)
for name, digest in native['test_inputs_sha256'].items():
    if sha((ROOT / name).read_bytes()) != digest:
        raise SystemExit('Test source changed: ' + name)
rows = {r['name']: r for r in native['records'] + performance['records'] + experiments['records']}
for name, row in rows.items():
    original_json = args.private_evidence / (name + '.json')
    original_log = args.private_evidence / (name + '.log')
    if sha(original_json.read_bytes()) != row['source_record_sha256'] or sha(original_log.read_bytes()) != row['source_log_sha256']:
        raise SystemExit('Original evidence changed: ' + name)
    original = json.loads(original_json.read_bytes())
    if original['driver_sha256'] != row['driver_sha256'] or original['probe_sha256'] != row['probe_sha256'] or original['exit'] != row['exit_code']:
        raise SystemExit('Evidence identity differs: ' + name)
    if not row['fault_counters_stable'] or row['concurrent_faux']:
        raise SystemExit('Fault/concurrent evidence: ' + name)
    if name in {r['name'] for r in native['records']} and row['exit_code']:
        raise SystemExit('Failed default validation: ' + name)
materials = None
if args.version != '0.4.0':
    materials = json.loads((public / 'material-comparisons.json').read_bytes())
    if materials['status'] != 'PASS' or materials['driver_sha256'] != driver_sha or materials['cases'] != 40:
        raise SystemExit('Material validation differs')
    for name, digest in materials['test_inputs_sha256'].items():
        if sha((ROOT / name).read_bytes()) != digest:
            raise SystemExit('Material test changed: ' + name)
    for row in materials['records']:
        if row['wrong_components'] or row['tolerance'] != 1:
            raise SystemExit('Material comparison failed')
        for source in row['sources']:
            for extension, key in [('json','record_sha256'),('log','log_sha256')]:
                file = args.private_evidence / 'material-controls' / (source['label'] + '.' + extension)
                if sha(file.read_bytes()) != source[key]:
                    raise SystemExit('Material evidence changed: ' + source['label'])
with tempfile.TemporaryDirectory(prefix='quasar-vendored-package-') as temp:
    stripped = Path(temp) / 'stripped.so'
    subprocess.run([str(args.llvm_bin / 'llvm-strip.exe'), '--strip-unneeded', '-o', str(stripped), str(args.unstripped)], check=True)
    if stripped.read_bytes() != args.driver.read_bytes():
        raise SystemExit('Unstripped source binary differs from the tested artifact')
header = subprocess.check_output([str(args.llvm_bin / 'llvm-readelf.exe'), '-h', str(args.driver)], text=True)
dynamic = subprocess.check_output([str(args.llvm_bin / 'llvm-readelf.exe'), '-d', str(args.driver)], text=True)
if not re.search(r'Machine:\s+AArch64', header) or not re.search(r'Type:\s+DYN', header):
    raise SystemExit('Expected AArch64 shared library')
needed = re.findall(r'\(NEEDED\).*?\[(.*?)\]', dynamic)
if set(needed) != {'libhardware.so','liblog.so','libnativewindow.so','libsync.so','libm.so','libdl.so','libc.so'}:
    raise SystemExit('Unexpected ELF dependencies: ' + str(needed))
if profile['pipeline_cache_abi'].encode() + b'\0' not in args.driver.read_bytes():
    raise SystemExit('Cache ABI absent')
prior = ROOT / 'packages/quasar940-adrenotools/quasar4-array-bounds-20261015'
meta = json.loads((prior / 'meta.json').read_bytes())
attribution = meta['description'].partition('PVRTC1 decoder/reference attribution:')[2]
meta.update(name='Quasar-v0.4.0-mesa', packageVersion='Quasar-v0.4.0-mesa-20261015',
    description='Xclipse 940. Mesa 3c51dc0c, source maintained in the Quasar repository. Jim BCn reference integrated with exact Quasar BC4/BC5 shaders; exact BC6H/BC7 by default. Compressed BC3/EAC experiments remain opt-in. Preserves PWS barriers and v0.3.7 NIR bounds. 120 BCn matrix cases and 18 Wrapper copy cases passed, plus general native validation. Upload timings are synthetic; games/CTS pending. Contains Mesa and JimVulkan code, MIT and original notices preserved.\n\nPVRTC1 decoder/reference attribution:' + attribution)
meta_bytes = (json.dumps(meta, indent=2, ensure_ascii=False) + '\n').encode()
if args.description:
    meta.update(name=args.name, packageVersion=args.name + '-' + args.date.strftime('%Y%m%d'), description=args.description + '\n\nPVRTC1 decoder/reference attribution:' + attribution)
    meta_bytes = (json.dumps(meta, indent=2, ensure_ascii=False) + '\n').encode()
notices = (prior / 'THIRD_PARTY_NOTICES.txt').read_bytes() + b'\nQuasar v0.4.0: full Mesa source at commit 3c51dc0c602d6370e18ac1bfe7e6f6c68416fbbf, with local changes. BCn decoder/meta/EAC tables and CPU diagnostics incorporate JimVulkan/radv-xclipse e4b202ed06e1cf0170d436e01b0ff633036de7d6 (Copyright 2026 JimVulkan, MIT). Original notices and licenses are preserved in source. Quasar storage policy and exact RGTC shader are separate local implementations; no clean-room or exclusive-authorship claim is made.\n'
if args.version == '0.4.1':
    notices += b'\nQuasar v0.4.1: the default exact BC4/BC5/BC6H/BC7 kernels and their pipeline controller use the local Quasar implementation. Partition/format tables retain Mesa/Intel provenance and notices. Experimental compressed BC3/EAC carriers, their reference controller and other Xclipse compatibility code still incorporate JimVulkan contributions. This is not a Jim-free driver or a clean-room claim.\n'
elif args.version != '0.4.0':
    notices += b'\nQuasar v0.4.2: BC4/BC5/BC6H/BC7 kernels, BC3/EAC compressed encoders, and their pipeline/upload controller use local Quasar implementations. The legacy BCn controller, shader, CPU timing header, and precomputed EAC fitting LUT are removed. Mesa/Intel format-table notices and required notices for the Xclipse port history and compatibility contributions remain applicable. No clean-room or exclusive driver authorship claim is made. Experimental compressed encoders are lossy and disabled by default.\n'
if tuple(map(int, args.version.split('.'))) >= (0, 4, 3):
    notices += b'\nQuasar v0.4.3: local platform integration replaces BCn view composition, surface-alias validation and buffer-upload transactions; device identification and memory selection; queue restoration, register overrides and draw hazard rules; address-window validation; Android layout inference and fence-import coordination. Historical porting provenance, mandatory ABI and hardware definitions, Mesa code and third-party notices remain. Reimplementation does not erase historical contributions or establish clean-room origin.\n'
if tuple(map(int, args.version.split('.'))) >= (0, 4, 4):
    notices += b'\nQuasar v0.4.4: physical-memory allocation policy, shared available-memory snapshots, bounded BO-pool reclamation and command-buffer upload-resource release are implemented locally. Exact BC4/BC5 uploads distribute a block over four invocations. BC6H/BC7 and the fragment subgroup policy retain the v0.4.3 implementations after performance experiments were rejected. Historical provenance and third-party notices continue to apply. Native controls do not certify RE2 on 8 GB devices or whole-game performance.\n'
args.output.mkdir(parents=True, exist_ok=True)
driver_zip = args.output / (args.name + '.zip')
if (args.output / 'package-validation.json').exists():
    existing = json.loads((args.output / 'package-validation.json').read_bytes())
    if not args.refresh_evidence or existing['driver_sha256'] != driver_sha:
        raise SystemExit('Refusing to overwrite an existing package')
    if sha(driver_zip.read_bytes()) != existing['adrenotools_zip_sha256']:
        raise SystemExit('Existing driver package changed')
for name, data in [('meta.json', meta_bytes), ('THIRD_PARTY_NOTICES.txt', notices), ('source-profile.json', profile_path.read_bytes())]:
    (args.output / name).write_bytes(data)
shutil.copyfile(args.driver, args.output / 'vulkan.quasar.so')
def archive(path, entries):
    with zipfile.ZipFile(path, 'w', zipfile.ZIP_DEFLATED, compresslevel=6) as out:
        for name, file_or_bytes in sorted(entries.items()):
            data = file_or_bytes.read_bytes() if isinstance(file_or_bytes, Path) else file_or_bytes
            info = zipfile.ZipInfo(name, date_time=(args.date.year,args.date.month,args.date.day,0,0,0))
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o644 << 16
            out.writestr(info, data)
    with zipfile.ZipFile(path) as check:
        if check.testzip():
            raise SystemExit('ZIP CRC verification failed')
archive(driver_zip, {'meta.json':meta_bytes, 'vulkan.quasar.so':args.driver,
                     'THIRD_PARTY_NOTICES.txt':notices})
entries = {'repository/' + name: ROOT / name for name in profile['repository_inputs_sha256']}
entries['source-profile.json'] = profile_path
entries['THIRD_PARTY_NOTICES.txt'] = notices
for file in public.glob('*.json'):
    entries['evidence/' + file.name] = file
if materials:
    for name in materials['test_inputs_sha256']:
        entries['repository/' + name] = ROOT / name
for name in list(native['test_inputs_sha256']) + [
    'quasar/scripts/build-vendored-mesa.ps1','quasar/scripts/build-radv-android.ps1',
    'quasar/scripts/mesa-source.py','quasar/scripts/package-vendored-mesa.py',
    'quasar/scripts/install-vendored-runtime.py','quasar/scripts/build-bcn-pattern-probe.ps1',
    'quasar/tools/d3d-runtime-probe.c','docs/investigations/runtime-audit-20261015.md',
    'quasar/radv-integration/vendored-mesa-20261015/README.md',
    'data/devices/SM-S926B/2026-10-15-mesa-runtime/README.md']:
    entries['repository/' + name] = ROOT / name
for path in args.include:
    path = path.resolve()
    entries['repository/' + path.relative_to(ROOT).as_posix()] = path
source_zip = args.output / (args.name + '-source-evidence.zip')
archive(source_zip, entries)
result = {'version':'v' + args.version,'driver_sha256':driver_sha,'driver_bytes':args.driver.stat().st_size,
 'native_validation_passed':True,'native_records':len(native['records']),'private_records_verified':len(rows),
 'bcn_matrix_cases':120,'wrapper_imagecopy_cases':18,
 'source_profile_sha256':sha(profile_path.read_bytes()),'mesa_source_inputs_verified':len(profile['repository_inputs_sha256']),
 'adrenotools_zip_sha256':sha(driver_zip.read_bytes()),'source_evidence_zip_sha256':sha(source_zip.read_bytes()),
 'elf_needed':needed,'games_tested':False,'cts_tested':False,'physical_scanout_tested':False,
 'delivery':'LOCAL_PACKAGE'}
if materials:
    result['material_comparison_cases'] = materials['cases']
receipt_path = args.output / 'device-delivery.json'
if receipt_path.is_file():
    receipt = json.loads(receipt_path.read_bytes())
    if (receipt.get('status') == 'DELIVERED_HASH_VERIFIED' and
        receipt.get('zip_sha256') == result['adrenotools_zip_sha256'] and
        receipt.get('driver_sha256') == driver_sha):
        result['delivery'] = receipt['status']
        result['delivery_verified_at_utc'] = receipt['verified_at_utc']
(args.output / 'package-validation.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps(result,indent=2))
