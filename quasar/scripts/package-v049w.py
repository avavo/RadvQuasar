"""Package the locally built Quasar v0.4.9W and record its exact contents."""
import hashlib
import json
import subprocess
import zipfile
from pathlib import Path

root = Path(__file__).resolve().parents[2]
raw = root / 'dist/.quasar-v-bcn-fix-build/src/amd/vulkan/libvulkan_radeon.so'
evidence = root / 'dist/a56-xclipse540-validation/v049w'
evidence.mkdir(parents=True, exist_ok=True)
library = evidence / 'vulkan.quasar.so'
strip = Path('C:/Users/usuario/android-ndk-r29/toolchains/llvm/prebuilt/windows-x86_64/bin/llvm-strip.exe')
subprocess.run([str(strip), '--strip-unneeded', str(raw), '-o', str(library)], check=True)
with zipfile.ZipFile(root / 'dist/RADV_QUASAR_v0.4.9U.zip') as base:
    meta = json.loads(base.read('meta.json'))
meta.update(name='Quasar RADV v0.4.9W', packageVersion='Quasar-v0.4.9W',
            description='Quasar RADV for Xclipse 940 and 540; modern geometry support for the Galaxy A56.')
package = root / 'dist/RADV_QUASAR_v0.4.9W.zip'
with zipfile.ZipFile(package, 'w', zipfile.ZIP_DEFLATED, compresslevel=6) as target:
    for name, data in [('meta.json', (json.dumps(meta, indent=2) + '\n').encode()),
                       ('vulkan.quasar.so', library.read_bytes())]:
        item = zipfile.ZipInfo(name, (2026, 12, 14, 0, 0, 0))
        item.compress_type = zipfile.ZIP_DEFLATED
        item.external_attr = 0o644 << 16
        target.writestr(item, data)
with zipfile.ZipFile(package) as target:
    assert target.namelist() == ['meta.json', 'vulkan.quasar.so'] and target.testzip() is None
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
manifest = {'name': meta['name'], 'package_sha256': sha(package), 'library_sha256': sha(library),
            'raw_library_sha256': sha(raw), 'bytes': package.stat().st_size,
            'ram_policy': 'T adaptive/recycling preview reverted to prior policy',
            'a56_geometry': 'modern path enabled', 'device_validation': 'pending'}
(evidence / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
print(json.dumps(manifest, indent=2))
