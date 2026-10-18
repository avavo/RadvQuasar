"""Back up and install the hash-locked experimental self-context Wine candidate."""
from quasar_lab_device import required_device_serial
import argparse
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess
import time

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--serial', required=True)
p.add_argument('--label', default='install')
a = p.parse_args()
if not re.fullmatch(r'install(?:-retry[1-9][0-9]*)?', a.label):
    raise ValueError('Invalid install label')
root = Path(__file__).resolve().parents[2]
adb = ['C:/Users/usuario/Downloads/platform-tools/adb.exe', '-s', a.serial]
pkg = 'com.winlator.vanilla'
expected = '0ce40b5d5077d588a50b371291d0821815e34117da8080e3955f595185d2a6e6'
candidate_sha = '8a49f07b92d2d45524bcb2cabd3ca0bb0a280caf69b31486bd8aef5af34ce389'
candidate = root / 'quasar/build-re4-startup-20261018/ntdll.self-context.so'
out = root / 'artifacts/re4-startup-20261018/wine-self-context' / a.label
target = '/data/user/0/' + pkg + '/files/contents/Wine/10-arm64ec-0/lib/wine/aarch64-unix/ntdll.so'
backup = '/data/user/0/' + pkg + '/files/quasar-backups/re4-wine-self-context-20261018'


def shell(cmd):
    return subprocess.check_output([*adb, 'shell', cmd], timeout=30)


def app(cmd):
    return shell('run-as ' + pkg + ' sh -c ' + shlex.quote(cmd))


if shell('getprop ro.serialno').decode().strip() != required_device_serial():
    raise RuntimeError('Unexpected device')
if hashlib.sha256(candidate.read_bytes()).hexdigest() != candidate_sha:
    raise RuntimeError('Unexpected local candidate')
processes = shell('ps -A -o PID,NAME')
allowed = {'re4.exe', 'winedevice.exe', 'services.exe', 'explorer.exe', 'rpcss.exe',
           'plugplay.exe', 'conhost.exe', 'start.exe', 'winhandler.exe'}
for line in processes.decode(errors='replace').splitlines():
    if '.exe' in line.lower():
        executable = re.split(r'[\\/]', line.split(None, 1)[-1])[-1].lower()
        if executable not in allowed:
            raise RuntimeError('Another Windows application is active: ' + executable)
if app('sha256sum ' + shlex.quote(target)).decode().split()[0] != expected:
    raise RuntimeError('Installed Wine differs from the reviewed input')
mode = app('stat -c %a ' + shlex.quote(target)).decode().strip()
if not re.fullmatch(r'[0-7]{3,4}', mode):
    raise RuntimeError('Unexpected permissions')
out.mkdir(parents=True, exist_ok=False)
before = subprocess.check_output([*adb, 'exec-out', 'run-as', pkg, 'cat', target], timeout=30)
if hashlib.sha256(before).hexdigest() != expected:
    raise RuntimeError('Wine changed during preflight')
(out / 'ntdll.before.so').write_bytes(before)
(out / 'processes-before.txt').write_bytes(processes)
shell('am force-stop ' + pkg)
for _ in range(20):
    if not any(b'.exe' in x.lower() for x in shell('ps -A -o PID,NAME').splitlines()):
        break
    time.sleep(0.25)
else:
    raise RuntimeError('A Windows process remains active')
if app('sha256sum ' + shlex.quote(target)).decode().split()[0] != expected:
    raise RuntimeError('Wine changed after stopping Winlator')
remote = '/data/local/tmp/quasar-ntdll-self-context.so'
subprocess.run([*adb, 'push', str(candidate), remote], check=True, capture_output=True, timeout=30)
restore = '#!/system/bin/sh\nset -eu\n'
restore += 'actual=$(sha256sum ' + shlex.quote(target) + '); [ "${actual%% *}" = ' + candidate_sha + ' ]\n'
restore += 'cp ' + shlex.quote(backup + '/ntdll.so') + ' ' + shlex.quote(target + '.restore') + '\n'
restore += 'chmod ' + mode + ' ' + shlex.quote(target + '.restore') + '\n'
restore += 'mv ' + shlex.quote(target + '.restore') + ' ' + shlex.quote(target) + '\n'
(out / 'restaurar.sh').write_text(restore)
subprocess.run([*adb, 'push', str(out / 'restaurar.sh'), remote + '.restore.sh'],
               check=True, capture_output=True, timeout=30)
cmd = 'set -eu; [ ! -e ' + shlex.quote(backup) + ' ]; mkdir -p ' + shlex.quote(backup)
cmd += '; cp -p ' + shlex.quote(target) + ' ' + shlex.quote(backup + '/ntdll.so')
cmd += '; cp ' + shlex.quote(remote + '.restore.sh') + ' ' + shlex.quote(backup + '/restaurar.sh')
cmd += '; cp ' + shlex.quote(remote) + ' ' + shlex.quote(target + '.quasar.tmp')
cmd += '; chmod ' + mode + ' ' + shlex.quote(target + '.quasar.tmp')
cmd += '; actual=$(sha256sum ' + shlex.quote(target + '.quasar.tmp') + ')'
cmd += '; [ "${actual%% *}" = ' + candidate_sha + ' ]'
cmd += '; mv ' + shlex.quote(target + '.quasar.tmp') + ' ' + shlex.quote(target)
app(cmd)
if app('sha256sum ' + shlex.quote(target)).decode().split()[0] != candidate_sha:
    raise RuntimeError('Installed hash mismatch')
(out / 'manifest.json').write_text(json.dumps({'target': target, 'backup': backup,
    'original_sha256': expected, 'candidate_sha256': candidate_sha,
    'driver_changed': False, 'wrapper_changed': False, 'wine_server_changed': False,
    'suspend_poll_changed': False, 'game_test_pending': True}, indent=2) + '\n')
print('WINE_SELF_CONTEXT_INSTALLED', candidate_sha, 'backup', backup)
