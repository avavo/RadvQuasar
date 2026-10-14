"""Stage and exercise a candidate without replacing the selected Android driver."""
import os
import argparse
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess
from datetime import datetime, timezone

ROOT = Path(__file__).resolve().parents[2]
ADB = 'C:/Users/usuario/Downloads/platform-tools/adb.exe'
SERIAL = os.environ['QUASAR_ADB_SERIAL']
APP = 'com.winlator.vanilla'
LAB = 'files/quasar-lab/compat6-20261013'
ABS_LAB = '/data/user/0/' + APP + '/' + LAB
OUT = ROOT / 'data/devices/SM-S926B/2026-10-13-compat6-device'
BUILD = ROOT / 'quasar/build-compat6-20261013'
PACKAGE = ROOT / 'packages/quasar940-adrenotools/quasar4-compat6-20261013'
OUT.mkdir(parents=True, exist_ok=True)


def adb(*args, timeout=35):
    return subprocess.run([ADB, '-s', SERIAL, *args], capture_output=True, timeout=timeout)


def checked(*args):
    result = adb(*args)
    if result.returncode:
        raise RuntimeError((result.stdout + result.stderr).decode(errors='replace'))
    return result.stdout


def app_shell(command, timeout=35):
    return adb('shell', 'run-as ' + APP + ' sh -c ' + shlex.quote(command), timeout=timeout)


def counters():
    return checked('shell', 'cat /sys/kernel/gpu/gpu_info').strip()


def device_context():
    result={}
    for name in ('gpu_clock','gpu_tmu'):
        r=adb('shell','cat','/sys/kernel/gpu/'+name)
        result[name]=r.stdout.decode(errors='replace').strip() if not r.returncode else None
    return result


def idle_check():
    names = checked('shell', 'ps -A -o NAME').decode(errors='replace').splitlines()
    active = [n for n in names if re.search(r'wineserver|GhostOfTsushima\.exe|RE2\.exe|RDR2\.exe|Cuphead\.exe|com\.faux\.vktest:run', n, re.I)]
    if active:
        raise SystemExit('GPU workload already active: ' + ', '.join(active))


p = argparse.ArgumentParser()
p.add_argument('--stage', action='store_true')
p.add_argument('--tag')
p.add_argument('--system', action='store_true')
p.add_argument('--driver-name', default='vulkan.quasar.so')
p.add_argument('--lab-name',default='compat6-20261013')
p.add_argument('--env',action='append',default=[])
p.add_argument('--output',type=Path)
p.add_argument('--seconds', type=int, default=25)
p.add_argument('probe', nargs='?')
p.add_argument('args', nargs='*')
a = p.parse_args()
if not re.fullmatch(r'[a-z0-9-]+',a.lab_name):raise SystemExit('Invalid lab directory name')
LAB='files/quasar-lab/'+a.lab_name
ABS_LAB='/data/user/0/'+APP+'/'+LAB
extra_env={}
for item in a.env:
    key,sep,value=item.partition('=')
    if not sep or not re.fullmatch(r'(?:RADV|MESA|QUASAR)_[A-Z0-9_]+',key):
        raise SystemExit('Invalid diagnostic environment name')
    extra_env[key]=value
if a.output:
    OUT=a.output
    OUT.mkdir(parents=True,exist_ok=True)
