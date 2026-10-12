import argparse
import difflib
import hashlib
import json
import re
import shutil
import subprocess
import tempfile
import zipfile
from pathlib import Path

parser = argparse.ArgumentParser()
parser.add_argument('--source', type=Path, required=True)
parser.add_argument('--baseline', type=Path, required=True)
parser.add_argument('--driver', type=Path, required=True)
parser.add_argument('--validation', type=Path, required=True)
args = parser.parse_args()
root = Path(__file__).resolve().parents[2]
previous = json.loads((root / 'quasar/build-re2-r7-astc-quality-20261010/artifact.json').read_text())
changed = ['src/compiler/glsl/bc_astc_pack.h', 'src/compiler/glsl/bc_decoder.glsl']
for name, digest in previous['files_lf_sha256'].items():
    path = args.baseline / name if name in changed else args.source / name
    assert hashlib.sha256(path.read_text().encode()).hexdigest() == digest, name
quality = json.loads((args.validation / 'gpu-comparison/results.json').read_text())
assert quality['gpu_tested'] and quality['alpha_coverage_nonregression']
assert len(quality['records']) == 30
assert all(r['gpu_vs_arm_oracle']['max'] <= 2 for r in quality['records'])
for name in ['synthetic-quality', 'partition-oracle', 'upload-oracle']:
    assert json.loads((args.validation / name / 'results.json').read_text())['status'] == 'PASS', name
validation = json.loads((args.validation / 'validation-summary.json').read_text())
assert len(validation['fallback_and_native_controls']) == 14
assert validation['image_requirements_cases'] == 408 and validation['astc_upload_cases'] == 38
patches_dir = root / 'quasar/radv-integration/mesa-26.3-devel/reengine-bcn-20261010'
patch_name = '0057-xclipse-bc7-astc-partitions-independent-channels.patch'
patch = []
for name in changed:
    before, after = (args.baseline / name).read_text(), (args.source / name).read_text()
    assert before != after
    patch.append(f'diff --git a/{name} b/{name}\n')
    patch.extend(difflib.unified_diff(before.splitlines(keepends=True), after.splitlines(keepends=True),
        fromfile=f'a/{name}', tofile=f'b/{name}'))
(patches_dir / patch_name).write_text(''.join(patch), newline='\n')
patches = sorted(patches_dir.glob('*.patch'))
names = sorted(set(re.findall(r'^\+\+\+ b/(.+)$', ''.join(p.read_text() for p in patches), re.M)))
scratch = Path(tempfile.mkdtemp(prefix='quasar-re2-r8-replay-'))
expected = {}
for name in names:
    dest = scratch / name
    dest.parent.mkdir(parents=True, exist_ok=True)
    dest.write_text((args.source / name).read_text(), newline='\n')
    expected[name] = hashlib.sha256(dest.read_text().encode()).hexdigest()
for patch in reversed(patches):
    subprocess.run(['git', 'apply', '--reverse', str(patch)], cwd=scratch, check=True)
for patch in patches:
    subprocess.run(['git', 'apply', str(patch)], cwd=scratch, check=True)
for name, digest in expected.items():
    assert hashlib.sha256((scratch / name).read_text().encode()).hexdigest() == digest, name
raw = args.driver.read_bytes()
assert raw[:6] == b'\x7fELF\x02\x01' and int.from_bytes(raw[18:20], 'little') == 183
digest = hashlib.sha256(raw).hexdigest()
package = root / 'packages/quasar940-adrenotools/reengine-fix-r8'
package.mkdir(exist_ok=True)
meta = json.loads((root / 'packages/quasar940-adrenotools/reengine-fix-r7/meta.json').read_text())
meta.update(name='reengine fix r8', packageVersion='Quasar-v0.2.5-reengine-fix-r8',
    description='Xclipse 940: BC7 para ASTC 4x4 com particoes e canais independentes; qualidade validada com texturas reais do RE2. BC5 ASTC, BC4 exato, BC1-3 nativos e BC6H HDR. Resultado visual em partida pendente.')
(package / 'meta.json').write_text(json.dumps(meta, indent=2, ensure_ascii=False) + '\n', newline='\n')
zip_path = root / 'dist/RADV_Quasar_v0.2.5_reengine_fix_r8.zip'
destination = Path('C:/Users/usuario/Downloads') / zip_path.name
assert not zip_path.exists() and not destination.exists()
with zipfile.ZipFile(zip_path, 'w', zipfile.ZIP_DEFLATED) as archive:
    archive.write(args.driver, 'vulkan.quasar.so')
    archive.write(package / 'meta.json', 'meta.json')
with zipfile.ZipFile(zip_path) as archive:
    assert set(archive.namelist()) == {'vulkan.quasar.so', 'meta.json'}
    assert hashlib.sha256(archive.read('vulkan.quasar.so')).hexdigest() == digest
    assert json.loads(archive.read('meta.json')) == meta
shutil.copyfile(zip_path, destination)
report = dict(driver_sha256=digest, driver_bytes=len(raw), zip_sha256=hashlib.sha256(zip_path.read_bytes()).hexdigest(),
    package=str(zip_path), download=str(destination), patch_replay='PASS', patches=[p.name for p in patches],
    files_lf_sha256=expected, validation=str(args.validation.resolve()), gpu_tested=True, game_tested=False)
(args.validation / 'artifact.json').write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps({k:v for k,v in report.items() if k not in ['files_lf_sha256', 'patches']}, indent=2))
