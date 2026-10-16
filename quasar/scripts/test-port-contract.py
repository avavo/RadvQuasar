"""Validate platform and BCn integration rules without submitting GPU work."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--zig', type=Path, required=True)
parser.add_argument('--mesa-build', type=Path, required=True)
parser.add_argument('--output', type=Path, required=True)
args = parser.parse_args()
root = Path(__file__).resolve().parents[2]
args.output.mkdir(parents=True, exist_ok=True)
cases = [
    ('port-contract', ['quasar/tests/port-contract-host.c']),
    ('gpu-policy', ['quasar/tests/gpu-policy-host.c']),
    ('memory-layout', ['quasar/tests/memory-layout-host.c']),
    ('android-layout', ['quasar/tests/android-layout.c', 'quasar/src/quasar_android_layout.c']),
    ('sync-policy', ['quasar/tests/sync-policy-host.c', 'quasar/src/quasar_sync_policy.c']),
]
records = []
for name, sources in cases:
    binary = args.output / (name + '.exe')
    command = [str(args.zig), 'cc', '-std=c11', '-O2', '-UNDEBUG', '-Wall', '-Wextra', '-Werror',
               '-I' + str(root / 'quasar/include'), '-I' + str(root / 'mesa/include'),
               '-I' + str(args.mesa_build / 'src/amd/common'),
               *[str(root / source) for source in sources], '-o', str(binary)]
    build = subprocess.run(command, capture_output=True, text=True)
    (args.output / (name + '-build.log')).write_text(build.stdout + build.stderr)
    if build.returncode:
        raise RuntimeError(name + ': ' + build.stderr)
    run = subprocess.run([str(binary)], capture_output=True, text=True)
    (args.output / (name + '.log')).write_text(run.stdout + run.stderr)
    if run.returncode:
        raise RuntimeError(name + ': ' + run.stdout + run.stderr)
    records.append({'name': name, 'status': 'PASS', 'result': run.stdout.strip(),
                    'binary_sha256': hashlib.sha256(binary.read_bytes()).hexdigest()})
    print(run.stdout.strip(), flush=True)
inputs = {str(p.relative_to(root)).replace('\\', '/'): hashlib.sha256(p.read_bytes()).hexdigest()
          for p in sorted((root / 'quasar/include').glob('*.h'))}
for _, sources in cases:
    for source in sources:
        inputs[source] = hashlib.sha256((root / source).read_bytes()).hexdigest()
(args.output / 'summary.json').write_text(json.dumps({'status': 'PASS', 'gpu_work_submitted': False,
    'records': records, 'test_inputs_sha256': inputs}, indent=2) + '\n')
