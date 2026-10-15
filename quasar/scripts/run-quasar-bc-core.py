"""Run the decoder isolation probe in the existing private Android lab."""
import argparse
from datetime import datetime, timezone
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('build', type=Path)
p.add_argument('evidence', type=Path)
p.add_argument('tag')
p.add_argument('--driver', type=Path, required=True)
p.add_argument('--serial', required=True)
p.add_argument('--adb', type=Path, default=Path.home() / 'Downloads/platform-tools/adb.exe')
a = p.parse_args()
if not re.fullmatch(r'[a-zA-Z0-9_-]+', a.tag):
    raise ValueError('Invalid test tag')
a.evidence.mkdir(parents=True, exist_ok=True)
if (a.evidence / (a.tag + '.json')).exists():
    raise ValueError('Use a fresh test tag')
app = 'com.winlator.vanilla'
base = 'files/quasar-lab/own-raster-20261014'
absolute = '/data/user/0/' + app + '/' + base
prefix = [str(a.adb), '-s', a.serial]
sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()

def checked(*args):
    return subprocess.check_output(prefix + list(args), stderr=subprocess.STDOUT, timeout=30)

actual = checked('shell', 'run-as', app, 'sha256sum', base + '/vulkan.quasar.so').decode().split()[0]
if actual != sha(a.driver):
    raise ValueError('Staged driver differs')
for name in ['vk-bc-core-probe', 'quasar-bc-core.comp.spv']:
    checked('push', str(a.build / name), '/data/local/tmp/' + name)
    checked('shell', 'run-as', app, 'cp', '/data/local/tmp/' + name, base + '/' + name)
    checked('shell', 'run-as', app, 'chmod', '700', base + '/' + name)
checked('shell', 'run-as', app, 'mkdir', '-p', base + '/' + a.tag)
environment = {'LD_LIBRARY_PATH': '/data/user/0/' + app + '/files/imagefs/usr/lib:/system/lib64',
               'LD_PRELOAD': '/system/lib64/libcrypto.so', 'RADV_XCLIPSE_ADPF': '0', 'QUASAR_LOG': '0'}
command = ['./vk-bc-core-probe', absolute + '/vulkan.quasar.so', '.', a.tag]
shell = 'cd ' + base + ' && export ' + shlex.join(k + '=' + v for k, v in environment.items())
shell += '; exec timeout -s KILL 45 ' + shlex.join(command)
before = checked('shell', 'cat', '/sys/kernel/gpu/gpu_info')
r = subprocess.run(prefix + ['shell', 'run-as ' + app + ' sh -c ' + shlex.quote(shell)], capture_output=True, timeout=55)
after = checked('shell', 'cat', '/sys/kernel/gpu/gpu_info')
(a.evidence / (a.tag + '.log')).write_bytes(r.stdout + r.stderr)
record = {'utc': datetime.now(timezone.utc).isoformat(), 'exit_code': r.returncode,
          'driver_sha256': sha(a.driver), 'probe_sha256': sha(a.build / 'vk-bc-core-probe'),
          'shader_sha256': sha(a.build / 'quasar-bc-core.comp.spv'), 'counters_before': before.decode(),
          'counters_after': after.decode(), 'counters_stable': before == after,
          'command': command, 'environment': environment, 'readbacks': {}}
for codec in range(4, 7):
    for kind, size in [('input', 16384), ('output', 262144)]:
        name = f'core-{codec}-{kind}.bin'
        present = subprocess.run(prefix + ['shell', 'run-as', app, 'test', '-f', base + '/' + a.tag + '/' + name], capture_output=True)
        if present.returncode:
            continue
        data = checked('exec-out', 'run-as', app, 'cat', base + '/' + a.tag + '/' + name)
        if len(data) != size:
            raise ValueError('Incomplete readback: ' + name)
        destination = a.evidence / (a.tag + '-' + name)
        destination.write_bytes(data)
        record['readbacks'][destination.name] = hashlib.sha256(data).hexdigest()
(a.evidence / (a.tag + '.json')).write_text(json.dumps(record, indent=2) + '\n')
print((r.stdout + r.stderr).decode(errors='replace')[-6000:])
print('counters_stable=' + str(before == after))
raise SystemExit(r.returncode if before == after else 1)
