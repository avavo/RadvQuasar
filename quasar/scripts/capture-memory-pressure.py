"""Capture read-only Android memory evidence without launching or changing apps."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import time

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--adb', required=True)
p.add_argument('--output', type=Path, required=True)
p.add_argument('--app', default='com.winlator.vanilla')
p.add_argument('--seconds', type=int, default=120, choices=range(1, 3601))
a = p.parse_args()
if not re.fullmatch(r'[\w.]+', a.app): p.error('Invalid package')
a.output.mkdir(parents=True, exist_ok=False)

def read(*args):
    r = subprocess.run([a.adb, *args], capture_output=True, timeout=25)
    return {'available': r.returncode == 0, 'text': (r.stdout + r.stderr).decode(errors='replace')}

rows = []
deadline = time.monotonic() + a.seconds
while time.monotonic() < deadline:
    row = {'time_unix': time.time(), 'meminfo': read('shell', 'cat', '/proc/meminfo'),
           'psi': read('shell', 'cat', '/proc/pressure/memory'),
           'gpu_global_used': read('shell', 'cat', '/sys/devices/platform/16e00000.sgpu/mem_info_gtt_used'),
           'gpu_processes': read('shell', 'cat', '/sys/kernel/gpu/mem_info')}
    rows.append(row)
    time.sleep(min(1, max(0, deadline - time.monotonic())))
context = {'app': a.app, 'app_meminfo': read('shell', 'dumpsys', 'meminfo', a.app),
           'exit_info': read('shell', 'dumpsys', 'activity', 'exit-info', a.app),
           'lmkd': read('logcat', '-d', '-v', 'brief', '-t', '200', 'lmkd:I', 'ActivityManager:I', '*:S'),
           'app_version': read('shell', 'dumpsys', 'package', a.app)}
for name, value in [('samples.json', rows), ('context.json', context)]:
    (a.output / name).write_text(json.dumps(value, indent=2) + '\n')
metrics = []
for row in rows:
    if not row['meminfo']['available']: continue
    values = {k: int(v) for k, v in re.findall(r'^(MemTotal|MemAvailable|CmaTotal|CmaFree|GpuTotal|GpuSwap|SwapFree):\s+(\d+) kB', row['meminfo']['text'], re.M)}
    metrics.append(values)
summary = {'samples': len(rows), 'gpu_work_submitted': False, 'apps_launched_or_changed': False,
           'raw_contains_private_context': True, 'metrics_kib': metrics,
           'cma_cause_established': False,
           'raw_sha256': {name: hashlib.sha256((a.output / name).read_bytes()).hexdigest() for name in ['samples.json', 'context.json']}}
(a.output / 'summary.json').write_text(json.dumps(summary, indent=2) + '\n')
print('MEMORY_CAPTURE_COMPLETE', len(rows), 'samples; raw device context stays local')
