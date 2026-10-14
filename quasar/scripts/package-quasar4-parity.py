"""Package only the source-pinned and device-tested Quasar parity binary."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import struct
import subprocess
import zipfile

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--lab',type=Path,required=True)
p.add_argument('--evidence',type=Path,required=True)
p.add_argument('--ndk',type=Path,required=True)
p.add_argument('--output',type=Path,required=True)
a=p.parse_args()
root=Path(__file__).resolve().parents[2]
profile=root/'quasar/radv-integration/magellan-quasar4-parity/profile.json'
sha=lambda path:hashlib.sha256(path.read_bytes()).hexdigest()
validation=json.loads((a.evidence/'validation.json').read_text())
build=json.loads((a.lab/'driver-build.json').read_text())
manifest=json.loads(profile.read_text()); source=Path(build['source'])
library=a.lab/'vulkan.quasar.so'; driver_sha=sha(library)
if validation['status']!='PASS' or not build['gpu_tested'] or manifest['device_validation']['status']!='PASS':
    raise ValueError('Missing successful device validation')
if not driver_sha==validation['driver_sha256']==build['driver_sha256']==manifest['device_validation']['driver_sha256']:
    raise ValueError('Tested driver hash differs')
if not sha(profile)==build['source_profile_sha256']==validation['release_source_profile_sha256']:
    raise ValueError('Release profile differs')
for item in validation['passed_records']:
    if sha(a.evidence/(item['name']+'.json'))!=item['record_sha256'] or sha(a.evidence/(item['name']+'.log'))!=item['log_sha256']:
        raise ValueError('Recorded test changed: '+item['name'])
for item in validation['native_readbacks']:
    if sha(a.evidence/item['path'])!=item['sha256']: raise ValueError('Native reference changed')
for name,digest in manifest['files_lf_sha256'].items():
    path=source/name
    actual=hashlib.sha256(path.read_bytes().replace(b'\r\n',b'\n')).hexdigest() if path.exists() else None
    if actual!=digest: raise ValueError('Source changed: '+name)
for name,digest in manifest['patch_sha256'].items():
    if sha(profile.parent/name)!=digest: raise ValueError('Patch changed: '+name)
for name,digest in build['external_quasar_inputs'].items():
    if sha(root/name)!=digest: raise ValueError('External compiler input changed: '+name)
data=library.read_bytes()
if data[:6]!=b'\x7fELF\x02\x01' or struct.unpack_from('<HH',data,16)!=(3,183):
    raise ValueError('Expected little-endian AArch64 shared library')
readelf=a.ndk/'toolchains/llvm/prebuilt/windows-x86_64/bin/llvm-readelf.exe'
symbols=subprocess.check_output([str(readelf),'--dyn-syms',str(library)],text=True)
for name in ['vk_icdGetInstanceProcAddr','vk_icdNegotiateLoaderICDInterfaceVersion','vk_icdGetPhysicalDeviceProcAddr']:
    if name not in symbols: raise ValueError('ICD entrypoint missing: '+name)
dynamic=subprocess.check_output([str(readelf),'-d',str(library)],text=True)
if 'libc++_shared.so' in dynamic: raise ValueError('Unexpected shared C++ runtime dependency')
if a.output.exists(): raise ValueError('Choose a fresh package output')
a.output.mkdir(parents=True)
prior=root/'packages/quasar940-adrenotools/quasar4-integrated-20261014/meta.json'
meta=json.loads(prior.read_text())
attribution=meta['description'].split('\n\nPVRTC1 decoder/reference attribution:',1)[1]
meta.update(name='Quasar 4 Paridade',packageVersion='Quasar-v0.2.7-parity-20261014',
 description='Xclipse 940 / MAGELLAN. Integrated GPU; one family with four graphics/compute/transfer/sparse/protected queues. Samsung secure GPU DMA heap with protectedMemory and pipelineProtectedAccess. All 13 missing extensions from the supplied RADV/stock comparison are exposed with implemented functionality. BC1-BC7 exported; BC4-BC7 decoded by GPU compute. Native BC4 silicon proof remains inconclusive. Cooperative matrices FP16/FP32 use subgroup ALU; GPA timing only. BC4-BC7 min/max reduction is not advertised. Exact binary validated on SM-S926B; scanout/game/CTS validation not claimed.\n\nPVRTC1 decoder/reference attribution:'+attribution)
meta_bytes=(json.dumps(meta,indent=2,ensure_ascii=False)+'\n').encode('utf-8')
(a.output/'meta.json').write_bytes(meta_bytes)
shutil.copy2(library,a.output/library.name)
def archive(path,entries):
    with zipfile.ZipFile(path,'w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
        for name,blob in sorted(entries.items()):
            entry=zipfile.ZipInfo(name,date_time=(2026,10,14,0,0,0))
            entry.compress_type=zipfile.ZIP_DEFLATED;entry.external_attr=0o644<<16
            z.writestr(entry,blob)
    with zipfile.ZipFile(path) as z:
        if z.testzip() is not None: raise ValueError('ZIP CRC failed')
zip_path=a.output/'Quasar-v0.2.7-parity-AdrenoTools.zip'
archive(zip_path,{'meta.json':meta_bytes,'vulkan.quasar.so':data})
with zipfile.ZipFile(zip_path) as z:
    if set(z.namelist())!={'meta.json','vulkan.quasar.so'} or z.read('vulkan.quasar.so')!=data:
        raise ValueError('AdrenoTools archive bytes differ')
# Save the prepared source inputs and pinned patch chain alongside the driver.
entries={'profile.json':profile.read_bytes(),'README.md':profile.with_name('README.md').read_bytes(),
         'validation.json':(a.evidence/'validation.json').read_bytes(),
         'driver-build.json':(a.lab/'driver-build.json').read_bytes()}
entries['repository/quasar/radv-integration/magellan-quasar4-parity/profile.json']=profile.read_bytes()
entries['repository/quasar/radv-integration/magellan-quasar4-parity/README.md']=profile.with_name('README.md').read_bytes()
for name in manifest['series']:
    path=(profile.parent/name).resolve()
    entries['repository/'+str(path.relative_to(root)).replace('\\','/')]=path.read_bytes()
for name in manifest['files_lf_sha256']:
    path=source/name
    if path.is_file(): entries['prepared-mesa/'+name]=path.read_bytes().replace(b'\r\n',b'\n')
for name in build['external_quasar_inputs']:
    entries['repository/'+name]=(root/name).read_bytes()
for name in ['build-quasar4-parity.ps1','build-radv-android.ps1','prepare-quasar4-parity.py',
             'verify-mesa-series.py','build-parity-probes.py','build-bcn-pattern-probe.ps1',
             'summarize-parity-device.py','package-quasar4-parity.py','review-bc123-device.py']:
    entries['repository/quasar/scripts/'+name]=(root/'quasar/scripts'/name).read_bytes()
for path in (root/'quasar/tools').glob('*'):
    if path.is_file() and path.suffix in ['.c','.h','.inc']:
        entries['repository/quasar/tools/'+path.name]=path.read_bytes()
for path in (root/'quasar/tests/graphics/scenes').iterdir():
    if path.is_file() and path.suffix in ['.comp','.vert','.frag','.geom','.mesh','.task']:
        entries['repository/quasar/tests/graphics/scenes/'+path.name]=path.read_bytes()
for name in ['run-final-device.py','final-tests.py','profile-tested.json']:
    entries['laboratory/'+name]=(a.lab/name).read_bytes()
for path in a.evidence.rglob('*'):
    if path.is_file(): entries['evidence/'+str(path.relative_to(a.evidence)).replace('\\','/')]=path.read_bytes()
for path in (root/'quasar/third_party/powervr-pvrtc').rglob('*'):
    if path.is_file(): entries['repository/'+str(path.relative_to(root)).replace('\\','/')]=path.read_bytes()
source_zip=a.output/'Quasar-v0.2.7-parity-source-evidence.zip'
archive(source_zip,entries)
(a.output/'elf-dynamic.txt').write_text(dynamic)
shutil.copy2(a.evidence/'validation.json',a.output/'validation.json')
shutil.copy2(profile,a.output/'profile.json')
result={'status':'PASS','driver_sha256':driver_sha,'driver_bytes':len(data),
        'adrenotools_zip_sha256':sha(zip_path),'source_evidence_zip_sha256':sha(source_zip),
        'release_profile_sha256':sha(profile),'validation_sha256':sha(a.evidence/'validation.json'),
        'archive_root_entries':['meta.json','vulkan.quasar.so'],'gpu_tested':True,
        'delivery':'PENDING'}
(a.output/'package.json').write_text(json.dumps(result,indent=2)+'\n')
print(f'parity_package=PASS driver={driver_sha[:12]} ZIP={zip_path}')
