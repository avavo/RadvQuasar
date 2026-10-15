"""Exercise the production Android layout parser without platform stubs or ADB."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('output',type=Path)
p.add_argument('--zig',type=Path,required=True)
a=p.parse_args()
root=Path(__file__).resolve().parents[2]
a.output.mkdir(parents=True,exist_ok=False)
binary=a.output/'android-layout-test.exe'
module=root/'quasar/src/quasar_android_layout.c'
header=root/'quasar/include/quasar_android_layout.h'
harness=root/'quasar/tests/android-layout.c'
command=[str(a.zig),'cc','-std=c11','-O2','-Wall','-Wextra','-Werror',
         '-I'+str(header.parent),str(module),str(harness),'-o',str(binary)]
r=subprocess.run(command,capture_output=True,text=True)
(a.output/'build.log').write_text(r.stdout+r.stderr,encoding='utf-8')
if r.returncode:raise RuntimeError(r.stdout+r.stderr)
r=subprocess.run([str(binary)],capture_output=True,text=True)
(a.output/'validation.log').write_text(r.stdout+r.stderr,encoding='utf-8')
if r.returncode:raise RuntimeError(r.stdout+r.stderr)
sha=lambda f:hashlib.sha256(f.read_bytes()).hexdigest()
result={'status':'PASS','gpu_tested':False,'adb_required':False,'command':command,
        'inputs':{str(f):sha(f) for f in (module,header,harness)},'binary_sha256':sha(binary),
        'result':r.stdout.strip()}
(a.output/'validation.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
print(r.stdout.strip())
