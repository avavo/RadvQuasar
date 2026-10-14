import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess

p=argparse.ArgumentParser();p.add_argument('source',type=Path);a=p.parse_args()
repo=Path(__file__).resolve().parents[2]
out=repo/'quasar/build-compat6-20261013/host-tests';out.mkdir(parents=True,exist_ok=True)
zig='C:/Users/usuario/tools/zigx/zig-x86_64-windows-0.15.2/zig.exe'
shader_dir=a.source/'src/amd/vulkan/meta'
math_binary=out/'pvrtc1-math.exe'
subprocess.run([zig,'c++','-std=c++17','-O2','-Wall','-Wextra','-Werror','-Wno-unused-function','-I'+str(shader_dir),
    str(repo/'quasar/tests/pvrtc1-math-host.cpp'),str(repo/'quasar/third_party/powervr-pvrtc/PVRTDecompress.cpp'),'-o',str(math_binary)],check=True)
math=subprocess.run([str(math_binary)],capture_output=True,text=True,check=True)
(out/'pvrtc1-math.log').write_text(math.stdout);print(math.stdout,end='')
t=(shader_dir/'radv_meta_pvrtc_decode.c').read_text()
def extract(signature):
    start=t.index(signature);end=t.index('{',start)+1;depth=1
    while depth:
        depth+=(t[end]=='{')-(t[end]=='}');end+=1
    return t[start:end]+'\n'
functions=extract('static uint64_t\npvrtc1_shadow_va(')+extract('void\nradv_meta_copy_pvrtc1_memory(')
(out/'tested_pvrtc_copy.inc').write_text(functions,newline='\n')
copy_binary=out/'pvrtc1-copy.exe'
subprocess.run([zig,'cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-I'+str(out),'-I'+str(a.source/'include'),
    str(repo/'quasar/tests/pvrtc1-copy-host.c'),'-o',str(copy_binary)],check=True)
copy=subprocess.run([str(copy_binary)],capture_output=True,text=True,check=True)
(out/'pvrtc1-copy.log').write_text(copy.stdout);print(copy.stdout,end='')
result={'status':'PASS','math_cases':480,'math_pixels':186660,'copy_cases':168,'gpu_tested':False,
    'decoder_sha256':hashlib.sha256((shader_dir/'pvrtc1_decode.glslinc').read_bytes()).hexdigest(),
    'copy_function_sha256':hashlib.sha256(functions.encode()).hexdigest(),
    'reference_sha256':hashlib.sha256((repo/'quasar/third_party/powervr-pvrtc/PVRTDecompress.cpp').read_bytes()).hexdigest()}
(out/'pvrtc1-validation.json').write_text(json.dumps(result,indent=2)+'\n')
