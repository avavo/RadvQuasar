import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys

p=argparse.ArgumentParser();p.add_argument('source',type=Path);p.add_argument('build',type=Path)
p.add_argument('--profile',type=Path);p.add_argument('--output',type=Path);a=p.parse_args()
repo=Path(__file__).resolve().parents[2];out=a.output or repo/'quasar/build-compat6-20261013';out.mkdir(parents=True,exist_ok=True)
profile_path=a.profile or repo/'quasar/radv-integration/magellan-quasar4-compat6/profile.json'
profile=json.loads(profile_path.read_text())
for name,sha in profile['files_lf_sha256'].items():
    if hashlib.sha256((a.source/name).read_bytes().replace(b'\r\n',b'\n')).hexdigest()!=sha:
        raise ValueError('Source changed after replay: '+name)
env=os.environ.copy();env['PYTHONPATH']='C:/Users/usuario/AppData/Local/Temp/quasar-hints-python-20261011'
env['PATH']='C:/Users/usuario/tools/glslang-16.6.0/bin;C:/Users/usuario/AppData/Local/Temp/quasar-hints-python-20261011/bin;'+env['PATH']
ninja='C:/Users/usuario/AppData/Local/Temp/quasar-hints-python-20261011/bin/ninja.exe'
with (out/'driver-build.log').open('w') as log:
    result=subprocess.run([ninja,'-C',str(a.build),'src/amd/vulkan/libvulkan_radeon.so'],env=env,stdout=log,stderr=subprocess.STDOUT)
if result.returncode:
    print((out/'driver-build.log').read_text()[-8000:]);sys.exit(result.returncode)
library=a.build/'src/amd/vulkan/libvulkan_radeon.so';data=library.read_bytes()
if b'quasar-format-abi-pvrtc1-rgb32-v1' not in data:raise ValueError('New cache ABI absent')
(out/'driver-build.json').write_text(json.dumps({'status':'PASS','source_profile_sha256':hashlib.sha256(profile_path.read_bytes()).hexdigest(),
    'unstripped_driver_sha256':hashlib.sha256(data).hexdigest(),'gpu_tested':False,
    'log_sha256':hashlib.sha256((out/'driver-build.log').read_bytes()).hexdigest()},indent=2)+'\n')
print('compat6_driver_build=PASS gpu_tested=0')
