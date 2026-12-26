"""Create the local v0.3.0 package from the exact verified driver and source inputs."""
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
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
report = root / 'docs/reports/audits/jimvulkan-replacement-20261014'
profile = root / 'quasar/radv-integration/magellan-quasar4-own-closure/profile.json'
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
    raise ValueError('Use a new package output')
a.output.mkdir(parents=True)
meta = json.loads((root / 'packages/quasar940-adrenotools/quasar4-parity-20261014/meta.json').read_text(encoding='utf-8'))
attribution = meta['description'].partition('\n\nPVRTC1 decoder/reference attribution:')[2]
meta.update(name='Quasar 4 — substituições auditadas', packageVersion='Quasar-v0.3.0-owned-20261014',
            description='Xclipse 940 / MAGELLAN. 66-file provenance review: 47 implementation/module replacements and 19 deliberate upstream/ABI/hardware decisions. 271 contextual matching lines remain, explicitly documented. New Quasar raster passes, Android layout, register map, options/cache, ISA policy, BO pool, synchronization and BC decode. Exact binary passed 20 raster cases, 26 BC cases, 15 native controls and four ASTC comparisons on SM-S926B; GPU fault counters stable. No game, CTS, physical scanout or performance certification.\n\nPVRTC1 decoder/reference attribution:' + attribution)
meta_blob = (json.dumps(meta, indent=2, ensure_ascii=False) + '\n').encode('utf-8')
notice = ['Quasar v0.3.0 — source and notices\n', (root / 'LICENSE').read_text(encoding='utf-8'),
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

driver_zip = a.output / 'Quasar-v0.3.0-owned-AdrenoTools.zip'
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
            'prepare-quasar4-own-closure.py', 'build-quasar4-own-closure.ps1', 'build-radv-android.ps1',
            'verify-mesa-series.py', 'verify-owned-closure.py', 'package-owned-closure.py',
            'audit-jim-provenance.py', 'run-owned-closure-controls.py',
            'build-parity-probes.py', 'build-bcn-pattern-probe.ps1', 'build-quasar-raster-probes.py']:
        entries['repository/quasar/scripts/' + path.name] = path.read_bytes()
for directory in [root / 'quasar/tests/raster-unused', root / 'quasar/tests/graphics/raster']:
    if directory.exists():
        for path in directory.rglob('*'):
            if path.is_file(): entries['repository/' + path.relative_to(root).as_posix()] = path.read_bytes()
for path in (root / 'quasar/tests').glob('*host*'):
    if path.is_file(): entries['repository/' + path.relative_to(root).as_posix()] = path.read_bytes()
for name in ['LICENSE', 'NOTICE.md', 'README.md', 'quasar/BUILDING.md',
             'quasar/tests/raster-nir.c', 'quasar/tests/viewport-state.c', 'quasar/tests/isa-policy.c',
             'quasar/tests/android-layout.c', 'quasar/radv-integration/magellan-quasar4-own-closure/profile.json',
             'quasar/radv-integration/magellan-quasar4-own-closure/README.md']:
    entries['repository/' + name] = (root / name).read_bytes()
for path in report.rglob('*'):
    if path.is_file() and path.suffix != '.so':
        entries['audit/' + path.relative_to(report).as_posix()] = path.read_bytes()
for folder, pattern in [('2026-10-14-own-bc', 'closure-*'), ('2026-10-14-own-raster', 'new6*'),
                        ('2026-10-14-own-closure-v2', '*'), ('2026-10-14-own-closure-astc', '*')]:
    base = root / 'data/devices/SM-S926B' / folder
    for path in base.glob(pattern):
        files = [path] if path.is_file() else list(path.rglob('*'))
        for file in files:
            if file.is_file(): entries['gpu-evidence/' + folder + '/' + file.relative_to(base).as_posix()] = file.read_bytes()
lab = root / 'quasar/build-own-raster-20261014'
for name in ['run-raster.py', 'run-bc-owned.py', 'astc-final.py', 'driver-build.json', 'closure-recheck.log']:
    entries['laboratory/' + name] = (lab / name).read_bytes()
for directory, filename in [('raster-probes-v3', 'build.json'), ('bc-probes-v2', 'build-manifest.json'),
                            ('parity-final-v2', 'parity-probes-build.json')]:
    path = lab / directory / filename
    probe = json.loads(path.read_text(encoding='utf-8-sig'))
    entries['laboratory/' + directory + '/' + filename] = path.read_bytes()
    for item in probe['inputs']:
        file = Path(item['path'])
        assert sha(file.read_bytes()) == item['sha256'], file
        if file.resolve().is_relative_to(root.resolve()):
            entries['repository/' + file.resolve().relative_to(root.resolve()).as_posix()] = file.read_bytes()
source_zip = a.output / 'Quasar-v0.3.0-owned-source-evidence.zip'
archive(source_zip, entries)
for name, blob in [('meta.json', meta_blob), ('THIRD_PARTY_NOTICES.txt', notice_blob),
                   ('profile.json', profile.read_bytes()), ('validation.json', (report / 'validation.json').read_bytes())]:
    (a.output / name).write_bytes(blob)
shutil.copyfile(a.driver, a.output / 'vulkan.quasar.so')
result = {'status': 'PASS_LOCAL', 'version': 'v0.3.0', 'driver_sha256': validation['driver_sha256'],
          'driver_bytes': validation['driver_bytes'], 'source_profile_sha256': validation['profile_sha256'],
          'adrenotools_zip_sha256': sha(driver_zip.read_bytes()), 'source_evidence_zip_sha256': sha(source_zip.read_bytes()),
          'gpu_tested': True, 'game_tested': False, 'cts_tested': False, 'physical_scanout_tested': False,
          'files_reviewed': 66, 'implementation_or_module_replacements': 47, 'deliberately_retained_files': 19,
          'remaining_textual_matches': {'files': 40, 'lines': 271}, 'delivery': 'LOCAL_ONLY'}
(a.output / 'package-validation.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
(a.output / 'README.md').write_text('''# Quasar v0.3.0 — substituições auditadas

Pacote local para Xclipse 940 / SM-S926B. [Auditoria dos 66 arquivos](../../../reports/audits/jimvulkan-replacement-20261014/README.md).

- [ZIP AdrenoTools](Quasar-v0.3.0-owned-AdrenoTools.zip)
- [Fonte alterado, patches e evidências](Quasar-v0.3.0-owned-source-evidence.zip)
- [Hashes e escopo](package-validation.json)

47 arquivos tiveram implementações/módulos substituídos; 19 preservam upstream, interfaces ou regras/workarounds do hardware. Ainda há 271 linhas coincidentes em contexto, listadas na auditoria. Não se afirma código 100% exclusivo do Quasar.

A mesma biblioteca passou no SM-S926B em 20 cenários raster, 26 BC, 15 controles nativos e quatro comparações ASTC, sem mudança nos contadores de falha da GPU. Jogos, CTS, scanout físico e ganho de desempenho não foram certificados.

A versão selecionada/instalada no launcher não foi alterada. O pacote anterior permanece preservado. O ZIP contém meta.json, vulkan.quasar.so e os avisos de terceiros; o arquivo de fonte/evidências acompanha as atribuições e a base Mesa necessária para reprodução.
''', encoding='utf-8')
print('package=PASS version=v0.3.0 driver_sha256=' + result['driver_sha256'])
