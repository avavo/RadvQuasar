"""Check the production option cache under concurrent readers and numeric limits."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('output', type=Path)
p.add_argument('--zig', type=Path, required=True)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
a.output.mkdir(parents=True, exist_ok=False)
binary = a.output / 'cache-policy-host.exe'
inputs = [root / name for name in ('quasar/src/quasar_cache_policy.c', 'quasar/tests/cache-policy-host.c', 'quasar/include/quasar_cache_policy.h', 'quasar/src/quasar_options.c', 'quasar/include/quasar_options.h')]
command = [str(a.zig), 'cc', '-std=c11', '-O2', '-UNDEBUG', '-Wall', '-Wextra', '-Werror',
           '-I' + str(root / 'quasar/include'), str(inputs[0]), str(inputs[1]), str(inputs[3]), '-o', str(binary)]
r = subprocess.run(command, capture_output=True, text=True)
(a.output / 'build.log').write_text(r.stdout + r.stderr)
if r.returncode:
    raise RuntimeError(r.stderr)
r = subprocess.run([str(binary)], capture_output=True, text=True)
(a.output / 'validation.log').write_text(r.stdout + r.stderr)
if r.returncode:
    raise RuntimeError(r.stdout + r.stderr)
result = {'status': 'PASS', 'command': command, 'gpu_tested': False, 'result': r.stdout.strip(),
          'inputs': {str(f): hashlib.sha256(f.read_bytes()).hexdigest() for f in inputs}}
(a.output / 'validation.json').write_text(json.dumps(result, indent=2) + '\n')
print(r.stdout.strip())
