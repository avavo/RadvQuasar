import hashlib
import json
from pathlib import Path
import shutil
import zipfile

root = Path(__file__).resolve().parents[2]
name = 'Quasar-v0.4.5-R4-RE4-Auto'
driver = root / 'quasar/build-r4-re4-auto-20261018/vulkan.quasar.so'
validation_path = root / 'artifacts/re4-auto-profile-20261018/validation.json'
profile = root / 'quasar/radv-integration/vendored-mesa-r4-re4-auto-20261018/source.json'
parent = root / 'packages/quasar940-adrenotools/quasar4-r4-reengine-20261018'
out = root / 'packages/quasar940-adrenotools/quasar4-r4-re4-auto-20261018'
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
validation = json.loads(validation_path.read_bytes())
if validation['status'] != 'PASS' or validation['driver_sha256'] != sha(driver):
    raise SystemExit('Validation does not match this driver')
meta = json.loads((parent / 'meta.json').read_bytes())
attribution = meta['description'][meta['description'].index('\n\nPVRTC1'):]
meta.update({
    'name': name,
    'packageVersion': name + '-20261018',
    'driverVersion': '26.3.0-devel; Quasar 0.4.5 BCN R4 + RE4 automatic cache profile',
    'description': (
        'Quasar 0.4.5 BCN R4 with the existing RE Engine FUSE fix and an automatic RE4 profile. '
        'On Android, an executable basename matching re4.exe (case insensitive) defaults the Mesa '
        'disk shader cache limit to 2 GiB before Vulkan instance initialization. Explicit '
        'MESA_SHADER_CACHE_MAX_SIZE or legacy MESA_GLSL_CACHE_MAX_SIZE values take precedence. '
        'Other executables retain their previous cache limit. Partial unroll remains 8 by default '
        'on Xclipse 940; the FUSE fix remains enabled by default and can be disabled with '
        'QUASAR_REENGINE_FUSE_FIX=0. The shader compiler and pipeline cache identity are unchanged. '
        'VKD3D_SHADER_CACHE_PATH belongs to Wine/VKD3D and must be configured in the launcher. '
        'Driver only; no Wine, FEX, Wrapper or thermal control modifications. '
        'Validated with focused native Vulkan controls; no new RE4 FPS claim.' + attribution),
})
out.mkdir(parents=True, exist_ok=False)
shutil.copy2(driver, out / 'vulkan.quasar.so')
shutil.copy2(parent / 'THIRD_PARTY_NOTICES.txt', out / 'THIRD_PARTY_NOTICES.txt')
shutil.copy2(validation_path, out / 'validation.json')
shutil.copy2(profile, out / 'source-profile.json')
(out / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n', encoding='utf-8', newline='\n')
archive = out / (name + '.zip')
entries = ['THIRD_PARTY_NOTICES.txt', 'meta.json', 'validation.json', 'vulkan.quasar.so']
with zipfile.ZipFile(archive, 'w', zipfile.ZIP_DEFLATED) as z:
    for entry in entries:
        info = zipfile.ZipInfo(entry, (2026, 10, 18, 0, 0, 0))
        info.compress_type = zipfile.ZIP_DEFLATED
        z.writestr(info, (out / entry).read_bytes())
with zipfile.ZipFile(archive) as z:
    assert z.testzip() is None and sorted(z.namelist()) == sorted(entries)
    assert hashlib.sha256(z.read('vulkan.quasar.so')).hexdigest() == sha(driver)
manifest = {'zip_sha256': sha(archive), 'driver_sha256': sha(driver),
    'bytes': archive.stat().st_size, 'source_profile_sha256': sha(profile),
    'parent_driver_sha256': sha(parent / 'vulkan.quasar.so'),
    'pipeline_cache_uuid': validation['pipeline_cache_uuid'], 'validation': validation['status']}
(out / 'package-validation.json').write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
destination = Path('C:/Users/usuario/Downloads') / archive.name
if destination.exists():
    raise SystemExit('Refusing to overwrite download: ' + str(destination))
shutil.copy2(archive, destination)
assert sha(destination) == manifest['zip_sha256']
print(json.dumps({'download': str(destination), **manifest}, indent=2))
