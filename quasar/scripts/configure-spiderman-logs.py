"""Back up the Miles Morales shortcut and add Wine, DXVK and vkd3d-proton logging to it."""
from quasar_lab_device import default_adb_target, required_device_serial
import argparse
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--run', required=True)
p.add_argument('--serial', default=default_adb_target(), required=not default_adb_target())
p.add_argument('--debug', choices=['warn', 'info', 'trace'], default='info')
p.add_argument('--winedebug', default='err+all,+seh,+loaddll')
p.add_argument('--env', action='append', default=[])
p.add_argument('--driver', help='graphicsDriverConfig version (installed adrenotools folder name)')
p.add_argument('--no-logs', action='store_true', help='keep the container logging settings (for normal play)')
p.add_argument('--launch', action='store_true')
a = p.parse_args()
if not re.fullmatch(r'run\d{2}', a.run):
    raise RuntimeError('Invalid run name')
root = Path(__file__).resolve().parents[2]
out = root / 'artifacts/spiderman-mm-adb-20261018' / a.run
out.mkdir(parents=True, exist_ok=False)
adb = ['C:/Users/usuario/Downloads/platform-tools/adb.exe', '-s', a.serial]
pkg = 'com.winlator.vanilla'
base = '/data/user/0/' + pkg + '/files'
target = base + '/imagefs/home/xuser-1/.wine/drive_c/users/xuser/Desktop/MilesMorales.desktop'

def shell(command):
    return subprocess.run([*adb, 'shell', command], capture_output=True, timeout=25)

def app_read(path):
    return subprocess.check_output([*adb, 'exec-out', 'run-as', pkg, 'cat', path], timeout=25)

if shell('getprop ro.serialno').stdout.decode().strip() != required_device_serial():
    raise RuntimeError('Unexpected device')
processes = shell('ps -A -o PID,PPID,NAME').stdout
(out / 'processes-before.txt').write_bytes(processes)
if b'MilesMorales.exe' in processes:
    raise RuntimeError('Miles Morales is running; close it before changing the shortcut')
before = app_read(target)
container_bytes = app_read(base + '/imagefs/home/xuser-1/.container')
container = json.loads(container_bytes)
(out / 'shortcut-before.desktop').write_bytes(before)
(out / 'container-before.json').write_bytes(container_bytes)
parts = before.decode().split('[Extra Data]', 1)
extra = {}
if len(parts) == 2:
    for line in parts[1].splitlines():
        if '=' in line:
            key, value = line.split('=', 1)
            extra[key] = value
env = {}
# Start from the container so settings from an earlier run (logs, traces) are not inherited.
for item in shlex.split(container['envVars'], posix=False):
    if '=' in item:
        key, value = item.split('=', 1)
        env[key] = value
# Winlator maps D: to /storage/emulated/0/Download.
windows_logdir = 'D:\\quasar-spiderman-mm-' + a.run
if not a.no_logs:
    env.update(WINEDEBUG=a.winedebug, VKD3D_DEBUG=a.debug, VKD3D_SHADER_DEBUG='none',
               VKD3D_LOG_FILE=windows_logdir + '\\vkd3d.log',
               DXVK_LOG_LEVEL='info', DXVK_LOG_PATH=windows_logdir)
for item in a.env:
    key, value = item.split('=', 1)
    if not re.fullmatch(r'[A-Za-z_][A-Za-z0-9_]*', key):
        raise RuntimeError('Invalid environment key')
    env[key] = value
extra['envVars'] = ' '.join(key + '=' + value for key, value in env.items())
if a.driver:
    if not re.fullmatch(r'[A-Za-z0-9._-]+', a.driver):
        raise RuntimeError('Invalid driver name')
    items = dict(item.split('=', 1) for item in extra['graphicsDriverConfig'].split(';') if '=' in item)
    items['version'] = a.driver
    extra['graphicsDriverConfig'] = ';'.join(k + '=' + v for k, v in items.items())
updated =(parts[0].rstrip() + '\n\n[Extra Data]\n' +
           '\n'.join(key + '=' + value for key, value in extra.items()) + '\n').encode()
(out / 'shortcut-installed.desktop').write_bytes(updated)
remote = '/data/local/tmp/quasar-spiderman-mm-' + a.run + '.desktop'
subprocess.run([*adb, 'push', str(out / 'shortcut-installed.desktop'), remote],
               check=True, capture_output=True, timeout=25)
backup = base + '/quasar-backups/spiderman-mm-20261018-' + a.run
command = 'set -eu; [ ! -e ' + shlex.quote(backup) + ' ]; mkdir -p ' + shlex.quote(backup)
command += '; cp ' + shlex.quote(target) + ' ' + shlex.quote(backup + '/before.desktop')
command += '; cat ' + shlex.quote(remote) + ' > ' + shlex.quote(target + '.quasar.tmp')
command += '; chmod 600 ' + shlex.quote(target + '.quasar.tmp')
command += '; mv ' + shlex.quote(target + '.quasar.tmp') + ' ' + shlex.quote(target)
result = shell('run-as ' + pkg + ' sh -c ' + shlex.quote(command))
if result.returncode or app_read(target) != updated:
    raise RuntimeError('Logging shortcut installation failed: ' + result.stderr.decode(errors='replace'))
logdir = '/sdcard/Download/quasar-spiderman-mm-' + a.run
if shell('mkdir -p ' + shlex.quote(logdir)).returncode:
    raise RuntimeError('Cannot create log directory')
state = shell('dumpsys battery | head -45; cat /sys/kernel/gpu/gpu_info')
(out / 'device-before.txt').write_bytes(state.stdout + state.stderr)
launch_exit = None
if a.launch:
    intent = ['am', 'start', '-n', pkg + '/com.winlator.cmod.XServerDisplayActivity',
              '--ei', 'container_id', '1', '--es', 'shortcut_path', target]
    result = shell(shlex.join(intent))
    (out / 'launch.txt').write_bytes(result.stdout + result.stderr)
    launch_exit = result.returncode
(out / 'change.json').write_text(json.dumps({
    'run': a.run, 'backup': backup, 'shortcut': target,
    'before_sha256': hashlib.sha256(before).hexdigest(),
    'installed_sha256': hashlib.sha256(updated).hexdigest(), 'extra': extra,
    'container_changed': False, 'log_directory': logdir, 'launch_exit': launch_exit}, indent=2) + '\n')
print('SPIDERMAN_LOGS_INSTALLED', a.run, 'log', logdir, 'launched', a.launch, flush=True)
