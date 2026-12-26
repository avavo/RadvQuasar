"""Create the local v0.3.1 package from the exact verified driver and source inputs."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import zipfile

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('source', type=Path)
p.add_argument('driver', type=Path)
p.add_argument('output', type=Path)
p.add_argument('--replace-generated', action='store_true')
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
report = root / 'docs/reports/audits/jimvulkan-residual-review-20261014'
profile = root / 'quasar/radv-integration/magellan-quasar4-own-residual/profile.json'
manifest = json.loads(profile.read_text(encoding='utf-8'))
validation = json.loads((report / 'validation.json').read_text(encoding='utf-8'))
sha = lambda data: hashlib.sha256(data).hexdigest()
assert validation['status'] == 'PASS' and validation['rebuilt_equals_tested_binary']
assert sha(a.driver.read_bytes()) == validation['driver_sha256']
assert sha(profile.read_bytes()) == validation['profile_sha256']
for name, digest in manifest['external_quasar_inputs'].items():
    assert sha((root / name).read_bytes()) == digest, name
for name, digest in manifest['files_lf_sha256'].items():
    path = a.source / name
    assert (sha(path.read_bytes().replace(b'\r\n', b'\n')) if path.exists() else None) == digest, name
for name, digest in manifest['patch_sha256'].items():
    assert sha((profile.parent / name).read_bytes()) == digest, name
if a.output.exists():
    if not a.replace_generated:
        raise ValueError('Use a new package output')
    existing = json.loads((a.output / 'package-validation.json').read_text())
    assert existing['version'] == 'v0.3.1' and existing['driver_sha256'] == validation['driver_sha256']
    assert existing['source_profile_sha256'] == validation['profile_sha256']
a.output.mkdir(parents=True, exist_ok=a.replace_generated)
meta = json.loads((root / 'packages/quasar940-adrenotools/quasar4-parity-20261014/meta.json').read_text(encoding='utf-8'))
attribution = meta['description'].partition('\n\nPVRTC1 decoder/reference attribution:')[2]
meta.update(name='Quasar 4 — revisão dos resíduos', packageVersion='Quasar-v0.3.1-residual-20261014',
            description='Xclipse 940 / MAGELLAN. Residual provenance review corrects the earlier ABI/data classification. Eight policy groups reimplemented across nine Mesa files, including NSA, MSAA/FMASK, cache flags, UMA types and format capabilities. 206 contextual matching lines remain, including executable compatibility adapters; no zero-Jim or exclusive-authorship claim. Exact binary passed 20 raster cases, 26 BC cases, 15 native controls, nine MSAA comparisons and four ASTC comparisons on SM-S926B. Two 8x MSAA modes unsupported on both releases. GPU fault counters stable. No game, CTS, physical scanout or performance certification.\n\nPVRTC1 decoder/reference attribution:' + attribution)
meta_blob = (json.dumps(meta, indent=2, ensure_ascii=False) + '\n').encode('utf-8')
notice = ['Quasar v0.3.1 — source and notices\n', (root / 'LICENSE').read_text(encoding='utf-8'),
          (root / 'NOTICE.md').read_text(encoding='utf-8'),
          'Mesa base: ' + manifest['base'] + '\nIndividual source copyright notices remain in the accompanying source/evidence archive.\n',
          (a.source / 'docs/license.rst').read_text(encoding='utf-8'),
          'BC tables: Copyright (C) 2014 Intel Corporation; MIT terms:\n' +
          (root / 'quasar/include/quasar_bc_tables.h').read_text(encoding='utf-8').split('#ifndef', 1)[0],
          'BC-to-ASTC packing: Copyright (c) 2026 Lee Gao; MIT License.\n',
          'Historic port/workaround attribution: JimVulkan/radv-xclipse. Original notices are preserved in the patch history; retained short compatibility sections are listed in files-66.md.\n',
          'PVRTC1 decoder/reference attribution:\n' + attribution]
licenses = {}
for directory in [a.source / 'licenses', a.source / 'subprojects/expat-2.5.0',
                  a.source / 'subprojects/libdrm-2.4.133', a.source / 'subprojects/zlib-1.3.1']:
    for path in directory.glob('*'):
        if path.is_file() and (directory.name == 'licenses' or path.name.lower().startswith(('copying', 'license'))):
            licenses['licenses/' + directory.name + '/' + path.name] = path.read_bytes()
            notice.append('\n--- ' + str(path.relative_to(a.source)) + ' ---\n' + path.read_text(encoding='utf-8', errors='replace'))
notice_blob = '\n'.join(notice).encode('utf-8')

def archive(path, entries):
    with zipfile.ZipFile(path, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as output:
        for name, blob in sorted(entries.items()):
            item = zipfile.ZipInfo(name, date_time=(2026, 10, 14, 0, 0, 0))
            item.compress_type = zipfile.ZIP_DEFLATED
            item.external_attr = 0o644 << 16
            output.writestr(item, blob)
    with zipfile.ZipFile(path) as output:
        assert output.testzip() is None

driver_zip = a.output / 'Quasar-v0.3.1-residual-AdrenoTools.zip'
archive(driver_zip, {'meta.json': meta_blob, 'vulkan.quasar.so': a.driver.read_bytes(),
                     'THIRD_PARTY_NOTICES.txt': notice_blob})
with zipfile.ZipFile(driver_zip) as package:
    assert package.read('vulkan.quasar.so') == a.driver.read_bytes()
    assert json.loads(package.read('meta.json'))['libraryName'] == 'vulkan.quasar.so'
entries = {'profile.json': profile.read_bytes(), 'THIRD_PARTY_NOTICES.txt': notice_blob, **licenses}
for name in manifest['series']:
    path = (profile.parent / name).resolve()
    entries['repository/' + path.relative_to(root.resolve()).as_posix()] = path.read_bytes()
for name in manifest['external_quasar_inputs']:
    entries['repository/' + name] = (root / name).read_bytes()
for name in manifest['files_lf_sha256']:
    path = a.source / name
    if path.is_file():
        entries['prepared-mesa/' + name] = path.read_bytes().replace(b'\r\n', b'\n')
for path in (root / 'quasar/scripts').iterdir():
    if path.name.startswith(('test-quasar-', 'generate-quasar-')) or path.name in [
            'prepare-quasar4-own-residual.py', 'build-quasar4-own-residual.ps1', 'build-radv-android.ps1',
            'verify-mesa-series.py', 'verify-owned-residual.py', 'package-owned-residual.py',
            'audit-jim-provenance.py', 'review-jim-residuals.py', 'run-owned-residual-controls.py',
            'build-quasar-msaa-probes.py', 'run-owned-msaa-device.py',
            'build-parity-probes.py', 'build-bcn-pattern-probe.ps1', 'build-quasar-raster-probes.py']:
        entries['repository/quasar/scripts/' + path.name] = path.read_bytes()
for directory in [root / 'quasar/tests/graphics/raster']:
    if directory.exists():
        for path in directory.rglob('*'):
            if path.is_file(): entries['repository/' + path.relative_to(root).as_posix()] = path.read_bytes()
for path in (root / 'quasar/tests').glob('*host*'):
    if path.is_file(): entries['repository/' + path.relative_to(root).as_posix()] = path.read_bytes()
for name in ['LICENSE', 'NOTICE.md', 'README.md', 'quasar/BUILDING.md',
             'quasar/tests/raster-nir.c', 'quasar/tests/viewport-state.c', 'quasar/tests/isa-policy.c',
             'quasar/tests/android-layout.c', 'quasar/radv-integration/magellan-quasar4-own-residual/profile.json',
             'quasar/radv-integration/magellan-quasar4-own-residual/README.md']:
    entries['repository/' + name] = (root / name).read_bytes()
for path in report.rglob('*'):
    if path.is_file() and path.suffix != '.so':
        entries['audit/' + path.relative_to(report).as_posix()] = path.read_bytes()
for folder, pattern in [('2026-10-14-owned-residual-bc', 'residual-*'), ('2026-10-14-owned-residual-raster', 'new1*'),
                        ('2026-10-14-owned-residual-controls', '*'), ('2026-10-14-owned-residual-astc', '*'),
                        ('2026-10-14-owned-residual-msaa', '*')]:
    base = root / 'data/devices/SM-S926B' / folder
    for path in base.glob(pattern):
        files = [path] if path.is_file() else list(path.rglob('*'))
        for file in files:
            if file.is_file(): entries['gpu-evidence/' + folder + '/' + file.relative_to(base).as_posix()] = file.read_bytes()
lab = root / 'quasar/build-owned-residual-20261014'
for name in ['run-raster.py', 'run-bc-owned.py', 'astc-final.py', 'driver-build.json', 'residual-recheck.log']:
    entries['laboratory/' + name] = (lab / name).read_bytes()
for directory, filename in [('raster-probes-v3', 'build.json'), ('bc-probes-v2', 'build-manifest.json'),
                            ('parity-final-v2', 'parity-probes-build.json')]:
    path = root / 'quasar/build-own-raster-20261014' / directory / filename
    probe = json.loads(path.read_text(encoding='utf-8-sig'))
    entries['laboratory/' + directory + '/' + filename] = path.read_bytes()
    for item in probe['inputs']:
        file = Path(item['path'])
        assert sha(file.read_bytes()) == item['sha256'], file
        if file.resolve().is_relative_to(root.resolve()):
            entries['repository/' + file.resolve().relative_to(root.resolve()).as_posix()] = file.read_bytes()
msaa = lab / 'msaa-probes/build.json'
entries['laboratory/msaa-probes/build.json'] = msaa.read_bytes()
for name, digest in json.loads(msaa.read_text())['inputs'].items():
    file = Path(name)
    assert sha(file.read_bytes()) == digest
    if file.resolve().is_relative_to(root.resolve()):
        entries['repository/' + file.resolve().relative_to(root.resolve()).as_posix()] = file.read_bytes()
source_zip = a.output / 'Quasar-v0.3.1-residual-source-evidence.zip'
archive(source_zip, entries)
for name, blob in [('meta.json', meta_blob), ('THIRD_PARTY_NOTICES.txt', notice_blob),
                   ('profile.json', profile.read_bytes()), ('validation.json', (report / 'validation.json').read_bytes())]:
    (a.output / name).write_bytes(blob)
shutil.copyfile(a.driver, a.output / 'vulkan.quasar.so')
result = {'status': 'PASS_LOCAL', 'version': 'v0.3.1', 'driver_sha256': validation['driver_sha256'],
          'driver_bytes': validation['driver_bytes'], 'source_profile_sha256': validation['profile_sha256'],
          'adrenotools_zip_sha256': sha(driver_zip.read_bytes()), 'source_evidence_zip_sha256': sha(source_zip.read_bytes()),
          'gpu_tested': True, 'game_tested': False, 'cts_tested': False, 'physical_scanout_tested': False,
          'files_reviewed': 66, 'policy_groups_reimplemented_this_revision': 8, 'mesa_files_changed_this_revision': 9,
          'remaining_textual_matches': {'files': 38, 'lines': 206, 'executable_compatibility_lines': 117}, 'delivery': 'LOCAL_ONLY'}
(a.output / 'package-validation.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
(a.output / 'README.md').write_text('''# Quasar v0.3.1 — revisão dos resíduos

Pacote local para Xclipse 940 / SM-S926B. A [auditoria revisada](../../../reports/audits/jimvulkan-residual-review-20261014/README.md) corrige a classificação anterior de código de compatibilidade como se fosse apenas ABI/dados.

- [ZIP AdrenoTools](Quasar-v0.3.1-residual-AdrenoTools.zip)
- [Fonte alterado, patches e evidências](Quasar-v0.3.1-residual-source-evidence.zip)
- [Hashes e escopo](package-validation.json)

Foram reimplementados oito grupos de política em nove fontes Mesa. Restam 206 linhas coincidentes em contexto, incluindo 117 classificadas conservadoramente como código executável de compatibilidade. Não se afirma zero código herdado nem autoria exclusiva sobre as regras do hardware.

A biblioteca passou em 20 cenários raster, 26 BC, 15 controles, nove comparações MSAA e quatro ASTC, com contadores de falha da GPU estáveis. Dois modos MSAA 8× ficaram SKIP nas duas builds. Jogos, CTS, scanout físico e desempenho não certificados.

O driver selecionado no launcher não foi alterado. A v0.3.0 e suas evidências permanecem preservadas. O ZIP contém meta.json, vulkan.quasar.so e avisos de terceiros.
''', encoding='utf-8')
print('package=PASS version=v0.3.1 driver_sha256=' + result['driver_sha256'])
