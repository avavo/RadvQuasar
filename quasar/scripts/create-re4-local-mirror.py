"""Create a local (non-FUSE) mirror of the RE4 game folder inside the Winlator prefix.

RE Engine checks loose-file overrides under natives/STM/... for many resources. On
/storage/emulated (Android FUSE, served by MediaProvider) every failed check costs several
round trips to MediaProvider (stat, opendir, ioctl, statfs, ...), and Wine adds a full
directory scan per check. The mirror keeps the game root on the app's own storage, with one
symlink per entry pointing back to the real files, so failed checks stay local while the
.pak files are still read from where they are (nothing is copied).

The mirror deliberately has no `natives` entry. Re-running is idempotent: existing correct
links are kept, nothing outside the mirror is touched. `--remove` deletes only the mirror.
"""
from quasar_lab_device import default_adb_target, required_device_serial
import argparse
import json
from pathlib import Path
import shlex
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--serial', default=default_adb_target(), required=not default_adb_target())
p.add_argument('--game', default='/storage/emulated/0/Games emuladores/pc/games pc/'
               'Resident-Evil-4-Remake-AnkerGames/RESIDENT EVIL 4')
p.add_argument('--mirror', default='/data/user/0/com.winlator.vanilla/files/imagefs/home/xuser-1/'
               '.wine/drive_c/QuasarGames/RE4')
p.add_argument('--remove', action='store_true')
a = p.parse_args()
adb = ['C:/Users/usuario/Downloads/platform-tools/adb.exe', '-s', a.serial]
pkg = 'com.winlator.vanilla'
if not a.mirror.startswith('/data/user/0/' + pkg + '/files/imagefs/home/xuser-1/.wine/drive_c/QuasarGames/'):
    raise RuntimeError('Mirror must stay under drive_c/QuasarGames')


def run_as(command):
    r = subprocess.run([*adb, 'shell', 'run-as ' + pkg + ' sh -c ' + shlex.quote(command)],
                       capture_output=True, timeout=60)
    if r.returncode:
        raise RuntimeError(r.stderr.decode(errors='replace') or r.stdout.decode(errors='replace'))
    return r.stdout.decode(errors='replace')


if subprocess.run([*adb, 'shell', 'getprop ro.serialno'], capture_output=True,
                  timeout=20).stdout.decode().strip() != required_device_serial():
    raise RuntimeError('Unexpected device')

if a.remove:
    # Only symlinks are removed; a real file created later by the game is reported, not deleted.
    out = run_as('set -eu; m=' + shlex.quote(a.mirror) + '; [ -d "$m" ] || exit 0; '
                 'find "$m" -maxdepth 1 -type l -exec rm {} +; ls -A "$m"; rmdir "$m" 2>/dev/null || true')
    print('MIRROR_REMOVED; remaining real files:', out.split())
    raise SystemExit

entries = [e for e in run_as('ls -A ' + shlex.quote(a.game)).splitlines() if e]
if 're4.exe' not in entries:
    raise RuntimeError('re4.exe not found in ' + a.game)
linked = [e for e in entries if e.lower() != 'natives']
script = ['set -eu', 'm=' + shlex.quote(a.mirror), 'mkdir -p "$m"']
for e in linked:
    target = a.game + '/' + e
    link = a.mirror + '/' + e
    script.append('if [ -L {l} ] && [ "$(readlink {l})" = {t} ]; then :; '
                  'elif [ -e {l} ] || [ -L {l} ]; then echo CONFLICT {l} >&2; exit 3; '
                  'else ln -s {t} {l}; fi'.format(l=shlex.quote(link), t=shlex.quote(target)))
script.append('ls -la "$m"')
listing = run_as('; '.join(script))
check = run_as('cd ' + shlex.quote(a.mirror) + ' && ls -lL re4.exe re_chunk_000.pak dlc/ | head -5')
manifest = {'game': a.game, 'mirror': a.mirror, 'windows_path': 'C:\\QuasarGames\\RE4',
            'links': linked, 'skipped': [e for e in entries if e not in linked]}
out = Path(__file__).resolve().parents[2] / 'artifacts/re4-startup-20261018/local-mirror'
out.mkdir(parents=True, exist_ok=True)
(out / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
(out / 'listing.txt').write_text(listing + '\n' + check)
print('MIRROR_READY', a.mirror, 'links', len(linked), 'skipped', manifest['skipped'])
