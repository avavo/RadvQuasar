"""Package Quasar R4 + RE Engine FUSE marker as an AdrenoTools ZIP (driver only, no Wrapper changes).

Requires the device validation written after the RE4 check run
(artifacts/re4-startup-20261018/driver-reengine-validation.json) to match the packaged library.
"""
from pathlib import Path
import hashlib
import json
import shutil
import subprocess
import zipfile

root = Path(__file__).resolve().parents[2]
build = root / 'quasar/build-r4-reengine-20261018'
raw = build / 'driver/src/amd/vulkan/libvulkan_radeon.so'
driver = build / 'vulkan.quasar.so'
r4 = root / 'packages/quasar940-adrenotools/quasar4-bcn-r4-experimental-20261017'
out = root / 'packages/quasar940-adrenotools/quasar4-r4-reengine-20261018'
profile_path = root / 'quasar/radv-integration/vendored-mesa-r4-reengine-20261018/source.json'
validation_path = root / 'artifacts/re4-startup-20261018/driver-reengine-validation.json'
strip = Path('C:/Users/usuario/android-ndk-r29/toolchains/llvm/prebuilt/windows-x86_64/bin/llvm-strip.exe')
name = 'Quasar-v0.4.5-R4-REEngine'
sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()

# Same post-processing as R4: --strip-unneeded reproduces the R4 package hash from its build.
subprocess.run([str(strip), '--strip-unneeded', '-o', str(driver), str(raw)], check=True)
driver_sha = sha(driver)
validation = json.loads(validation_path.read_text(encoding='utf-8'))
if validation.get('driver_sha256') != driver_sha or validation.get('status') not in ('PASS', 'PARTIAL'):
    raise SystemExit('Device validation missing, failed or for another library')
profile = json.loads(profile_path.read_text(encoding='utf-8'))

r4_meta = json.loads((r4 / 'meta.json').read_text(encoding='utf-8'))
attribution = r4_meta['description'][r4_meta['description'].index('\n\nPVRTC1'):]
meta = dict(r4_meta)
meta.update({
    'name': name,
    'description': ('Quasar 0.4.5 BCN R4 (unchanged rendering, shader compiler and defaults) plus a fix '
                    'for RE Engine games stored on Android shared storage: once per process, when the '
                    'executable folder has re_chunk_000.pak and is on FUSE, the driver creates the empty '
                    'natives/STM/.ciopfs marker so Wine stops scanning the game folder on every loose-file '
                    'check (RE4 Remake: 6.4 -> 14.5 FPS in the same scene). Disable with '
                    'QUASAR_REENGINE_FUSE_FIX=0 or debug.quasar_reengine_fuse_fix=0. No Wrapper change is '
                    'required.' + attribution),
    'packageVersion': name + '-20261018',
    'driverVersion': '26.3.0-devel; Quasar 0.4.5 BCN R4 + RE Engine FUSE marker',
})

out.mkdir(parents=True, exist_ok=False)
shutil.copy2(driver, out / 'vulkan.quasar.so')
shutil.copy2(r4 / 'THIRD_PARTY_NOTICES.txt', out / 'THIRD_PARTY_NOTICES.txt')
(out / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n', encoding='utf-8', newline='\n')
(out / 'validation.json').write_text(json.dumps(validation, indent=2) + '\n', encoding='utf-8', newline='\n')
shutil.copy2(profile_path, out / 'source-profile.json')
for patch in ['vk_xclipse_reengine.c', 'vk_xclipse_reengine.h']:
    shutil.copy2(root / 'mesa/src/vulkan/runtime' / patch, out / patch)
zip_path = out / (name + '.zip')
with zipfile.ZipFile(zip_path, 'w', zipfile.ZIP_DEFLATED) as z:
    for entry in ['THIRD_PARTY_NOTICES.txt', 'meta.json', 'validation.json', 'vulkan.quasar.so']:
        info = zipfile.ZipInfo(entry, date_time=(2026, 10, 18, 0, 0, 0))
        info.compress_type = zipfile.ZIP_DEFLATED
        z.writestr(info, (out / entry).read_bytes())
with zipfile.ZipFile(zip_path) as z:
    if z.testzip() is not None or sorted(z.namelist()) != ['THIRD_PARTY_NOTICES.txt', 'meta.json', 'validation.json', 'vulkan.quasar.so']:
        raise SystemExit('ZIP verification failed')
    if hashlib.sha256(z.read('vulkan.quasar.so')).hexdigest() != driver_sha:
        raise SystemExit('ZIP driver mismatch')
(out / 'package-validation.json').write_text(json.dumps({
    'zip': zip_path.name, 'zip_sha256': sha(zip_path), 'bytes': zip_path.stat().st_size,
    'driver_sha256': driver_sha, 'parent_driver_sha256': '09736ef61df8b97b430e9353b3c2c019e2a37d303c3783f1059f3076c5a7463b',
    'radv_build_id': profile['radv_build_id_override'], 'profile': profile['profile']}, indent=2) + '\n')
print('PACKAGED', zip_path, sha(zip_path), driver_sha)
