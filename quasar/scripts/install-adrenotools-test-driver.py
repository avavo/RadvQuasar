"""Install a driver build as a separate AdrenoTools entry in Winlator vanilla (for device checks).

Creates files/contents/adrenotools/<name>/ with meta.json, vulkan.quasar.so and
THIRD_PARTY_NOTICES.txt, verifies the library hash on the device and never touches other
driver folders. Select it with configure-re4-attempt.py --driver <name>.
"""
from quasar_lab_device import default_adb_target, required_device_serial
import argparse
import hashlib
import json
from pathlib import Path
import shlex
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--name', required=True)
p.add_argument('--driver', type=Path, required=True)
p.add_argument('--notices', type=Path, required=True)
p.add_argument('--meta-from', type=Path, required=True, help='meta.json to copy (name is replaced)')
p.add_argument('--serial', default=default_adb_target(), required=not default_adb_target())
a = p.parse_args()
adb = ['C:/Users/usuario/Downloads/platform-tools/adb.exe', '-s', a.serial]
pkg = 'com.winlator.vanilla'
if not a.name.replace('-', '').replace('.', '').replace('_', '').isalnum():
    raise SystemExit('Invalid driver name')


def shell(command):
    r = subprocess.run([*adb, 'shell', command], capture_output=True, timeout=120)
    if r.returncode:
        raise SystemExit(r.stderr.decode(errors='replace') or r.stdout.decode(errors='replace'))
    return r.stdout.decode(errors='replace')


if shell('getprop ro.serialno').strip() != required_device_serial():
    raise SystemExit('Unexpected device')
if any(l.strip().lower().endswith('.exe') or l.strip() == 'wineserver' for l in shell('ps -A -o NAME').splitlines()):
    raise SystemExit('Close the game/container first')
meta = json.loads(a.meta_from.read_text(encoding='utf-8'))
meta['name'] = a.name
staging = Path(a.driver).parent / ('meta-' + a.name + '.json')
staging.write_text(json.dumps(meta, indent=2) + '\n', encoding='utf-8', newline='\n')
digest = hashlib.sha256(a.driver.read_bytes()).hexdigest()
dest = 'files/contents/adrenotools/' + a.name
tmp = '/data/local/tmp/quasar-test-driver-' + a.name
subprocess.run([*adb, 'shell', 'rm -rf ' + shlex.quote(tmp) + ' && mkdir -p ' + shlex.quote(tmp)], check=True, timeout=30)
for src, dst in [(a.driver, 'vulkan.quasar.so'), (staging, 'meta.json'), (a.notices, 'THIRD_PARTY_NOTICES.txt')]:
    subprocess.run([*adb, 'push', str(src), tmp + '/' + dst], check=True, capture_output=True, timeout=300)
script = ('set -eu; d=' + shlex.quote(dest) + '; [ ! -e "$d" ] || { echo exists >&2; exit 3; }; mkdir -p "$d"; '
          'for f in vulkan.quasar.so meta.json THIRD_PARTY_NOTICES.txt; do cat ' + shlex.quote(tmp) + '/$f > "$d/$f"; done; '
          'chmod 600 "$d"/*; sha256sum "$d/vulkan.quasar.so"')
out = shell('run-as ' + pkg + ' sh -c ' + shlex.quote(script))
if digest not in out:
    raise SystemExit('Installed library hash mismatch: ' + out)
print('DRIVER_INSTALLED', a.name, digest)
