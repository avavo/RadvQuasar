"""Back up the RE4 shortcut, change named options, and launch through Winlator."""
from quasar_lab_device import default_adb_target, required_device_serial
import argparse
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--attempt', required=True)
p.add_argument('--serial', default=default_adb_target(), required=not default_adb_target())
p.add_argument('--debug', choices=['none', 'info', 'trace'], default='info')
p.add_argument('--shader-debug', choices=['none', 'err', 'warn'], default='none')
p.add_argument('--vkd3d-version')
p.add_argument('--driver')
p.add_argument('--graphics-option', action='append', default=[])
p.add_argument('--env', action='append', default=[])
p.add_argument('--exec-path', help='Android path of re4.exe to launch (e.g. the local mirror)')
a = p.parse_args()
if not re.fullmatch(r'attempt\d{2}', a.attempt):
    raise RuntimeError('Invalid attempt name')
root = Path(__file__).resolve().parents[2]
out = root / 'artifacts/re4-startup-20261018' / a.attempt
out.mkdir(parents=True, exist_ok=False)
adb = ['C:/Users/usuario/Downloads/platform-tools/adb.exe', '-s', a.serial]
pkg = 'com.winlator.vanilla'
base = '/data/user/0/' + pkg + '/files'
target = base + '/imagefs/home/xuser-1/.wine/drive_c/users/xuser/Desktop/RESIDENT EVIL 4.desktop'

def shell(command):
    return subprocess.run([*adb, 'shell', command], capture_output=True, timeout=25)

def app_read(path):
    return subprocess.check_output([*adb, 'exec-out', 'run-as', pkg, 'cat', path], timeout=25)

if shell('getprop ro.serialno').stdout.decode().strip() != required_device_serial():
    raise RuntimeError('Unexpected device')
processes = shell('ps -A -o PID,PPID,NAME').stdout
(out / 'processes-before.txt').write_bytes(processes)
for line in processes.decode(errors='replace').splitlines():
    if '.exe' not in line.lower():
        continue
    process_name = line.split(None, 2)[-1]
    executable = re.split(r'[\\/]', process_name)[-1].lower()
    if executable not in {'re4.exe', 'winedevice.exe', 'services.exe', 'explorer.exe',
                           'rpcss.exe', 'plugplay.exe', 'conhost.exe', 'start.exe', 'winhandler.exe'}:
        raise RuntimeError('Another Windows application is active: ' + executable)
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
for item in shlex.split(extra.get('envVars', container['envVars']), posix=False):
    if '=' in item:
        key, value = item.split('=', 1)
        env[key] = value
windows_logdir = 'D:\\quasar-re4-' + a.attempt
env.update(VKD3D_DEBUG=a.debug, VKD3D_SHADER_DEBUG=a.shader_debug,
           VKD3D_LOG_FILE=windows_logdir + '\\vkd3d.log',
           DXVK_LOG_LEVEL='info', DXVK_LOG_PATH=windows_logdir)
for item in a.env:
    key, value = item.split('=', 1)
    if not re.fullmatch(r'[A-Za-z_][A-Za-z0-9_]*', key):
        raise RuntimeError('Invalid environment key')
    env[key] = value
extra['envVars'] = ' '.join(key + '=' + value for key, value in env.items())

def replace_option(text, key, value, separator):
    items = dict(item.split('=', 1) for item in text.split(separator) if '=' in item)
    items[key] = value
    return separator.join(k + '=' + v for k, v in items.items())

if a.vkd3d_version:
    extra['dxwrapperConfig'] = replace_option(extra.get('dxwrapperConfig', container['dxwrapperConfig']),
                                              'vkd3dVersion', a.vkd3d_version, ',')
if a.driver:
    extra['graphicsDriverConfig'] = replace_option(extra.get('graphicsDriverConfig', container['graphicsDriverConfig']),
                                                 'version', a.driver, ';')
for item in a.graphics_option:
    key, value = item.split('=', 1)
    if not re.fullmatch(r'[A-Za-z][A-Za-z0-9]*', key) or ';' in value:
        raise RuntimeError('Invalid graphics option')
    extra['graphicsDriverConfig'] = replace_option(extra.get('graphicsDriverConfig', container['graphicsDriverConfig']),
                                                  key, value, ';')
if a.exec_path:
    if not a.exec_path.startswith('/') or '"' in a.exec_path or not a.exec_path.lower().endswith('re4.exe'):
        raise RuntimeError('Invalid exec path')
    head, count = re.subn(r'(\bwine )"[^"]*"', lambda m: m.group(1) + '"' + a.exec_path + '"', parts[0], count=1)
    if count != 1:
        raise RuntimeError('Exec line not found in shortcut')
    parts[0] = head
updated = (parts[0].rstrip() + '\n\n[Extra Data]\n' +
           '\n'.join(key + '=' + value for key, value in extra.items()) + '\n').encode()
(out / 'shortcut-installed.desktop').write_bytes(updated)
remote = '/data/local/tmp/quasar-re4-' + a.attempt + '.desktop'
subprocess.run([*adb, 'push', str(out / 'shortcut-installed.desktop'), remote],
               check=True, capture_output=True, timeout=25)
backup = base + '/quasar-backups/re4-startup-20261018-' + a.attempt
command = 'set -eu; [ ! -e ' + shlex.quote(backup) + ' ]; mkdir -p ' + shlex.quote(backup)
command += '; cp ' + shlex.quote(target) + ' ' + shlex.quote(backup + '/before.desktop')
command += '; cat ' + shlex.quote(remote) + ' > ' + shlex.quote(target + '.quasar.tmp')
command += '; chmod 600 ' + shlex.quote(target + '.quasar.tmp')
command += '; mv ' + shlex.quote(target + '.quasar.tmp') + ' ' + shlex.quote(target)
result = shell('run-as ' + pkg + ' sh -c ' + shlex.quote(command))
if result.returncode or app_read(target) != updated:
    raise RuntimeError('Diagnostic shortcut installation failed')
logdir = '/sdcard/Download/quasar-re4-' + a.attempt
result = shell('mkdir -p ' + shlex.quote(logdir))
if result.returncode:
    raise RuntimeError('Cannot create log directory')
state = shell('dumpsys battery | head -45; cat /sys/kernel/gpu/gpu_info')
(out / 'device-before.txt').write_bytes(state.stdout + state.stderr)
result = shell('am force-stop ' + pkg)
if result.returncode:
    raise RuntimeError('Cannot stop the failed RE4 container')
intent = ['am', 'start', '-n', pkg + '/com.winlator.cmod.XServerDisplayActivity',
          '--ei', 'container_id', '1', '--es', 'shortcut_path', target]
result = shell(shlex.join(intent))
(out / 'launch.txt').write_bytes(result.stdout + result.stderr)
(out / 'change.json').write_text(json.dumps({
    'attempt': a.attempt, 'backup': backup, 'shortcut': target,
    'before_sha256': hashlib.sha256(before).hexdigest(),
    'installed_sha256': hashlib.sha256(updated).hexdigest(), 'extra': extra,
    'container_changed': False, 'cache_cleared': False,
    'vkd3d_override': a.vkd3d_version, 'driver_override': a.driver, 'exec_path': a.exec_path,
    'log_directory': logdir, 'launch_exit': result.returncode}, indent=2) + '\n')
if result.returncode:
    raise RuntimeError('Activity launch failed')
print('RE4_ATTEMPT_STARTED', a.attempt, 'driver', a.driver, 'vkd3d', a.vkd3d_version,
      'log', logdir, flush=True)
