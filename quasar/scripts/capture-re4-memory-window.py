"""Record RE4 memory, swap, GPU allocations and temperatures without stopping tests."""
from quasar_lab_device import required_device_serial
import argparse
import datetime
import json
from pathlib import Path
import re
import shlex
import subprocess
import time

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--serial', required=True)
p.add_argument('--seconds', type=float, default=120)
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()
adb = ['C:/Users/usuario/Downloads/platform-tools/adb.exe', '-s', a.serial]
pkg = 'com.winlator.vanilla'


def sh(cmd):
    r = subprocess.run([*adb, 'shell', cmd], capture_output=True, timeout=15)
    return r.stdout.decode(errors='replace')


if sh('getprop ro.serialno').strip() != required_device_serial():
    raise RuntimeError('Unexpected device')
a.output.parent.mkdir(parents=True, exist_ok=True)
start = time.monotonic()
last_pid = None
with a.output.open('x', encoding='utf-8') as log:
    while time.monotonic() - start < a.seconds:
        sample = {'seconds': round(time.monotonic() - start, 3),
                  'utc': datetime.datetime.now(datetime.timezone.utc).isoformat()}
        ps = sh('ps -A -o PID,NAME')
        game = [int(x.split()[0]) for x in ps.splitlines() if re.search(r'(?:^|[\\/])re4\.exe\s*$', x, re.I)]
        sample['pids'] = game
        sample['memory'] = sh('cat /proc/meminfo')
        sample['gpu'] = sh('cat /sys/kernel/gpu/mem_info; cat /sys/kernel/gpu/gpu_clock; '
                           'cat /sys/kernel/gpu/gpu_busy; cat /sys/kernel/gpu/gpu_tmu; '
                           'cat /sys/kernel/gpu/gpu_info')
        if game:
            cmd = 'cat /proc/' + str(game[-1]) + '/status; cat /proc/' + str(game[-1]) + '/smaps_rollup'
            sample['process'] = sh('run-as ' + pkg + ' sh -c ' + shlex.quote(cmd))
        if sample['seconds'] < 1 or game != last_pid:
            sample['battery'] = sh('dumpsys battery')
            sample['exit_info'] = sh('dumpsys activity exit-info ' + pkg)
            print('MEMORY_CAPTURE', round(sample['seconds']), 'pids', game, flush=True)
        last_pid = game
        log.write(json.dumps(sample) + '\n')
        log.flush()
        time.sleep(1)
print('MEMORY_CAPTURE_DONE', a.output, flush=True)
