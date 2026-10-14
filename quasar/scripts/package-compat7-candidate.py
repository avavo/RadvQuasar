"""Package only the exact Compat 7 library exercised on the Xclipse 940."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import struct
import subprocess
import zipfile

p = argparse.ArgumentParser()
p.add_argument('source', type=Path)
p.add_argument('build', type=Path)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
lab = root / 'quasar/build-compat7-20261013'
profile_path = root / 'quasar/radv-integration/magellan-quasar4-compat7/profile.json'
validation_path = root / 'data/devices/SM-S926B/2026-10-13-compat7-device/validation.json'
profile = json.loads(profile_path.read_text())
validation = json.loads(validation_path.read_text())
build = json.loads((lab / 'driver-build.json').read_text())
sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
if profile['status'] != 'PASS' or profile['tracked_build_input_coverage'] != 'PASS':
    raise ValueError('Source replay missing')
for name, digest in profile['files_lf_sha256'].items():
    if hashlib.sha256((a.source / name).read_bytes().replace(b'\r\n', b'\n')).hexdigest() != digest:
        raise ValueError('Source changed after replay: ' + name)
for name, digest in profile['patch_sha256'].items():
    if sha(profile_path.parent / name) != digest:
        raise ValueError('Patch changed after replay: ' + name)
if build['status'] != 'PASS' or build['source_profile_sha256'] != sha(profile_path):
    raise ValueError('Build and source profile differ')
raw = a.build / 'src/amd/vulkan/libvulkan_radeon.so'
if sha(raw) != build['unstripped_driver_sha256']:
    raise ValueError('Build binary changed')
if validation['status'] != 'GPU_TARGETED_PASS_KNOWN_SCENE_ISSUES' or not validation['gpu_tested_this_binary']:
    raise ValueError('Targeted device validation missing')
for tag, result in validation['executions'].items():
    for suffix, key in (('.json', 'record_sha256'), ('.log', 'log_sha256')):
        if sha(validation_path.parent / (tag + suffix)) != result[key]:
            raise ValueError('Device evidence changed: ' + tag)
out = root / 'packages/quasar940-adrenotools/quasar4-compat7-20261013'
out.mkdir(parents=True, exist_ok=True)
library = out / 'vulkan.quasar.so'
ndk = Path('C:/Users/usuario/android-ndk-r29/toolchains/llvm/prebuilt/windows-x86_64/bin')
subprocess.run([str(ndk / 'llvm-strip.exe'), '--strip-unneeded', '-o', str(library), str(raw)], check=True)
data = library.read_bytes()
if sha(library) != validation['driver_sha256']:
    raise ValueError('Packaged driver differs from the device-tested binary')
if data[:6] != b'\x7fELF\x02\x01' or struct.unpack_from('<H', data, 18)[0] != 183:
    raise ValueError('Wrong ELF target')
for name in ('performance_hints', 'execution_hints', 'frame_control', 'performance_telemetry'):
    if ('VK_QUASAR_' + name).encode() not in data:
        raise ValueError('Private extension missing: ' + name)
if profile['pipeline_cache_abi'].encode() not in data:
    raise ValueError('Cache ABI marker missing')
dynamic = subprocess.check_output([str(ndk / 'llvm-readelf.exe'), '-d', str(library)], text=True)
(lab / 'dynamic-linking.txt').write_text(dynamic)
if 'libc++_shared.so' in dynamic:
    raise ValueError('Unexpected C++ shared dependency')
meta = json.loads((root / 'packages/quasar940-adrenotools/quasar4-compat6-r2-20261013/meta.json').read_text())
license_text = (root / 'quasar/third_party/powervr-pvrtc/LICENSE.md').read_text()
meta.update(name='Quasar 4 Compat 7', packageVersion='Quasar-v0.2.6-quasar4-compat7-20261013',
    description='Xclipse 940 candidate. Adds extendedDynamicState3RasterizationStream (stream 0 only) and extendedDynamicState3ExtraPrimitiveOverestimationSize (extra 0 only), within unchanged hardware limits. 24 optional-state GPU cases match Compat 6 R2 static images; primary and secondary command buffers tested. Mesh, RGB and occlusion regression checks passed on this binary. No new extension names or measured FPS gain. Four QUASAR ABI v1 extensions and Compat 6 R2 fixes preserved. 15 optional features, PVRTC2 and task shaders remain unsupported. Known issues: Faux Pipeline Barriers colored artifacts and performance deficit unresolved; public shared presentation and game validation pending.\n\nPVRTC1 decoder/reference attribution:\n' + license_text)
(out / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
name = 'Quasar-v0.2.6-quasar4-compat7-AdrenoTools.zip'
archive = out / name
with zipfile.ZipFile(archive, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for filename in ('meta.json', 'vulkan.quasar.so'):
        entry = zipfile.ZipInfo(filename, date_time=(2026, 10, 13, 0, 0, 0))
        entry.compress_type = zipfile.ZIP_DEFLATED
        entry.external_attr = 0o644 << 16
        z.writestr(entry, (out / filename).read_bytes())
with zipfile.ZipFile(archive) as z:
    if z.namelist() != ['meta.json', 'vulkan.quasar.so'] or z.testzip() is not None:
        raise ValueError('Bad AdrenoTools archive')
manifest = {'status': validation['status'], 'gpu_tested_this_binary': True,
            'driver_sha256': sha(library), 'zip_sha256': sha(archive), 'zip_bytes': archive.stat().st_size,
            'zip_name': name, 'source_profile_sha256': sha(profile_path),
            'patches': len(profile['series']), 'source_files': len(profile['files_lf_sha256']),
            'device_validation_path': str(validation_path.relative_to(root)),
            'device_validation_sha256': sha(validation_path),
            'implemented_optional_features': profile['implemented_optional_features'],
            'remaining_optional_unsupported_count': 15, 'hardware_capability_increase': False,
            'new_extension_names': 0, 'private_extensions': 4, 'private_abi_version': 1,
            'pipeline_cache_abi': profile['pipeline_cache_abi'], 'fps_gain_measured_this_binary': False,
            'dx12_ultimate_certified': False, 'task_shader_supported': False,
            'known_issues': validation['known_issues']}
(out / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
destination = Path('C:/Users/usuario/Downloads') / name
shutil.copy2(archive, destination)
if sha(destination) != sha(archive):
    raise ValueError('Download copy differs')
print(json.dumps({'status': manifest['status'], 'zip': str(destination),
                  'zip_sha256': sha(archive), 'driver_sha256': sha(library)}))
