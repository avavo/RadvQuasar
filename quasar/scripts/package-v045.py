"""Package v0.4.5 with exact-binary focused controls and corresponding source."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess
import zipfile

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--work', type=Path, required=True)
p.add_argument('--llvm-bin', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
work = a.work.resolve()
out = a.output.resolve()
sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
read = lambda path: json.loads(path.read_text(encoding='utf-8-sig'))
driver = work / 'vulkan.quasar.so'
driver_sha = sha(driver)
profile_path = root / 'quasar/radv-integration/vendored-mesa-v045-20261017/source.json'
profile = read(profile_path)
build = read(work / 'driver/quasar-radv-build-manifest.json')
focused = read(work / 'focused-checks/results.json')
material = read(work / 'material-export/results.json')
astc = read(work / 'astc/results.json')
host = read(work / 'gpu-policy/validation.json')
if build['sourceProfileSha256'] != sha(profile_path) or sha(Path(build['artifact'])) != build['artifactSha256'].lower():
    raise SystemExit('Build source identity or binary differs')
for result, field in [(focused, 'driver_sha256'), (material, 'candidate_sha256'), (astc, 'candidate_sha256')]:
    if result[field] != driver_sha:
        raise SystemExit('Controls refer to another binary')
expected = {'nir', 'frontface-stock', 'frontface-candidate', 'shared-default', 'shared-disabled'}
if focused['status'] != 'PASS' or {r['name'] for r in focused['runs']} != expected:
    raise SystemExit('Incomplete NIR/frontface/shared controls')
for row in focused['runs']:
    if row['status'] != 'PASS' or row['counters_before'] != row['counters_after']:
        raise SystemExit('Focused control failed')
    if sha(work / 'focused-checks' / (row['name'] + '.log')) != row['log_sha256']:
        raise SystemExit('Focused control log changed')
for report, directory, count, runs in [(material, 'material-export', 2304, 32), (astc, 'astc', 1344, 112)]:
    if not report['complete'] or len(report['runs']) != runs or sum(r['cases'] for r in report['runs']) != count:
        raise SystemExit('Incomplete material/ASTC controls')
    for row in report['runs']:
        if row['result'] != 'PASS' or row['failed'] or row['exit_code'] or row['before'] != row['after']:
            raise SystemExit('Material/ASTC control failed')
        if not (work / directory / (row['label'] + '.txt')).is_file():
            raise SystemExit('Control log is missing')
if host['status'] != 'PASS':
    raise SystemExit('GPU policy host control failed')
for path, digest in host['inputs'].items():
    if sha(Path(path)) != digest:
        raise SystemExit('GPU policy input changed')
nir_build = read(work / 'nir-test/build.json')
for path, digest in nir_build['sources_sha256'].items():
    if sha(root / path) != digest:
        raise SystemExit('NIR control source changed')
for directory in ['material-export', 'native-astc']:
    probe = read(work / 'controls' / directory / 'build.json')
    for entry in probe['inputs']:
        if sha(Path(entry['path'])) != entry['sha256']:
            raise SystemExit('Probe input changed')
header = subprocess.check_output([str(a.llvm_bin / 'llvm-readelf.exe'), '-h', str(driver)], text=True)
dynamic = subprocess.check_output([str(a.llvm_bin / 'llvm-readelf.exe'), '-d', str(driver)], text=True)
needed = re.findall(r'\(NEEDED\).*?\[(.*?)\]', dynamic)
if not re.search(r'Machine:\s+AArch64', header) or not re.search(r'Type:\s+DYN', header):
    raise SystemExit('Expected an AArch64 shared library')
if set(needed) != {'libhardware.so', 'liblog.so', 'libnativewindow.so', 'libsync.so', 'libm.so', 'libdl.so', 'libc.so'}:
    raise SystemExit('Unexpected ELF dependencies')
if profile['pipeline_cache_abi'].encode() not in driver.read_bytes():
    raise SystemExit('Version cache ABI is absent')
if out.exists():
    raise SystemExit('Choose a fresh output directory')
out.mkdir(parents=True)
prior = root / 'packages/quasar940-adrenotools/quasar4-memory-throughput-20261016'
meta = read(prior / 'meta.json')
attribution = meta['description'].partition('PVRTC1 decoder/reference attribution:')[2]
if not attribution:
    raise SystemExit('PVRTC attribution is missing')
description = ('Quasar 0.4.5 for Samsung Xclipse 940. Includes the pixel-export VM fix, '
    'correct front/back-facing materials, fragment interlock disabled by default, '
    'bounded shared-memory compute loop unrolling, and optional full native ASTC LDR. '
    'Keeps v0.4.4 memory/upload improvements. New cache identity. Focused controls '
    'passed on this binary; full regression, games and CTS were not rerun.\n\n')
meta.update(name='Quasar-v0.4.5', packageVersion='Quasar-v0.4.5-20261017',
    driverVersion='26.3.0-devel; Quasar 0.4.5',
    description=description + 'PVRTC1 decoder/reference attribution:' + attribution)
notices = (prior / 'THIRD_PARTY_NOTICES.txt').read_bytes()
notices += b'\nQuasar v0.4.5 combines the pixel-export VM fix, the Soula/Claude frontface and POPS corrections, optional native ASTC LDR, and bounded shared-memory compute loop unrolling. Historical author attributions and required licenses remain preserved.\n'
summary = {'version': '0.4.5', 'driver_sha256': driver_sha,
    'scope': 'Focused changed-path controls; full v0.4.4 release gate not replayed',
    'build': 'PASS', 'source_identity_inputs': len(profile['repository_inputs_sha256']),
    'host_gpu_policy': 'PASS', 'nir_cases': 27, 'frontface_stock_cases': 2,
    'frontface_candidate_cases': 2, 'shared_array_cases': 80, 'material_export_cases': 2304,
    'astc_regions': 1344, 'gpu_fault_counters_stable': True,
    'native_astc_default': 1, 'native_astc_full_opt_in': 2, 'partial_unroll_default': 8,
    'games_tested': False, 'cts_tested': False, 'full_regression_gate_replayed': False}
def write_json(name, data):
    (out / name).write_text(json.dumps(data, indent=2, ensure_ascii=False) + '\n', encoding='utf-8', newline='\n')
write_json('meta.json', meta)
write_json('validation.json', summary)
(out / 'THIRD_PARTY_NOTICES.txt').write_bytes(notices)
shutil.copyfile(driver, out / 'vulkan.quasar.so')
shutil.copyfile(profile_path, out / 'source-profile.json')
readme = '''# Quasar 0.4.5 — Xclipse 940

Inclui a correção VM, a correção de frente/verso dos materiais do Soula,
POPS desligado por padrão, loops de compute compartilhado em blocos de 8,
ASTC nativo completo opcional e as melhorias de memória/upload do 0.4.4.
A identidade do cache foi atualizada; a primeira abertura recompila shaders.

Importe Quasar-v0.4.5.zip pelo seletor de drivers do aplicativo.

Validação neste binário: 27 casos NIR, frente/verso comparado ao stock,
80 casos de arrays compartilhados, 2304 casos de export de pixels,
1344 regiões ASTC, política de GPU host e identidade de 13012 fontes.
Os contadores de falha da GPU não aumentaram nesses controles.
Jogos, CTS e a matriz completa de regressão do 0.4.4 não foram reexecutados.

ASTC mantém modo 1 por padrão; RADV_XCLIPSE_NATIVE_ASTC=2 ou
debug.radv_xclipse_native_astc=2 ativa todos os formatos LDR nativos.
QUASAR_PARTIAL_UNROLL=0 desliga o novo unroll parcial de compute.
FRONT_FACE_ALL_BITS e POPS mantêm os padrões da correção do Soula.

O arquivo source-evidence contém a fonte correspondente, perfil e resultados
específicos desta compilação. Licenças e atribuições anteriores foram preservadas.
'''
(out / 'README.md').write_text(readme, encoding='utf-8', newline='\n')
def archive(destination, entries):
    with zipfile.ZipFile(destination, 'w', zipfile.ZIP_DEFLATED, compresslevel=6) as z:
        for name, value in sorted(entries.items()):
            data = value.read_bytes()
            info = zipfile.ZipInfo(name, (2026, 10, 17, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o644 << 16
            z.writestr(info, data)
    with zipfile.ZipFile(destination) as z:
        if z.testzip(): raise SystemExit('ZIP CRC validation failed')
driver_zip = out / 'Quasar-v0.4.5.zip'
archive(driver_zip, {name: out / name for name in ['meta.json', 'vulkan.quasar.so', 'THIRD_PARTY_NOTICES.txt', 'validation.json']})
with zipfile.ZipFile(driver_zip) as z:
    if hashlib.sha256(z.read(meta['libraryName'])).hexdigest() != driver_sha:
        raise SystemExit('Packaged library differs from the tested driver')
print('Adrenotools ZIP verified', flush=True)
entries = {}
for name, digest in profile['repository_inputs_sha256'].items():
    path = root / name
    data = path.read_bytes()
    if b'\0' not in data: data = data.replace(b'\r\n', b'\n')
    if hashlib.sha256(data).hexdigest() != digest:
        raise SystemExit('Corresponding source changed: ' + name)
    entries['repository/' + name] = path
extra = ['quasar/scripts/build-radv-android.ps1', 'quasar/scripts/mesa-source.py',
    'quasar/scripts/package-v045.py', 'quasar/scripts/build-nir-chunk-test.py',
    'quasar/scripts/run-focused-release-checks.py', 'quasar/scripts/run-driver-performance.py',
    'quasar/scripts/build-material-export-probe.py', 'quasar/scripts/run-material-export-probe.py',
    'quasar/scripts/build-native-astc-probe.py', 'quasar/scripts/run-native-astc-probe.py',
    'quasar/scripts/generate-native-astc-fixtures.py', 'quasar/scripts/test-quasar-gpu-policy.py',
    'quasar/tools/vk-scenes.c', 'quasar/tools/vk-image-memory-probe.c',
    'quasar/tools/vk-material-export-probe.c', 'quasar/tools/vk-native-astc-probe.c',
    'quasar/tools/vk-frontface-probe.c', 'quasar/tools/vk-shared-array-probe.c',
    'quasar/tools/vk-hdr-throughput-bench.c', 'quasar/tools/vk-nbody-throughput-bench.c',
    'quasar/tests/nir-chunk-unroll.c', 'quasar/tests/gpu-policy-host.c',
    'quasar/tests/graphics/scenes/frontface.frag', 'quasar/tests/graphics/scenes/fstri.vert',
    'quasar/tests/graphics/scenes/material-export.frag', 'quasar/tests/graphics/scenes/astc-native.frag',
    'quasar/tests/graphics/scenes/perf-shared-bounds.comp',
    profile_path.relative_to(root).as_posix()]
entries.update({'repository/' + name: root / name for name in extra})
entries.update({name: out / name for name in ['README.md', 'meta.json', 'validation.json', 'source-profile.json', 'THIRD_PARTY_NOTICES.txt']})
source_zip = out / 'Quasar-v0.4.5-source-evidence.zip'
archive(source_zip, entries)
validation = summary | {'driver_bytes': driver.stat().st_size,
    'adrenotools_zip_sha256': sha(driver_zip), 'source_evidence_zip_sha256': sha(source_zip),
    'source_profile_sha256': sha(profile_path), 'elf_needed': needed,
    'source_revision_when_built': subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=root, text=True).strip(),
    'local_source_changes_pinned_by_profile': True,
    'corresponding_source_files': len(entries), 'delivery': 'LOCAL_PACKAGE'}
write_json('package-validation.json', validation)
print(json.dumps({'package': str(driver_zip), 'driver_sha256': driver_sha,
    'zip_sha256': sha(driver_zip), 'bytes': driver_zip.stat().st_size}))
