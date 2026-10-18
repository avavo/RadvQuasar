"""Read-only snapshots of the running RE4/Winlator process."""
from quasar_lab_device import default_adb_target, required_device_serial
import argparse
import datetime
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--serial', default=default_adb_target(), required=not default_adb_target())
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()
adb = ['C:/Users/usuario/Downloads/platform-tools/adb.exe', '-s', a.serial]
package = 'com.winlator.vanilla'

def shell(command, timeout=25):
    try:
        return subprocess.run([*adb, 'shell', command], capture_output=True, timeout=timeout)
    except subprocess.TimeoutExpired as error:
        return subprocess.CompletedProcess(error.cmd, 124, error.stdout or b'',
                                           (error.stderr or b'') + b'\nCAPTURE_TIMEOUT\n')

serial = shell('getprop ro.serialno').stdout.decode().strip()
if serial != required_device_serial():
    raise RuntimeError('Unexpected device: ' + serial)
a.output.mkdir(parents=True, exist_ok=False)
report = {'time_utc': datetime.datetime.now(datetime.timezone.utc).isoformat(),
          'device_serial': serial, 'adb_target': a.serial,
          'read_only': True, 'game_closed': False, 'cache_cleared': False, 'files': {}}

def save(name, command, app=False):
    actual = 'run-as ' + package + ' sh -c ' + shlex.quote(command) if app else command
    result = shell(actual)
    data = result.stdout + result.stderr
    (a.output / name).write_bytes(data)
    report['files'][name] = {'exit': result.returncode,
        'sha256': hashlib.sha256(data).hexdigest(), 'bytes': len(data)}
    (a.output / 'capture.json').write_text(json.dumps(report, indent=2) + '\n')
    print('CAPTURED', name, result.returncode, len(data), flush=True)
    return result.stdout.decode(errors='replace')

processes = save('processes.txt', 'ps -A -o PID,PPID,NAME')
pids = [int(line.split()[0]) for line in processes.splitlines()
        if re.search(r'(?:^|[\\/])re4\.exe\s*$', line, re.I)]
report['game_pids'] = pids
save('device.txt', 'getprop ro.product.model; getprop ro.build.version.release; date -Iseconds; cat /proc/meminfo')
save('app-version.txt', 'dumpsys package com.winlator.vanilla | grep -E "versionName=|versionCode=|userId="')
save('activity.txt', 'dumpsys activity activities | grep -E "mResumedActivity|topResumedActivity|com.winlator.vanilla"')
save('thermal-faults.txt', 'dumpsys battery | head -45; cat /sys/kernel/gpu/gpu_tmu; cat /sys/kernel/gpu/gpu_info')
save('gpu-memory.txt', 'cat /sys/kernel/gpu/mem_info')
save('android-crash.txt', 'logcat -d -b crash -v threadtime -t 1200')
save('android-relevant.txt', 'logcat -d -b main -b system -b events -v threadtime -t 9000 | grep -Ei "winlator|re4[.]exe|winevulkan|vkd3d|FEX|RADV|quasar|sgpu|lmkd|lowmemory|Fatal signal|am_kill|am_proc_died"')
save('app-layout.txt', 'ls -la files/imagefs/home/xuser-1; ls -la files/tmp; ls -la files/imagefs/tmp; ls -la shared_prefs', app=True)
save('container-current.json', 'cat files/imagefs/home/xuser-1/.container', app=True)
for pid in pids:
    base = '/proc/' + str(pid)
    save(str(pid) + '-status.txt', 'cat ' + base + '/status; cat ' + base + '/smaps_rollup; readlink ' + base + '/cwd; ls -l ' + base + '/fd/1 ' + base + '/fd/2', app=True)
    save(str(pid) + '-maps.txt', 'cat ' + base + '/maps', app=True)
    save(str(pid) + '-env-whitelist.txt', 'tr "\\000" "\\n" < ' + base + '/environ | grep -E "^(RADV_|WRAPPER_|DISABLE_BCN|ENABLE_BCN|FEX_|MESA_|VKD3D_|DXVK_|QUASAR_|WINEDEBUG=|WINEARCH=|WINEPREFIX=|LD_LIBRARY_PATH=)"', app=True)
    save(str(pid) + '-threads.txt', 'for thread in ' + base + '/task/*; do cat "$thread/stat"; cat "$thread/wchan"; echo; done', app=True)
    save(str(pid) + '-logcat.txt', 'logcat -d --pid=' + str(pid) + ' -v threadtime -t 3000')
(a.output / 'capture.json').write_text(json.dumps(report, indent=2) + '\n')
print('RE4_CAPTURE_COMPLETE', str(a.output), 'pids', pids, flush=True)
