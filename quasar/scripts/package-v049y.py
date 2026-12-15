"""Package the Quasar v0.4.9Y Android driver."""
import hashlib
import json
import subprocess
import zipfile
from pathlib import Path

root = Path(__file__).resolve().parents[2]
raw = root / 'dist/.quasar-v-bcn-fix-build/src/amd/vulkan/libvulkan_radeon.so'
evidence = root / 'dist/fuzzy-v049y'
evidence.mkdir(parents=True, exist_ok=True)
library = evidence / 'vulkan.quasar.so'
strip = Path.home() / 'android-ndk-r29/toolchains/llvm/prebuilt/windows-x86_64/bin/llvm-strip.exe'
subprocess.run([str(strip), '--strip-unneeded', str(raw), '-o', str(library)], check=True)
with zipfile.ZipFile(root / 'dist/RADV_QUASAR_v0.4.9X.zip') as base:
    meta = json.loads(base.read('meta.json'))
meta.update(name='Quasar RADV v0.4.9Y', packageVersion='Quasar-v0.4.9Y',
            description='Quasar RADV for Xclipse 940, 540, 920 and 530; memory budget reporting fix and diagnostics.')
package = root / 'dist/RADV_QUASAR_v0.4.9Y.zip'
with zipfile.ZipFile(package, 'w', zipfile.ZIP_DEFLATED, compresslevel=6) as target:
    for name, data in [('meta.json', (json.dumps(meta, indent=2) + '\n').encode()),
                       ('vulkan.quasar.so', library.read_bytes())]:
        item = zipfile.ZipInfo(name, (2026, 12, 15, 0, 0, 0))
        item.compress_type = zipfile.ZIP_DEFLATED
        item.external_attr = 0o644 << 16
        target.writestr(item, data)
with zipfile.ZipFile(package) as target:
    assert target.namelist() == ['meta.json', 'vulkan.quasar.so'] and target.testzip() is None
    assert target.read('vulkan.quasar.so') == library.read_bytes()
def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()
manifest = {
    'name': meta['name'], 'package_sha256': sha(package), 'library_sha256': sha(library),
    'raw_library_sha256': sha(raw), 'bytes': package.stat().st_size,
    'reference': 'JimVulkan/radv-xclipse@1fb017bd6fd0509b82f08463b89b53d05409b35f',
    'new_profiles': ['Xclipse 920 / Exynos 2200', 'Xclipse 530 / Exynos 1480'],
    'validation': 'Android release build and host tests only; GTA V crash reproduction pending',
}
(evidence / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
print(json.dumps(manifest, indent=2))
