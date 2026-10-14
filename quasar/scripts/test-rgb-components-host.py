import argparse
import hashlib
import json
from pathlib import Path
import subprocess
p=argparse.ArgumentParser();p.add_argument('source',type=Path);a=p.parse_args()
repo=Path(__file__).resolve().parents[2];out=repo/'quasar/build-compat6-20261013/host-tests';out.mkdir(parents=True,exist_ok=True)
t=(a.source/'src/amd/vulkan/radv_formats.c').read_text()
def extract(signature):
    start=t.index(signature);end=t.index('{',start)+1;depth=1
    while depth:
        depth+=(t[end]=='{')-(t[end]=='}');end+=1
    return t[start:end]+'\n'
signatures=['VkFormat\nradv_xclipse_rgb8_backing_format(','unsigned\nradv_xclipse_rgb_component_bytes(',
    'bool\nradv_xclipse_rgb8_format(','VkFormat\nradv_xclipse_rgb_component_format(',
    'bool\nradv_xclipse_rgb_image(','VkFormat\nradv_pvrtc1_backing_format(',
    'bool\nradv_xclipse_pvrtc1_format(','static void\nradv_physical_device_get_format_properties(']
functions='\n'.join(extract(s) for s in signatures)
(out/'tested_rgb_components.inc').write_text(functions,newline='\n')
zig='C:/Users/usuario/tools/zigx/zig-x86_64-windows-0.15.2/zig.exe';binary=out/'rgb-components.exe'
subprocess.run([zig,'cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-I'+str(out),'-I'+str(a.source/'include'),
    str(repo/'quasar/tests/rgb-components-host.c'),'-o',str(binary)],check=True)
r=subprocess.run([str(binary)],capture_output=True,text=True,check=True);print(r.stdout,end='');(out/'rgb-components.log').write_text(r.stdout)
(out/'rgb-components.json').write_text(json.dumps({'status':'PASS','cases':29,'gpu_tested':False,
    'functions_sha256':hashlib.sha256(functions.encode()).hexdigest(),
    'scope':'Exact format helpers with mocked native format queries; verifies R16/R32 component width and preservation of native RGB32 linear and buffer properties.'},indent=2)+'\n')
