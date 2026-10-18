"""Prepare a per-process RE4 diagnostic launch from its current environment."""
from quasar_lab_device import default_adb_target, required_device_serial
import argparse
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--pid', type=int, required=True)
p.add_argument('--attempt', required=True)
p.add_argument('--serial', default=default_adb_target(), required=not default_adb_target())
a = p.parse_args()
if not re.fullmatch(r'attempt\d{2}', a.attempt):
    raise RuntimeError('Invalid attempt name')
root = Path(__file__).resolve().parents[2]
out = root / 'artifacts/re4-startup-20261018' / a.attempt
out.mkdir(parents=True, exist_ok=False)
adb = ['C:/Users/usuario/Downloads/platform-tools/adb.exe', '-s', a.serial]
runas = ['run-as', 'com.winlator.vanilla']
device = subprocess.check_output([*adb, 'shell', 'getprop ro.serialno'], timeout=20).decode().strip()
if device != required_device_serial():
    raise RuntimeError('Unexpected device')
raw = subprocess.check_output([*adb, 'exec-out', *runas, 'cat', f'/proc/{a.pid}/environ'], timeout=20)
source = dict(item.split(b'=', 1) for item in raw.split(b'\0') if b'=' in item)
prefixes = ('FEX_', 'BOX64_', 'ADRENOTOOLS_', 'WRAPPER_', 'VK_', 'VKD3D_', 'DXVK_',
            'WINE', 'RADV_', 'QUASAR_', 'MESA_', 'XDG_', 'LC_', 'GALLIUM_', 'DRI_')
names = {'PATH', 'HOME', 'DISPLAY', 'TMPDIR', 'TMP', 'LD_LIBRARY_PATH', 'LD_PRELOAD',
         'PULSE_SERVER', 'ANDROID_SYSVSHM_SERVER', 'ANDROID_ROOT', 'ANDROID_DATA',
         'ANDROID_STORAGE', 'ANDROID_ASSETS', 'HODLL', 'LANG', 'FONTCONFIG_PATH'}
internal = {'WINESERVERSOCKET', 'WINELOADERNOEXEC', 'WINEPRELOADRESERVE'}
environment = {}
for raw_key, raw_value in source.items():
    key, value = raw_key.decode(), raw_value.decode()
    if key not in internal and (key in names or key.startswith(prefixes)):
        if not re.fullmatch(r'[A-Za-z_][A-Za-z0-9_]*', key):
            raise RuntimeError('Invalid environment key')
        environment[key] = value
base = '/data/user/0/com.winlator.vanilla/files'
remote_out = base + '/quasar-lab/re4-startup-20261018/' + a.attempt
game = '/storage/emulated/0/Games emuladores/pc/games pc/Resident-Evil-4-Remake-AnkerGames/RESIDENT EVIL 4'
command = 'F:\\Games emuladores\\pc\\games pc\\Resident-Evil-4-Remake-AnkerGames\\RESIDENT EVIL 4\\re4.exe'
environment.update(VKD3D_DEBUG='info', VKD3D_SHADER_DEBUG='warn',
    VKD3D_LOG_FILE='C:\\windows\\temp\\quasar-re4-' + a.attempt + '-vkd3d.log',
    DXVK_LOG_LEVEL='info', DXVK_LOG_PATH=remote_out,
    WINEDEBUG='-all,+err,+warn,+loaddll')
lines = ['#!/system/bin/sh', 'set -eu',
         'if ps -A -o NAME | grep -Ei "[\\\\/]re4[.]exe$" >/dev/null; then echo RE4_ALREADY_RUNNING; exit 2; fi',
         '[ ! -e ' + shlex.quote(remote_out) + ' ]', 'mkdir -p ' + shlex.quote(remote_out),
         'unset WINESERVERSOCKET WINELOADERNOEXEC WINEPRELOADRESERVE']
lines += ['export ' + key + '=' + shlex.quote(value) for key, value in sorted(environment.items())]
lines += ['cd ' + shlex.quote(game),
          'date -Iseconds > ' + shlex.quote(remote_out + '/started.txt'),
          'cat /sys/kernel/gpu/gpu_info > ' + shlex.quote(remote_out + '/faults-before.txt'),
          'nohup ' + shlex.quote(environment['WINELOADER']) + ' ' + shlex.quote(command) +
          ' > ' + shlex.quote(remote_out + '/console.log') + ' 2>&1 < /dev/null &',
          'echo $! > ' + shlex.quote(remote_out + '/launch.pid'),
          'echo RE4_DIAGNOSTIC_STARTED ' + shlex.quote(remote_out)]
script = ('\n'.join(lines) + '\n').encode()
path = out / 'launch.sh'
path.write_bytes(script)
(out / 'launch.json').write_text(json.dumps({
    'source_pid': a.pid, 'device_serial': device, 'remote_output': remote_out,
    'script_sha256': hashlib.sha256(script).hexdigest(), 'environment': environment,
    'persistent_config_changed': False, 'cache_cleared': False,
    'excluded_internal_environment': sorted(internal)}, indent=2) + '\n')
remote_script = '/data/local/tmp/quasar-re4-20261018-' + a.attempt + '.sh'
subprocess.run([*adb, 'push', str(path), remote_script], check=True, capture_output=True, timeout=20)
expected = hashlib.sha256(script).hexdigest()
actual = subprocess.check_output([*adb, 'shell', 'sha256sum ' + shlex.quote(remote_script)], timeout=20).decode().split()[0]
if actual != expected:
    raise RuntimeError('Transferred launch script differs')
print('RE4_LAUNCH_PREPARED', remote_script, remote_out)
