"""Run native regression controls in the isolated, debuggable Winlator lab."""
import hashlib
import json
from pathlib import Path
import shlex
import subprocess
import sys
from datetime import datetime, timezone

root = Path(__file__).resolve().parents[2]
lab = root / 'quasar/build-owned-residual-20261014'
probes = root / 'quasar/build-own-raster-20261014/parity-final-v2'
evidence = root / 'data/devices/SM-S926B/2026-10-14-owned-residual-controls'
evidence.mkdir(parents=True, exist_ok=True)
adb = str(Path.home() / 'Downloads/platform-tools/adb.exe')
app = 'com.winlator.vanilla'
folder = 'files/quasar-lab/own-residual-20261014'
absolute = '/data/user/0/' + app + '/' + folder
sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
build = json.loads((lab / 'driver-build.json').read_text(encoding='utf-8'))
if sha(lab / 'vulkan.quasar.so') != build['driver_sha256']:
    raise ValueError('Driver changed')
manifest = json.loads((probes / 'parity-probes-build.json').read_text(encoding='utf-8'))
for item in manifest['inputs']:
    if sha(Path(item['path'])) != item['sha256']:
        raise ValueError('Probe input changed: ' + item['path'])
for item in manifest['outputs']:
    if sha(probes / item['name']) != item['sha256']:
        raise ValueError('Probe changed')
devices = subprocess.check_output([adb, 'devices'], text=True)
serials = [line.split()[0] for line in devices.splitlines()[1:] if line.endswith('\tdevice')]
serials = [serial for serial in serials if subprocess.check_output(
    [adb, '-s', serial, 'shell', 'getprop', 'ro.product.model'], text=True).strip() == 'SM-S926B']
if len(serials) != 1:
    raise SystemExit('ADB unavailable; runtime remains pending')
serial = serials[0]

def call(*arguments):
    return subprocess.run([adb, '-s', serial, *arguments], capture_output=True, timeout=55)

def checked(*arguments):
    result = call(*arguments)
    if result.returncode:
        raise RuntimeError((result.stdout + result.stderr).decode(errors='replace'))
    return result.stdout

def shell(command):
    return checked('shell', 'run-as ' + app + ' sh -c ' + shlex.quote(command))

if sys.argv[1] == 'stage':
    for item in manifest['outputs']:
        path = probes / item['name']
        checked('push', str(path), '/data/local/tmp/' + path.name)
        shell('cp /data/local/tmp/' + path.name + ' ' + folder + '/' + path.name +
              ' && chmod 700 ' + folder + '/' + path.name)
        if shell('sha256sum ' + folder + '/' + path.name).decode().split()[0] != sha(path):
            raise ValueError('Staged probe changed')
    print('controls_stage=PASS')
    raise SystemExit(0)

if (evidence / 'STOP_GPU_FAULT.json').exists():
    raise SystemExit('GPU fault counter changed previously')
if shell('sha256sum ' + folder + '/vulkan.quasar.so').decode().split()[0] != build['driver_sha256']:
    raise ValueError('Staged driver differs')
apk = checked('shell', 'pm path ' + app).decode().splitlines()[0].removeprefix('package:')
native = 'adrenotools:' + absolute + '/vulkan.quasar.so'
cases = [
    ('audit', 'vk-parity-probe', [native, 'audit'], {}),
    ('queues', 'vk-parity-probe', [native, 'queues'], {}),
    ('matrix32', 'vk-parity-probe', [native, 'matrix', absolute + '/parity-cooperative-matrix.comp.spv'], {}),
    ('matrix64', 'vk-parity-probe', [native, 'matrix', absolute + '/parity-cooperative-matrix64.comp.spv'], {}),
    ('gpa', 'vk-parity-probe', [native, 'gpa'], {}),
    ('unified', 'vk-unified-layouts-probe', [absolute + '/vulkan.quasar.so', absolute], {}),
    ('native-release', 'vk-android-release-probe', [absolute + '/vulkan.quasar.so', absolute], {}),
    ('alias-heap-audit', 'vk-parity-probe', [native, 'audit'], {'RADV_XCLIPSE_PAL_HEAPS': '1'}),
    ('alias-heap-queues', 'vk-parity-probe', [native, 'alias-queues'], {'RADV_XCLIPSE_PAL_HEAPS': '1'}),
]
cases += [('present-' + mode, 'vk-present-parity-probe',
           [absolute + '/vulkan.quasar.so', absolute, mode], {})
          for mode in ['wait1', 'wait2', 'compression', 'maintenance', 'latest', 'timing']]
for tag, probe, arguments, extra in cases:
    record_path = evidence / (tag + '.json')
    if record_path.exists():
        previous = json.loads(record_path.read_text(encoding='utf-8'))
        if previous['driver_sha256'] == build['driver_sha256'] and previous['exit_code'] == 0:
            continue
        raise ValueError('Use a fresh evidence directory')
    environment = {
        'LD_LIBRARY_PATH': '/data/user/0/' + app + '/files/imagefs/usr/lib:/system/lib64',
        'LD_PRELOAD': '/system/lib64/libcrypto.so',
        'ADRENOTOOLS_HOOKS_PATH': apk.rsplit('/', 1)[0] + '/lib/arm64',
        'RADV_XCLIPSE_ADPF': '0', 'QUASAR_LOG': '0', **extra,
    }
    command = ['./' + probe, *arguments]
    run = 'cd ' + folder + ' && export ' + shlex.join(key + '=' + value for key, value in environment.items())
    run += '; exec timeout -s KILL 45 ' + shlex.join(command)
    before = checked('shell', 'cat /sys/kernel/gpu/gpu_info')
    result = call('shell', 'run-as ' + app + ' sh -c ' + shlex.quote(run))
    after = checked('shell', 'cat /sys/kernel/gpu/gpu_info')
    log = result.stdout + result.stderr
    (evidence / (tag + '.log')).write_bytes(log)
    record = {
        'utc': datetime.now(timezone.utc).isoformat(), 'device': 'SM-S926B',
        'exit_code': result.returncode, **build, 'probe_sha256': sha(probes / probe),
        'command': command, 'environment': environment,
        'counters_before': before.decode(), 'counters_after': after.decode(),
        'counters_stable': before == after,
    }
    record_path.write_text(json.dumps(record, indent=2) + '\n', encoding='utf-8')
    print(tag + ' exit=' + str(result.returncode), flush=True)
    if before != after:
        (evidence / 'STOP_GPU_FAULT.json').write_text(json.dumps(record, indent=2), encoding='utf-8')
        raise SystemExit('GPU fault counter changed')
    if result.returncode:
        print(log.decode(errors='replace'))
        raise SystemExit(result.returncode)
