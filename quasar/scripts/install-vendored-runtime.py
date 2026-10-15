"""Install a verified Quasar package and enable FEX disk caching in an idle Winlator container."""
import argparse
import datetime
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--adb', type=Path, required=True)
parser.add_argument('--package-directory', type=Path, required=True)
parser.add_argument('--container', type=int, default=1)
parser.add_argument('--app', default='com.winlator.vanilla')
parser.add_argument('--apply', action='store_true')
parser.add_argument('--record-directory', type=Path, required=True)
args = parser.parse_args()
if args.container < 1 or not re.fullmatch(r'[a-zA-Z0-9_.]+', args.app):
    parser.error('Invalid app/container')
adb = str(args.adb.resolve())

def adb_call(*arguments):
    return subprocess.check_output([adb, *arguments], timeout=60)

def shell(script):
    return subprocess.run([adb, 'shell', '-T', 'run-as', args.app, 'sh'],
                          input=script.encode(), capture_output=True, timeout=60, check=True).stdout

def sha(data):
    return hashlib.sha256(data).hexdigest()

folder = args.package_directory.resolve()
validation = json.loads((folder / 'package-validation.json').read_bytes())
meta = json.loads((folder / 'meta.json').read_bytes())
name = meta['name']
if not re.fullmatch(r'[a-zA-Z0-9_.-]+', name):
    raise SystemExit('Unsafe package name')
driver = folder / 'vulkan.quasar.so'
if sha(driver.read_bytes()) != validation['driver_sha256'] or not validation['native_validation_passed']:
    raise SystemExit('Unverified driver')
config_path = f'files/imagefs/home/xuser-{args.container}/.container'
original = adb_call('exec-out', 'run-as', args.app, 'cat', config_path)
config = json.loads(original)
env = shlex.split(config['envVars'])
env = [v for v in env if not v.startswith('FEX_DISKCACHE=')]
env.append('FEX_DISKCACHE=1')
config['envVars'] = shlex.join(env)
fields = config['graphicsDriverConfig'].split(';')
if sum(v.startswith('version=') for v in fields) != 1 or config['graphicsDriver'] != 'wrapper':
    raise SystemExit('Unexpected graphics configuration')
config['graphicsDriverConfig'] = ';'.join('version=' + name if v.startswith('version=') else v for v in fields)
proposed = (json.dumps(config, ensure_ascii=False, separators=(',', ':')) + '\n').encode()
print(json.dumps({'apply': args.apply, 'driver': name, 'fex_disk_cache': True,
                  'config_before_sha256': sha(original), 'config_after_sha256': sha(proposed)}))
if not args.apply:
    raise SystemExit(0)
processes = adb_call('shell', 'ps', '-A', '-o', 'NAME').decode(errors='replace').splitlines()
busy = [p for p in processes if p == args.app or re.search(r'(^|/)(wine|wineserver|RE2|RDR2)([. ]|$)', p)]
if busy:
    raise SystemExit('Winlator/game active; configuration was not changed')
args.record_directory.mkdir(parents=True, exist_ok=True)
(args.record_directory / 'container-before.json').write_bytes(original)
(args.record_directory / 'container-after.json').write_bytes(proposed)
stamp = datetime.datetime.now(datetime.timezone.utc).strftime('%Y%m%dT%H%M%SZ')
backup = 'files/quasar-backups/' + stamp
destination = 'files/contents/adrenotools/' + name
shell(f'set -eu\nmkdir -p {shlex.quote(backup)}\ncp {shlex.quote(config_path)} {shlex.quote(backup+"/container-before.json")}\n'
      f'test ! -e {shlex.quote(destination)}\nmkdir -p {shlex.quote(destination)}\n')
for filename in ['vulkan.quasar.so', 'meta.json', 'THIRD_PARTY_NOTICES.txt']:
    local = folder / filename
    temporary = '/data/local/tmp/quasar-runtime-install-' + filename
    adb_call('push', str(local), temporary)
    target = destination + '/' + filename
    shell('set -eu\ncp ' + shlex.quote(temporary) + ' ' + shlex.quote(target) + '\nchmod 700 ' + shlex.quote(target) + '\n')
    actual = adb_call('shell', 'run-as', args.app, 'sha256sum', target).decode().split()[0]
    if actual != sha(local.read_bytes()):
        raise SystemExit('Transferred file differs: ' + filename)
if adb_call('exec-out', 'run-as', args.app, 'cat', config_path) != original:
    raise SystemExit('Container changed concurrently; new driver staged but not selected')
temporary = '/data/local/tmp/quasar-runtime-container.json'
adb_call('push', str(args.record_directory / 'container-after.json'), temporary)
shell('set -eu\ncp ' + shlex.quote(temporary) + ' ' + shlex.quote(config_path+'.quasar-new') + '\n'
      'chmod 600 ' + shlex.quote(config_path+'.quasar-new') + '\n'
      'mv ' + shlex.quote(config_path+'.quasar-new') + ' ' + shlex.quote(config_path) + '\n')
if adb_call('exec-out', 'run-as', args.app, 'cat', config_path) != proposed:
    raise SystemExit('Configuration verification failed')
record = {'driver': name, 'driver_sha256': validation['driver_sha256'],
          'container_before_sha256': sha(original), 'container_after_sha256': sha(proposed),
          'backup': backup, 'fex_disk_cache': True, 'wine_dlls_replaced': False,
          'games_tested': False, 'faux_modified': False}
(args.record_directory / 'installation.json').write_text(json.dumps(record, indent=2) + '\n', encoding='utf-8')
print(json.dumps(record))
