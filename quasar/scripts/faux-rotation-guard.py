"""Keep Android orientation stable during a manually started benchmark."""
import argparse
import datetime
import json
import os
from pathlib import Path
import re
import subprocess


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('action', choices=['apply', 'restore', 'status'])
    p.add_argument('--state', type=Path, required=True)
    p.add_argument('--adb', default='C:/Users/usuario/Downloads/platform-tools/adb.exe')
    p.add_argument('--serial', default=os.environ.get('QUASAR_ADB_SERIAL'))
    a = p.parse_args()
    if not a.serial:
        listing = subprocess.check_output([a.adb, 'devices'], text=True)
        devices = [row.split()[0] for row in listing.splitlines()[1:]
                   if len(row.split()) >= 2 and row.split()[1] == 'device']
        if len(devices) != 1:
            raise SystemExit('Select exactly one connected device with --serial')
        a.serial = devices[0]
    adb = [a.adb, '-s', a.serial]

    def shell(*args, allow_empty=False):
        r = subprocess.run(adb + ['shell', *args], capture_output=True, text=True, timeout=20)
        if r.returncode and not (allow_empty and r.returncode == 1 and not r.stdout.strip()):
            raise RuntimeError(r.stderr.strip() or r.stdout.strip() or 'ADB command failed')
        return r.stdout.strip()

    def current():
        return {'user_rotation': shell('wm', 'user-rotation'),
                'fixed_to_user_rotation': shell('wm', 'fixed-to-user-rotation'),
                'accelerometer_rotation': shell('settings', 'get', 'system', 'accelerometer_rotation'),
                'rotation_setting': shell('settings', 'get', 'system', 'user_rotation')}

    def save(state):
        a.state.parent.mkdir(parents=True, exist_ok=True)
        a.state.write_bytes((json.dumps(state, indent=2) + '\n').encode())

    def restore(state):
        before = state['before']
        shell('wm', 'fixed-to-user-rotation', before['fixed_to_user_rotation'])
        mode = before['user_rotation'].split()
        shell('wm', 'user-rotation', *mode)
        for key, field in [('accelerometer_rotation', 'accelerometer_rotation'),
                           ('user_rotation', 'rotation_setting')]:
            value = before[field]
            if value == 'null':
                shell('settings', 'delete', 'system', key)
            elif re.fullmatch(r'-?\d+', value):
                shell('settings', 'put', 'system', key, value)
            else:
                raise ValueError('Unexpected saved rotation setting')
        observed = current()
        if observed != before:
            raise RuntimeError('Rotation restore verification failed: ' + json.dumps(observed))
        state.update(active=False, restored_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),
                     after_restore=observed)
        save(state)

    if a.action == 'status':
        print(json.dumps(current(), indent=2))
        return
    if a.action == 'restore':
        state = json.loads(a.state.read_bytes())
        if state['device_serial'] != a.serial:
            raise SystemExit('Saved state belongs to another device')
        if shell('pidof', 'com.faux.vktest:run', allow_empty=True):
            raise SystemExit('Native benchmark is running; restore after it finishes')
        if state['active']:
            restore(state)
        print('Original Android rotation settings restored and verified')
        return
    if a.state.exists() and json.loads(a.state.read_bytes()).get('active'):
        raise SystemExit('An active snapshot already exists; preserve it and restore first')
    if shell('pidof', 'com.faux.vktest:run', allow_empty=True):
        raise SystemExit('Native benchmark is running; no orientation change performed')
    state = {'device_serial': a.serial, 'before': current(), 'active': True,
             'applied_utc': datetime.datetime.now(datetime.timezone.utc).isoformat()}
    if state['before']['fixed_to_user_rotation'] not in ['default', 'enabled', 'disabled']:
        raise SystemExit('Unexpected WindowManager rotation state')
    if not re.fullmatch(r'(?:free|lock [0-3])', state['before']['user_rotation']):
        raise SystemExit('Unexpected WindowManager user rotation state')
    save(state)
    try:
        shell('wm', 'user-rotation', 'lock', '1')
        shell('wm', 'fixed-to-user-rotation', 'enabled')
        state['after_apply'] = current()
        if state['after_apply']['user_rotation'] != 'lock 1' or state['after_apply']['fixed_to_user_rotation'] != 'enabled':
            raise RuntimeError('Landscape lock verification failed')
        save(state)
    except Exception:
        restore(state)
        raise
    print('Android orientation fixed in landscape; no app started or modified')


if __name__ == '__main__':
    main()
