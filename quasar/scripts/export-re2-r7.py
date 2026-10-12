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
parser.add_argument('--output', type=Path, required=True)
args = parser.parse_args()
root = Path(__file__).resolve().parents[2]
patches_dir = root / 'quasar/radv-integration/mesa-26.3-devel/reengine-bcn-20261010'

def emit(name, paths):
    output = []
    for path in paths:
        before = (args.baseline / path).read_text()
        after = (args.source / path).read_text()
        if before == after:
            continue
        output.append(f'diff --git a/{path} b/{path}\n')
        output.extend(difflib.unified_diff(before.splitlines(keepends=True), after.splitlines(keepends=True),
                                          fromfile=f'a/{path}', tofile=f'b/{path}'))
    if not output:
        raise ValueError(f'Empty patch {name}')
    (patches_dir / name).write_text(''.join(output), newline='\n')

emit('0054-xclipse-astc-endpoint-alpha-quality.patch', ['src/compiler/glsl/bc_astc_pack.h'])
emit('0055-xclipse-bc5-bc7-astc-defaults.patch', ['src/amd/vulkan/radv_formats.c', 'src/amd/vulkan/radv_physical_device.c'])
view = 'src/amd/vulkan/radv_image_view.c'
if (args.baseline / view).exists() and (args.baseline / view).read_text() != (args.source / view).read_text():
    emit('0056-xclipse-bc7-mutable-srgb-views.patch', [view])
patches = sorted(patches_dir.glob('*.patch'))
names = set()
for patch in patches:
    names.update(re.findall(r'^\+\+\+ b/(.+)$', patch.read_text(), re.M))
scratch = Path(tempfile.mkdtemp(prefix='quasar-re2-r7-replay-'))
expected = {}
for name in sorted(names):
    destination = scratch / name
    destination.parent.mkdir(parents=True, exist_ok=True)
    destination.write_text((args.source / name).read_text(), newline='\n')
    expected[name] = hashlib.sha256(destination.read_text().encode()).hexdigest()
for patch in reversed(patches):
    subprocess.run(['git', 'apply', '--reverse', str(patch)], cwd=scratch, check=True)
for patch in patches:
    subprocess.run(['git', 'apply', str(patch)], cwd=scratch, check=True)
for name, digest in expected.items():
    assert hashlib.sha256((scratch / name).read_text().encode()).hexdigest() == digest, name
args.output.mkdir(parents=True, exist_ok=True)
raw = args.driver.read_bytes()
assert raw[:6] == b'\x7fELF\x02\x01' and int.from_bytes(raw[18:20], 'little') == 183
for name in ('src/amd/common/ac_gpu_info.h', 'src/amd/common/ac_descriptors.c', 'src/compiler/glsl/bc_decoder.glsl'):
    assert (args.source / name).read_text() == (args.baseline / name).read_text(), name
assert 'RADV_XCLIPSE_ASTC_HDR_PROBE' not in (args.source / 'src/amd/vulkan/radv_physical_device.c').read_text()
digest = hashlib.sha256(raw).hexdigest()
package = root / 'packages/quasar940-adrenotools/reengine-fix-r7'
package.mkdir(exist_ok=True)
meta = json.loads((root / 'packages/quasar940-adrenotools/reengine-fix-r6/meta.json').read_text())
meta.update(name='reengine fix r7', packageVersion='Quasar-v0.2.5-reengine-fix-r7',
            description='Xclipse 940: BC5 e BC7 em ASTC 4x4 por padrao; melhor ajuste de cor e alpha. BC4 exato, BC6H HDR preservado. Validado em sondas Vulkan; RE2 ainda precisa de teste em partida.')
(package / 'meta.json').write_text(json.dumps(meta, indent=2, ensure_ascii=False)+'\n', newline='\n')
zip_path = root / 'dist/RADV_Quasar_v0.2.5_reengine_fix_r7.zip'
if zip_path.exists():
    raise FileExistsError(zip_path)
with zipfile.ZipFile(zip_path, 'w', zipfile.ZIP_DEFLATED) as archive:
    archive.write(args.driver, 'vulkan.quasar.so')
    archive.write(package / 'meta.json', 'meta.json')
with zipfile.ZipFile(zip_path) as archive:
    assert set(archive.namelist()) == {'vulkan.quasar.so', 'meta.json'}
    assert hashlib.sha256(archive.read('vulkan.quasar.so')).hexdigest() == digest
    assert json.loads(archive.read('meta.json')) == meta
destination = Path('C:/Users/usuario/Downloads') / zip_path.name
if destination.exists():
    raise FileExistsError(destination)
shutil.copyfile(zip_path, destination)
report = {'driver_sha256': digest, 'driver_bytes': len(raw), 'zip_sha256': hashlib.sha256(zip_path.read_bytes()).hexdigest(),
          'package': str(zip_path), 'download': str(destination), 'patch_replay': 'PASS',
          'patches': [p.name for p in patches], 'files_lf_sha256': expected,
          'device_scope': 'Offscreen BCn, ASTC decoder and memory requirements', 'game_tested': False}
(args.output / 'artifact.json').write_text(json.dumps(report, indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k not in ('files_lf_sha256','patches')}, indent=2))
