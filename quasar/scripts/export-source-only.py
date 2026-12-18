"""Export the active Quasar source tree without binaries or local test records."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import zipfile

ROOT = Path(__file__).resolve().parents[2]
PROFILE = 'quasar/radv-integration/vendored-mesa-v049ap/source.json'
QUASAR_DIRS = ('src/', 'include/', 'shaders/', 'scripts/', 'tests/', 'tools/',
               'compat/', 'extensions/', 'third_party/', 'wine-integration/', 'wrapper-integration/')
EXCLUDED_SUFFIXES = {'.so', '.a', '.o', '.obj', '.dll', '.exe', '.elf', '.bin', '.spv',
                     '.zip', '.gz', '.xz', '.bz2', '.tar', '.7z', '.png', '.jpg', '.jpeg',
                     '.gif', '.ico', '.webp', '.pdf', '.fw', '.img', '.apk', '.log',
                     '.pem', '.key', '.token', '.pyc', '.profraw', '.profdata'}


def source_file(name, data):
    path = Path(name)
    if path.suffix.lower() in EXCLUDED_SUFFIXES or b'\0' in data:
        return False
    return not any(part in {'.git', '__pycache__', '.cache', '.venv'} for part in path.parts)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    names = subprocess.check_output(
        ['git', '-C', str(ROOT), 'ls-files', '-z', '--cached', '--others', '--exclude-standard',
         '--', 'mesa/', 'quasar/'],
    ).decode('utf-8').split('\0')
    selected = set()
    for name in names:
        if not name or not (ROOT / name).is_file():
            continue
        if name.startswith('quasar/'):
            rel = name.removeprefix('quasar/')
            if not (rel.startswith(QUASAR_DIRS) or name == PROFILE or
                    rel in {'README.md', 'BUILDING.md', 'meson.build', 'meson_options.txt'}):
                continue
        if source_file(name, (ROOT / name).read_bytes()):
            selected.add(name)
    for name in ('README.md', 'LICENSE', 'NOTICE.md', 'CREDITOS.md', 'AGENTS.md'):
        if (ROOT / name).is_file():
            selected.add(name)

    # The full checkout pins a few binary Mesa test assets. The source-only
    # profile excludes those assets while retaining hashes for all shipped inputs.
    profile = json.loads((ROOT / PROFILE).read_bytes())
    for name in profile['repository_inputs_sha256']:
        if source_file(name, (ROOT / name).read_bytes()):
            selected.add(name)
    omitted = sorted(set(profile['repository_inputs_sha256']) - selected)
    for name in omitted:
        if source_file(name, (ROOT / name).read_bytes()):
            raise RuntimeError(f'Unexpected missing source input: {name}')
    profile['profile'] += '-source-only'
    profile['repository_inputs_sha256'] = {
        n: h for n, h in profile['repository_inputs_sha256'].items() if n in selected
    }
    profile['omitted_binary_test_assets'] = omitted
    profile['changed_or_added_mesa_files'] = [
        n for n in profile['changed_or_added_mesa_files'] if 'mesa/' + n not in omitted
    ]
    profile_bytes = (json.dumps(profile, indent=2) + '\n').encode()
    note = (
        '# Source archive\n\n'
        'This archive contains the active Mesa and Quasar source, build files, '
        'tests and licenses. Compiled drivers, device logs, captures, historical '
        'packages and binary test assets are excluded. The included source profile '
        'lists the omitted binary assets. The full Git checkout retains the '
        'original profile. Run `python quasar/scripts/mesa-source.py` to verify '
        'the included inputs. Build instructions are in `quasar/BUILDING.md`.\n'
    ).encode()
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(args.output, 'w', zipfile.ZIP_DEFLATED, compresslevel=6) as out:
        for name in sorted(selected):
            data = profile_bytes if name == PROFILE else (ROOT / name).read_bytes()
            out.writestr('quasar-source/' + name, data)
        out.writestr('quasar-source/SOURCE-ARCHIVE.md', note)
    with zipfile.ZipFile(args.output) as out:
        if out.testzip() is not None:
            raise RuntimeError('ZIP CRC validation failed')
    print(f'{args.output}: {len(selected)} files, {len(omitted)} binary inputs omitted')
    print('SHA256', hashlib.sha256(args.output.read_bytes()).hexdigest())


if __name__ == '__main__':
    main()
