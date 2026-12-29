"""Pin and verify the vendored Mesa tree and its Quasar build inputs."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tarfile

ROOT = Path(__file__).resolve().parents[2]
MESA = ROOT / 'mesa'
PROFILE = ROOT / 'quasar/radv-integration/vendored-mesa-v058-r12/source.json'

def digest(data):
    return hashlib.sha256(data).hexdigest()

def canonical(data):
    return data if b'\0' in data else data.replace(b'\r\n', b'\n')

def read_source(path):
    # Git stores the link target as the blob, including links to directories.
    if path.is_symlink():
        return os.fsencode(os.readlink(path))
    return path.read_bytes() if path.is_file() else None

def verify(profile):
    failures = []
    for name, expected in profile['repository_inputs_sha256'].items():
        path = ROOT / name
        data = read_source(path)
        actual = digest(canonical(data)) if data is not None else None
        if actual != expected:
            failures.append(name)
    for name in profile.get('removed_repository_inputs', []):
        if (ROOT / name).exists() or (ROOT / name).is_symlink():
            failures.append(name)
    if failures:
        raise SystemExit('Source identity mismatch: ' + ', '.join(failures[:20]))
    print(json.dumps({'source_identity': 'PASS', 'base': profile['base'],
                      'files': len(profile['repository_inputs_sha256'])}))

def freeze(archive, template, destination, cache_abi, build_id, base=None):
    prior = json.loads(template.read_bytes())
    base = base or prior['base']
    upstream = {}
    with tarfile.open(archive, 'r|gz') as tar:
        prefix = None
        for member in tar:
            if prefix is None:
                prefix = member.name.split('/')[0] + '/'
            name = member.name.removeprefix(prefix)
            if member.isfile():
                upstream[name] = digest(canonical(tar.extractfile(member).read()))
            elif member.issym():
                upstream[name] = digest(member.linkname.encode())
    extras = {n for n, h in prior.get('files_lf_sha256', {}).items() if h is not None}
    extras.update(n.removeprefix('mesa/') for n in prior.get('repository_inputs_sha256', {}) if n.startswith('mesa/'))
    extras.update(n.removeprefix('mesa/') for n in prior.get('removed_repository_inputs', []) if n.startswith('mesa/'))
    tracked = subprocess.check_output(['git', '-C', str(ROOT), 'ls-files', '-z',
                                      '--cached', '--others', '--exclude-standard', '--', 'mesa/'])
    extras.update(n.decode().removeprefix('mesa/') for n in tracked.split(b'\0') if n)
    names = sorted(set(upstream) | extras)
    repository = {}
    changed, absent = [], []
    for name in names:
        path = MESA / name
        data = read_source(path)
        if data is None:
            absent.append(name)
            continue
        value = digest(canonical(data))
        repository['mesa/' + name] = value
        if upstream.get(name) != value:
            changed.append(name)
    external = prior.get('external_quasar_inputs', [])
    external += [n for n in prior.get('repository_inputs_sha256', {}) if not n.startswith('mesa/')]
    for name in external:
        repository[name] = digest(canonical((ROOT / name).read_bytes()))
    for directory in ['quasar/include', 'quasar/src', 'quasar/shaders']:
        for path in sorted((ROOT / directory).rglob('*')):
            if path.is_file():
                repository[path.relative_to(ROOT).as_posix()] = digest(canonical(path.read_bytes()))
    forbidden = ['src/asahi/', 'src/gallium/drivers/asahi/', 'src/gallium/drivers/nouveau/',
                 'src/intel/compiler/jay/', 'src/nouveau/', 'src/panfrost/',
                 'src/gallium/drivers/panfrost/', 'src/imagination/']
    violations = [n for n in changed + [n for n in absent if n in upstream]
                  if any(n.startswith(p) for p in forbidden)]
    if violations:
        raise SystemExit('Unexpected changes to restricted upstream source: ' + ', '.join(violations))
    result = {
        'profile': destination.parent.name, 'base': base,
        'mesa_version': (MESA / 'VERSION').read_text().strip(),
        'upstream_repository': 'https://gitlab.freedesktop.org/mesa/mesa',
        'upstream_commit_url': 'https://gitlab.freedesktop.org/mesa/mesa/-/commit/' + base,
        'upstream_archive_sha256': digest(archive.read_bytes()),
        'upstream_files': len(upstream), 'upstream_absent': absent,
        'removed_repository_inputs': ['mesa/' + name for name in absent],
        'changed_or_added_mesa_files': changed,
        'restricted_upstream_files_unchanged': True,
        'hash_normalization': 'CRLF to LF unless bytes contain NUL; symlinks materialized on Windows',
        'pipeline_cache_abi': cache_abi,
        'radv_build_id_override': build_id,
        'files_lf_sha256': {},
        'build_variants': prior.get('build_variants', {}),
        'repository_inputs_sha256': repository,
    }
    destination.parent.mkdir(parents=True, exist_ok=True)
    destination.write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8', newline='\n')
    verify(result)
    print(json.dumps({'mesa_changed': len(changed), 'absent': absent}))

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--freeze-archive', type=Path)
    parser.add_argument('--template', type=Path)
    parser.add_argument('--profile', type=Path, default=PROFILE)
    parser.add_argument('--cache-abi')
    parser.add_argument('--build-id')
    parser.add_argument('--base', help='Upstream commit used to create the new archive')
    args = parser.parse_args()
    if args.freeze_archive:
        if not args.template or not args.cache_abi or not args.build_id:
            parser.error('--template, --cache-abi and --build-id are required with --freeze-archive')
        if not re.fullmatch(r'[0-9a-fA-F]{40}', args.build_id):
            parser.error('--build-id must contain 40 hexadecimal digits')
        if args.base and not re.fullmatch(r'[0-9a-fA-F]{40}', args.base):
            parser.error('--base must contain 40 hexadecimal digits')
        if args.profile.exists():
            parser.error('Refusing to overwrite an existing source profile')
        freeze(args.freeze_archive, args.template, args.profile, args.cache_abi, args.build_id, args.base)
    else:
        verify(json.loads(args.profile.read_bytes()))
