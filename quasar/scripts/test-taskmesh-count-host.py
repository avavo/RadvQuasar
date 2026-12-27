import argparse
import hashlib
import json
from pathlib import Path
import subprocess

p=argparse.ArgumentParser()
p.add_argument('source',type=Path)
a=p.parse_args()
repo=Path(__file__).resolve().parents[2]
out=repo/'quasar/build-compat6-20261013/host-tests'
out.mkdir(parents=True,exist_ok=True)
path=a.source/'src/amd/vulkan/radv_cmd_buffer.c'
t=path.read_text()
start=t.index('static void\nradv_emit_indirect_taskmesh_draw_packets(')
brace=t.index('{',start); end=brace+1; depth=1
while depth:
    depth+=(t[end]=='{')-(t[end]=='}');end+=1
function=t[start:end]+'\n'
(out/'tested_taskmesh_count.inc').write_text(function,newline='\n')
zig='C:/Users/usuario/tools/zigx/zig-x86_64-windows-0.15.2/zig.exe'
binary=out/'taskmesh-count-guard.exe'
subprocess.run([zig,'cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-I'+str(out),'-I'+str(repo/'quasar/include'),str(repo/'quasar/tests/taskmesh-count-guard-host.c'),'-o',str(binary)],check=True)
r=subprocess.run([str(binary)],capture_output=True,text=True,check=True)
(out/'taskmesh-count-guard.log').write_text(r.stdout)
(out/'taskmesh-count-guard.json').write_text(json.dumps({'status':'PASS','cases':int(r.stdout.split('cases=')[1].split()[0]),'gpu_tested':False,
    'function_sha256':hashlib.sha256(function.encode()).hexdigest(),
    'source_sha256':hashlib.sha256(path.read_bytes().replace(b'\r\n',b'\n')).hexdigest(),
    'scope':'Exact C function with simulated packet execution; GPU memory visibility and actual firmware remain untested.'},indent=2)+'\n')
print(r.stdout,end='')
