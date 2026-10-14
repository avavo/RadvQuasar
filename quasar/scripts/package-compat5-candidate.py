"""Package the prepared build in AdrenoTools format; never label pending GPU changes as passed."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import struct
import subprocess
import zipfile

repo=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('build',type=Path)
p.add_argument('source',type=Path)
args=p.parse_args()
profile_dir=repo/'quasar/radv-integration/magellan-quasar4-compat5'
profile=json.loads((profile_dir/'profile.json').read_text())
if profile['status']!='PASS':raise ValueError('Source replay missing')
for name,expected in profile['files_lf_sha256'].items():
    if hashlib.sha256((args.source/name).read_bytes().replace(b'\r\n',b'\n')).hexdigest()!=expected:
        raise ValueError('Source changed after replay: '+name)
tests=repo/'quasar/build-occlusion-20261013/host-tests/validation.json'
test=json.loads(tests.read_text())
if test['status']!='PASS' or test['cases']+test['android_release_cases']+test['front_buffer_cases']!=29:
    raise ValueError('Host safety tests missing')
out=repo/'packages/quasar940-adrenotools/quasar4-compat5-20261013'
out.mkdir(parents=True,exist_ok=True)
library=out/'vulkan.quasar.so'
strip='C:/Users/usuario/android-ndk-r29/toolchains/llvm/prebuilt/windows-x86_64/bin/llvm-strip.exe'
subprocess.run([strip,'--strip-unneeded','-o',str(library),str(args.build/'src/amd/vulkan/libvulkan_radeon.so')],check=True)
elf=library.read_bytes()
if elf[:6]!=b'\x7fELF\x02\x01' or struct.unpack_from('<H',elf,18)[0]!=183:
    raise ValueError('Not an Android arm64 ELF')
extensions=['performance_hints','execution_hints','frame_control','performance_telemetry']
for extension in extensions:
    if ('VK_QUASAR_'+extension).encode() not in elf:raise ValueError('Missing private extension: '+extension)
meta=json.loads((repo/'packages/quasar940-adrenotools/quasar4-throughput4-20261012/meta.json').read_text())
meta.update(name='Quasar 4 Compat 5 Full Candidate',packageVersion='Quasar-v0.2.6-quasar4-compat5-full-candidate-20261013',
    description='Candidate: occlusion and asynchronous fence fixes previously device-tested; RGB/BGR8, RGB16, ASTC8x8, lossless BC5/BC7 and conditional shared presentation prepared. Expanded binary GPU validation pending. Mesh/task and DX12 Ultimate remain unavailable.')
(out/'meta.json').write_text(json.dumps(meta,indent=2)+'\n')
zip_path=out/'Quasar-v0.2.6-quasar4-compat5-full-candidate-AdrenoTools.zip'
with zipfile.ZipFile(zip_path,'w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
    for name in ['meta.json','vulkan.quasar.so']:
        entry=zipfile.ZipInfo(name,date_time=(2026,10,13,0,0,0));entry.compress_type=zipfile.ZIP_DEFLATED;entry.external_attr=0o644<<16
        z.writestr(entry,(out/name).read_bytes())
with zipfile.ZipFile(zip_path) as z:
    if z.namelist()!=['meta.json','vulkan.quasar.so'] or z.testzip() is not None:raise ValueError('Bad archive')
sha=lambda f:hashlib.sha256(f.read_bytes()).hexdigest()
manifest={'status':'HOST_READY_ADDITIONAL_GPU_VALIDATION_PENDING','gpu_validated_full_binary':False,
    'driver_sha256':sha(library),'zip_sha256':sha(zip_path),'zip_bytes':zip_path.stat().st_size,
    'source_profile_sha256':sha(profile_dir/'profile.json'),'host_tests_sha256':sha(tests),
    'host_safety_cases':29,'private_extensions':4,'private_abi_version':1,
    'base_device_validated_binary_sha256':'4ecb9e5eea45bddb085d4b92f3f0623bb9b729533bc431a1b26f68c777d4a0a6',
    'unimplemented':['mesh/task shader support','DX12 Ultimate certification','automatic PVRTC decoding'],
    'source_changes':sorted(name for name,h in profile['files_lf_sha256'].items()
        if json.loads((repo/'quasar/radv-integration/magellan-quasar4-throughput4/profile.json').read_text())['files_lf_sha256'].get(name)!=h)}
(out/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
destination=Path('C:/Users/usuario/Downloads')/zip_path.name
shutil.copy2(zip_path,destination)
if sha(destination)!=sha(zip_path):raise ValueError('Download copy mismatch')
print(json.dumps({'status':manifest['status'],'driver_sha256':manifest['driver_sha256'],'zip_sha256':manifest['zip_sha256'],'zip':str(destination)}))