idle_check()
if a.stage:
    manifest = json.loads((BUILD / 'prepared-probes.json').read_text())
    files = {BUILD / name: digest for name, digest in manifest['artifacts_sha256'].items()}
    files[PACKAGE / 'vulkan.quasar.so'] = hashlib.sha256((PACKAGE / 'vulkan.quasar.so').read_bytes()).hexdigest()
    for path, digest in files.items():
        if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
            raise SystemExit('Local artifact changed: ' + str(path))
    stage = app_shell('mkdir -p ' + LAB + ' && cp files/quasar-lab/gpu-throughput-20261012/*.spv ' + LAB + '/')
    if stage.returncode:
        raise SystemExit(stage.stderr.decode(errors='replace'))
    checked('shell', 'mkdir -p /data/local/tmp/quasar-compat6')
    for path, digest in files.items():
        tmp = '/data/local/tmp/quasar-compat6/' + path.name
        checked('push', str(path), tmp)
        result = app_shell('cp ' + shlex.quote(tmp) + ' ' + LAB + '/ && chmod 700 ' + LAB + '/' + shlex.quote(path.name) + ' && sha256sum ' + LAB + '/' + shlex.quote(path.name))
        if result.returncode or result.stdout.decode().split()[0] != digest:
            raise SystemExit('Device artifact mismatch: ' + path.name)
    (OUT / 'staged.json').write_text(json.dumps({'utc': datetime.now(timezone.utc).isoformat(), 'artifacts_sha256': {path.name: digest for path, digest in files.items()}, 'baseline_counters': counters().decode()}, indent=2) + '\n')
    print('stage=PASS driver_sha256=' + files[PACKAGE / 'vulkan.quasar.so'], flush=True)
if not a.probe:
    raise SystemExit(0)
if not re.fullmatch(r'[a-z0-9-]+', a.probe):
    raise SystemExit('Invalid probe name')
if not 1 <= a.seconds <= 45:
    raise SystemExit('Timeout must be 1..45 seconds')
if (OUT / 'STOP_GPU_FAULT.json').exists():
    raise SystemExit('A previous probe changed GPU counters. Inspect STOP_GPU_FAULT.json before resuming.')
tag = a.tag or a.probe + ('-stock' if a.system else '-candidate') + ''.join('-' + x.replace('/', '_') for x in a.args)
if not re.fullmatch(r'[A-Za-z0-9_.-]+', tag):
    raise SystemExit('Invalid result tag')
if not re.fullmatch(r'[A-Za-z0-9_.-]+', a.driver_name):
    raise SystemExit('Invalid driver filename')
driver = 'loader:/system/lib64/libvulkan.so' if a.system else ABS_LAB + '/' + a.driver_name
command = ['./' + a.probe, driver]
if a.probe != 'cache-identity-probe':
    command.append('.')
command.extend(a.args)
env = 'export LD_LIBRARY_PATH=/data/user/0/com.winlator.vanilla/files/imagefs/usr/lib:/system/lib64 LD_PRELOAD=/system/lib64/libcrypto.so RADV_XCLIPSE_ADPF=0 RADV_QUASAR_DIAG=0 RADV_QUASAR_QUERY_DIAG=0; '
if extra_env:env+='export '+shlex.join(key+'='+value for key,value in extra_env.items())+'; '
before = counters()
context_before=device_context()
r = app_shell('cd ' + LAB + ' && ' + env + 'timeout -s KILL ' + str(a.seconds) + ' ' + shlex.join(command), timeout=a.seconds + 10)
after = counters()
context_after=device_context()
log = r.stdout + r.stderr
(OUT / (tag + '.log')).write_bytes(log)
record = {'utc': datetime.now(timezone.utc).isoformat(), 'command': command, 'diagnostic_environment':extra_env,
          'device_context_before':context_before,'device_context_after':context_after,
          'exit_code': r.returncode, 'counters_before': before.decode(), 'counters_after': after.decode(), 'counters_stable': before == after, 'driver_sha256': None if a.system else checked('shell', 'run-as ' + APP + ' sha256sum ' + ABS_LAB + '/' + a.driver_name).decode().split()[0]}
(OUT / (tag + '.json')).write_text(json.dumps(record, indent=2) + '\n')
print(log.decode(errors='replace'), end='')
print('exit=' + str(r.returncode) + ' counters_stable=' + str(before == after), flush=True)
if before != after:
    (OUT / 'STOP_GPU_FAULT.json').write_text(json.dumps(record, indent=2) + '\n')
    raise SystemExit('STOP: GPU fault counters changed')
raise SystemExit(r.returncode)
