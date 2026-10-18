"""Validate the final loop-control experiment; GPU workloads run sequentially."""
from quasar_lab_device import required_adb_target
from pathlib import Path
import json
import re
import subprocess
import sys

root = Path(__file__).resolve().parents[2]
folder = root / 'artifacts/bcn-round3-20261017'
probe = root / 'quasar/build-bcn-round3-20261017/probe-loop-control'
base = ['--probe-directory', str(probe), '--serial', required_adb_target()]
manifest = json.loads((probe / 'build-manifest.json').read_bytes())
if not manifest.get('keep_extra_loop') or not manifest.get('bounded_submissions'):
    raise RuntimeError('Expected the bounded loop-control build')
observed = subprocess.check_output([
    'C:/Users/usuario/Downloads/platform-tools/adb.exe', '-s', required_adb_target(),
    'shell', 'cat /sys/kernel/gpu/gpu_info'], text=True)
faults = {k: int(v) for k, v in re.findall(
    r'"(GHG_S|GTO_S|GPF_S|GCF_S|GRH_S|GRF_S)"\s*:\s*"(\d+)"', observed)}
if faults != json.loads((folder / 'recovery-control01.json').read_bytes())['after']:
    raise RuntimeError('Device fault counters changed since recovery')

plan = []
for encoder, label in [('extra-selected', 'extra'), ('deferred', 'deferred')]:
    plan.append((f'bc7-loop-{label}-device01', [
        '--encoder', encoder, '--case', 'bc7-astc', '--case', 'bc7s-astc',
        '--repeats', '128', '--trials', '1']))
    plan.append((f'bc7-4k-loop-{label}01', [
        '--encoder', encoder, '--case', 'bc7-astc', '--performance-only',
        '--performance-size', '4096x4096', '--repeats', '8', '--trials', '3']))
plan.append(('bc7-loop-deferred-paired01', [
    '--encoder', 'paired-deferred', '--case', 'bc7-astc', '--case', 'bc7s-astc',
    '--performance-only', '--repeats', '128', '--trials', '3']))
plan.append(('bc7-loop-deferred-seed01', [
    '--encoder', 'deferred', '--case', 'bc7-astc', '--case', 'bc7s-astc',
    '--smoke', '--seed', '20261017']))

for name, args in plan:
    output = folder / name
    if (output / 'results.json').exists():
        previous = json.loads((output / 'results.json').read_bytes())
        if previous['status'].startswith('COMPLETE'):
            print('ALREADY_COMPLETE', name, flush=True)
            continue
        raise RuntimeError('Incomplete dataset requires inspection: ' + name)
    print('LOOP_CHECK_STAGE', name, flush=True)
    subprocess.run([sys.executable, str(root / 'quasar/scripts/run-bcn-storage-prototypes.py'),
                    '--output', str(output), *base, *args], check=True, cwd=root)
print('LOOP_CHECK_COMPLETE', flush=True)
