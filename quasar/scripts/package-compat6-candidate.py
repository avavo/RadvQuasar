import argparse
import hashlib
import json
from pathlib import Path
import shutil
import struct
import subprocess
import zipfile

p=argparse.ArgumentParser();p.add_argument('source',type=Path);p.add_argument('build',type=Path);a=p.parse_args()
repo=Path(__file__).resolve().parents[2];lab=repo/'quasar/build-compat6-20261013'
profile_path=repo/'quasar/radv-integration/magellan-quasar4-compat6/profile.json'
profile=json.loads(profile_path.read_text());sha=lambda f:hashlib.sha256(f.read_bytes()).hexdigest()
if profile['status']!='PASS':raise ValueError('Source replay not passed')
for name,digest in profile['files_lf_sha256'].items():
    if hashlib.sha256((a.source/name).read_bytes().replace(b'\r\n',b'\n')).hexdigest()!=digest:
        raise ValueError('Source changed after replay: '+name)
build=json.loads((lab/'driver-build.json').read_text())
if build['status']!='PASS' or build['source_profile_sha256']!=sha(profile_path):raise ValueError('Build/profile mismatch')
raw=a.build/'src/amd/vulkan/libvulkan_radeon.so'
if sha(raw)!=build['unstripped_driver_sha256']:raise ValueError('Build binary changed')
test_paths=[repo/'quasar/build-occlusion-20261013/host-tests/validation.json',
    lab/'host-tests/taskmesh-count-guard.json',lab/'host-tests/rgb-components.json',lab/'host-tests/pvrtc1-validation.json']
tests=[json.loads(f.read_text()) for f in test_paths]
if any(t['status']!='PASS' for t in tests):raise ValueError('Host validation missing')
cases=tests[0]['cases']+tests[0]['android_release_cases']+tests[0]['front_buffer_cases']+tests[1]['cases']+tests[2]['cases']+tests[3]['math_cases']+tests[3]['copy_cases']
if cases!=733:raise ValueError('Unexpected host case count')
validation_path=repo/'data/devices/SM-S926B/2026-10-13-compat6-device/validation.json'
validation=json.loads(validation_path.read_text())
if validation['status']!='GPU_TARGETED_PASS_KNOWN_SCENE_ISSUES':raise ValueError('Device validation missing')
out=repo/'packages/quasar940-adrenotools/quasar4-compat6-r2-20261013';out.mkdir(parents=True,exist_ok=True)
library=out/'vulkan.quasar.so'
strip='C:/Users/usuario/android-ndk-r29/toolchains/llvm/prebuilt/windows-x86_64/bin/llvm-strip.exe'
subprocess.run([strip,'--strip-unneeded','-o',str(library),str(raw)],check=True)
data=library.read_bytes()
if sha(library)!=validation['driver_sha256']:raise ValueError('Device-tested binary differs from packaged driver')
if data[:6]!=b'\x7fELF\x02\x01' or struct.unpack_from('<H',data,18)[0]!=183:raise ValueError('Wrong ELF target')
extensions=['performance_hints','execution_hints','frame_control','performance_telemetry']
for name in extensions:
    if ('VK_QUASAR_'+name).encode() not in data:raise ValueError('Missing private extension: '+name)
if b'quasar-format-abi-pvrtc1-rgb32-v1' not in data:raise ValueError('Cache ABI marker missing')
readelf='C:/Users/usuario/android-ndk-r29/toolchains/llvm/prebuilt/windows-x86_64/bin/llvm-readelf.exe'
dynamic=subprocess.check_output([readelf,'-d',str(library)],text=True)
(lab/'dynamic-linking.txt').write_text(dynamic)
if 'libc++_shared.so' in dynamic:raise ValueError('Unexpected shared C++ dependency')
meta=json.loads((repo/'packages/quasar940-adrenotools/quasar4-throughput4-20261012/meta.json').read_text())
license_text=(repo/'quasar/third_party/powervr-pvrtc/LICENSE.md').read_text()
meta.update(name='Quasar 4 Compat 6 R2',packageVersion='Quasar-v0.2.6-quasar4-compat6-r2-20261013',
    description='Xclipse 940 candidate with targeted GPU checks: occlusion counts/copies, RGB/BGR8 and RGB16/32 transfers and sampling, host image copies, automatic GPU PVRTC1 decode, and mesh direct/indirect draws through GPU-generated commands. taskShader is disabled after SGPU rejected gang submission. Four QUASAR ABI v1 extensions preserved. Conditional Android shared presentation. Known issues: colored artifacts in the Faux Pipeline Barriers scene and remaining performance deficit; R2 game/FPS validation pending. PVRTC2 and 17 optional unsupported features remain unavailable. New pipeline cache ABI.\n\nPVRTC1 decoder/reference attribution:\n'+license_text)
(out/'meta.json').write_text(json.dumps(meta,indent=2)+'\n')
name='Quasar-v0.2.6-quasar4-compat6-r2-AdrenoTools.zip';archive=out/name
with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
    for filename in ['meta.json','vulkan.quasar.so']:
        entry=zipfile.ZipInfo(filename,date_time=(2026,10,13,0,0,0));entry.compress_type=zipfile.ZIP_DEFLATED;entry.external_attr=0o644<<16
        z.writestr(entry,(out/filename).read_bytes())
with zipfile.ZipFile(archive) as z:
    if z.namelist()!=['meta.json','vulkan.quasar.so'] or z.testzip() is not None:raise ValueError('Bad AdrenoTools archive')
manifest={'status':validation['status'],'gpu_tested_this_binary':True,
    'driver_sha256':sha(library),'zip_sha256':sha(archive),'zip_bytes':archive.stat().st_size,
    'source_profile_sha256':sha(profile_path),'patches':len(profile['series']),'source_files':len(profile['files_lf_sha256']),
    'host_cases':cases,'host_reference_pixels':tests[3]['math_pixels'],
    'host_test_manifests':{str(f.relative_to(repo)):sha(f) for f in test_paths},
    'private_extensions':4,'private_abi_version':1,'pipeline_cache_abi':profile['pipeline_cache_abi'],
    'new_native_candidates':['VK_EXT_mesh_shader','VK_IMG_format_pvrtc'],
    'conditional_android_loader_extension':'VK_KHR_shared_presentable_image',
    'dx12_ultimate_certified':False,'fps_gain_measured_this_binary':False,
    'unchanged_unsupported_feature_count':17,'pvrtc2_supported':False,
    'task_shader_supported':False,'device_validation_sha256':sha(validation_path),'known_issues':validation['known_issues'],
    'inherited_gpu_verified_binary_sha256':profile['inherited_gpu_verified_binary_sha256']}
(out/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
destination=Path('C:/Users/usuario/Downloads')/name;shutil.copy2(archive,destination)
if sha(destination)!=sha(archive):raise ValueError('Download copy differs')
print(json.dumps({'status':manifest['status'],'zip':str(destination),'zip_sha256':manifest['zip_sha256'],
    'driver_sha256':manifest['driver_sha256'],'host_cases':cases,'gpu_tested_this_binary':True}))
