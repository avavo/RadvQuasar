"""Back up and install a hash-verified Wrapper on the RE4 test phone."""
from quasar_lab_device import required_adb_target, required_device_serial
import argparse
import hashlib
import json
from pathlib import Path
import shlex
import subprocess
import re

root = Path(__file__).resolve().parents[2]
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--label', default='wrapper-subgroups')
p.add_argument('--candidate', type=Path, default=root / 'quasar/build-re4-startup-20261018/libvulkan_wrapper.so')
p.add_argument('--expected-sha256', default='fd7e6efc219b63017dab830ccfb58f36d141faaa45b81bf128c7a2e85d0de7dd')
p.add_argument('--candidate-sha256', default='2d4bced05beae3a36d123635951590a0ec71e469afac396d31d18eae67fed0d2')
a = p.parse_args()
if not re.fullmatch(r'[a-z][a-z0-9-]{1,60}', a.label):
    raise RuntimeError('Invalid installation label')
if any(not re.fullmatch(r'[0-9a-f]{64}', digest) for digest in [a.expected_sha256, a.candidate_sha256]):
    raise RuntimeError('Invalid SHA-256')
out = root / 'artifacts/re4-startup-20261018' / a.label
out.mkdir(parents=True, exist_ok=False)
adb = ['C:/Users/usuario/Downloads/platform-tools/adb.exe', '-s', required_adb_target()]
pkg = 'com.winlator.vanilla'
target = '/data/user/0/' + pkg + '/files/imagefs/usr/lib/libvulkan_wrapper.so'
backup = '/data/user/0/' + pkg + '/files/quasar-backups/re4-' + a.label + '-20261018'
candidate = a.candidate.resolve()
expected = a.expected_sha256
candidate_sha = a.candidate_sha256

def shell(command):
    return subprocess.check_output([*adb, 'shell', command], timeout=30)

if shell('getprop ro.serialno').decode().strip() != required_device_serial():
    raise RuntimeError('Unexpected device')
processes = shell('ps -A -o PID,NAME')
(out / 'processes-before.txt').write_bytes(processes)
if any(b'.exe' in line.lower() for line in processes.splitlines()):
    raise RuntimeError('A Windows process is still running')
before = subprocess.check_output([*adb, 'exec-out', 'run-as', pkg, 'cat', target], timeout=45)
if hashlib.sha256(before).hexdigest() != expected:
    raise RuntimeError('Unexpected installed Wrapper')
if hashlib.sha256(candidate.read_bytes()).hexdigest() != candidate_sha:
    raise RuntimeError('Unexpected candidate Wrapper')
(out / 'libvulkan_wrapper.before.so').write_bytes(before)
remote = '/data/local/tmp/quasar-re4-' + a.label + '.so'
subprocess.run([*adb, 'push', str(candidate), remote], check=True, capture_output=True, timeout=30)
shell('am force-stop ' + pkg)
restore = '#!/system/bin/sh\nset -eu\ncp ' + shlex.quote(backup + '/libvulkan_wrapper.so') + ' ' + shlex.quote(target + '.restore') + '\nchmod 771 ' + shlex.quote(target + '.restore') + '\nmv ' + shlex.quote(target + '.restore') + ' ' + shlex.quote(target) + '\n'
(out / 'restaurar.sh').write_text(restore)
restore_remote = '/data/local/tmp/quasar-re4-' + a.label + '-restore.sh'
subprocess.run([*adb, 'push', str(out / 'restaurar.sh'), restore_remote], check=True, capture_output=True, timeout=30)
command = 'set -eu; [ ! -e ' + shlex.quote(backup) + ' ]; mkdir -p ' + shlex.quote(backup)
command += '; cp ' + shlex.quote(target) + ' ' + shlex.quote(backup + '/libvulkan_wrapper.so')
command += '; cp ' + shlex.quote(restore_remote) + ' ' + shlex.quote(backup + '/restaurar.sh')
command += '; cat ' + shlex.quote(remote) + ' > ' + shlex.quote(target + '.quasar.tmp')
command += '; chmod 771 ' + shlex.quote(target + '.quasar.tmp')
command += '; mv ' + shlex.quote(target + '.quasar.tmp') + ' ' + shlex.quote(target)
shell('run-as ' + pkg + ' sh -c ' + shlex.quote(command))
installed = shell('run-as ' + pkg + ' sha256sum ' + shlex.quote(target)).decode().split()[0]
if installed != candidate_sha:
    raise RuntimeError('Installed hash mismatch')
(out / 'manifest.json').write_text(json.dumps({'target': target, 'backup': backup,
    'before_sha256': expected, 'candidate_sha256': candidate_sha,
    'candidate': str(candidate), 'wine_changed': False, 'driver_changed': False,
    'android_strict': False, 'static_android_stubs': False}, indent=2) + '\n')
print('WRAPPER_INSTALLED', installed, 'backup', backup)
