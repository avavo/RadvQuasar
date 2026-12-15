"""Package the experimental Xclipse 530 coherent-load DLC build."""
import hashlib
import json
from pathlib import Path
import subprocess
import zipfile

root = Path(__file__).resolve().parents[2]
raw = root / 'dist/.quasar-v-bcn-fix-build/src/amd/vulkan/libvulkan_radeon.so'
output = root / 'dist/a55-coherent-dlc-v049ag'
output.mkdir(exist_ok=True)
library = output / 'vulkan.quasar.so'
tools = Path.home() / 'android-ndk-r29/toolchains/llvm/prebuilt/windows-x86_64/bin'
header = subprocess.check_output([str(tools / 'llvm-readelf.exe'), '-h', str(raw)], text=True)
if 'AArch64' not in header or 'DYN' not in header:
    raise RuntimeError('Expected an AArch64 shared library')
subprocess.run([str(tools / 'llvm-strip.exe'), '--strip-unneeded', str(raw), '-o', str(library)], check=True)
with zipfile.ZipFile(root / 'dist/RADV_QUASAR_v0.4.9Z_CYBER_TEST.zip') as base:
    meta = json.loads(base.read('meta.json'))
    meta.update(name='Quasar RADV v0.4.9AG A55 Coherent DLC Test', packageVersion='Quasar-v0.4.9AG-A55-Coherent-DLC-Test',
                description='Experimental Xclipse 530 coherent-load DLC, low virtual address preference, ordered VMEM, CMASK and query synchronization.')
package = root / 'dist/RADV_QUASAR_v0.4.9AG_A55_COHERENT_DLC_TEST.zip'
with zipfile.ZipFile(package, 'x', zipfile.ZIP_DEFLATED, compresslevel=6) as target:
    for name, data in [('meta.json', (json.dumps(meta, indent=2) + '\n').encode()),
                       ('vulkan.quasar.so', library.read_bytes())]:
        entry = zipfile.ZipInfo(name, (2026, 12, 15, 0, 0, 0))
        entry.compress_type = zipfile.ZIP_DEFLATED
        entry.external_attr = 0o644 << 16
        target.writestr(entry, data)
with zipfile.ZipFile(package) as target:
    assert target.namelist() == ['meta.json', 'vulkan.quasar.so']
    assert target.testzip() is None and target.read('vulkan.quasar.so') == library.read_bytes()

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

manifest = {'name': meta['name'], 'package_sha256': sha(package), 'library_sha256': sha(library),
            'raw_library_sha256': sha(raw), 'validation': 'Android ARM64 build and ZIP checks; A55 device test pending'}
(output / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
print(json.dumps(manifest, indent=2))
