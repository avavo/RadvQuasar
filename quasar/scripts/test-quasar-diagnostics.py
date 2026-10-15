"""Build the actual diagnostics module and exercise its controls and thread accounting."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('output', type=Path)
p.add_argument('--zig', type=Path, required=True)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
if a.output.exists():
    raise ValueError('Choose a fresh test output')
a.output.mkdir(parents=True)
obj = a.output / 'quasar-diagnostics.o'
exe = a.output / 'quasar-diagnostics-test.exe'
include = root / 'quasar/include'
subprocess.run([str(a.zig), 'cc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
    '-DQUASAR_DIAGNOSTICS_TEST', '-I' + str(include), '-c', str(root / 'quasar/src/quasar_diagnostics.c'), '-o', str(obj)], check=True)
subprocess.run([str(a.zig), 'c++', '-std=c++17', '-O2', '-Wall', '-Wextra', '-Werror', '-pthread',
    '-I' + str(include), str(root / 'quasar/tests/diagnostics-host.cpp'), str(obj), '-o', str(exe)], check=True)
base = {k:v for k,v in os.environ.items() if not k.startswith(('QUASAR_', 'RADV_XCLIPSE_'))}
disabled = {'QUASAR_LOG':'0','QUASAR_PROFILE':'0','QUASAR_PROFILE_CPU':'0',
    'RADV_XCLIPSE_LOG':'2','RADV_XCLIPSE_PERF':'1','RADV_XCLIPSE_CPU_PROFILE':'1'}
enabled = {'QUASAR_LOG':'1','QUASAR_PROFILE':'1','QUASAR_PROFILE_CPU':'1','QUASAR_PROFILE_MS':'1000'}
cases = [('disabled',disabled),('enabled',enabled),('concurrency',enabled),
    ('properties',{}),('properties-profile',{}),('window',{**enabled,'QUASAR_PROFILE_MS':'1'}),
    ('cpu-only',{'QUASAR_LOG':'0','QUASAR_PROFILE':'0','QUASAR_PROFILE_CPU':'1'}),
    ('enabled',{'RADV_XCLIPSE_LOG':'1','RADV_XCLIPSE_PERF':'1','RADV_XCLIPSE_CPU_PROFILE':'1'}),
    ('disabled',{'QUASAR_LOG':'bad','QUASAR_PROFILE':'2','QUASAR_PROFILE_CPU':'-1'})]
logs = []
for index,(case,env) in enumerate(cases):
    result = subprocess.run([str(exe),case], env={**base,**env}, capture_output=True, text=True, check=True)
    logs.append(result.stdout + result.stderr)
    print(f'case={index+1} {result.stdout.strip()}', flush=True)
(a.output / 'validation.log').write_text(''.join(logs))
sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
result = {'status':'PASS','cases':len(cases),'threads':64,'mixed_events':128000,'gpu_tested':False,
    'module_sha256':sha(root / 'quasar/src/quasar_diagnostics.c'),
    'header_sha256':sha(include / 'quasar_diagnostics.h'),
    'harness_sha256':sha(root / 'quasar/tests/diagnostics-host.cpp'),
    'executable_sha256':sha(exe),'log_sha256':sha(a.output / 'validation.log')}
(a.output / 'validation.json').write_text(json.dumps(result,indent=2)+'\n')
