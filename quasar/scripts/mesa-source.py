"""Pin and verify the vendored Mesa tree and its Quasar build inputs."""
import argparse
import hashlib
import json
from pathlib import Path
import tarfile

ROOT = Path(__file__).resolve().parents[2]
MESA = ROOT / 'mesa'
PROFILE = ROOT / 'quasar/radv-integration/vendored-mesa-20261015/source.json'

def digest(data):
    return hashlib.sha256(data).hexdigest()

def canonical(data):
    return data if b'\0' in data else data.replace(b'\r\n', b'\n')

def verify(profile):
    failures = []
    for name, expected in profile['repository_inputs_sha256'].items():
        path = ROOT / name
        actual = digest(canonical(path.read_bytes())) if path.is_file() else None
        if actual != expected:
            failures.append(name)
    if failures:
        raise SystemExit('Source identity mismatch: ' + ', '.join(failures[:20]))
    print(json.dumps({'source_identity': 'PASS', 'base': profile['base'],
                      'files': len(profile['repository_inputs_sha256'])}))

def freeze(archive, template):
    prior = json.loads(template.read_bytes())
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
    extras = {n for n, h in prior['files_lf_sha256'].items() if h is not None}
    names = sorted(set(upstream) | extras)
    repository = {}
    changed, absent = [], []
    for name in names:
        path = MESA / name
        if not path.is_file():
            absent.append(name)
            continue
        value = digest(canonical(path.read_bytes()))
        repository['mesa/' + name] = value
        if upstream.get(name) != value:
            changed.append(name)
    for name in prior['external_quasar_inputs']:
        repository[name] = digest(canonical((ROOT / name).read_bytes()))
    for name in ['quasar/include/quasar_bc_format.h', 'quasar/shaders/quasar_rgtc_decode.comp']:
        repository[name] = digest(canonical((ROOT / name).read_bytes()))
    forbidden = ['src/asahi/', 'src/gallium/drivers/asahi/', 'src/gallium/drivers/nouveau/',
                 'src/intel/compiler/jay/', 'src/nouveau/']
    violations = [n for n in changed + absent if any(n.startswith(p) for p in forbidden)]
    if violations:
        raise SystemExit('Unexpected changes to restricted upstream source: ' + ', '.join(violations))
    result = {
        'profile': 'quasar-vendored-mesa-20261015', 'base': prior['base'],
        'mesa_version': (MESA / 'VERSION').read_text().strip(),
        'upstream_repository': 'https://gitlab.freedesktop.org/mesa/mesa',
        'upstream_commit_url': 'https://gitlab.freedesktop.org/mesa/mesa/-/commit/' + prior['base'],
        'upstream_archive_sha256': digest(archive.read_bytes()),
        'upstream_files': len(upstream), 'upstream_absent': absent,
        'changed_or_added_mesa_files': changed,
        'restricted_upstream_files_unchanged': True,
        'hash_normalization': 'CRLF to LF unless bytes contain NUL; symlinks materialized on Windows',
        'pipeline_cache_abi': 'quasar-mesa-bcn-wave64-abi-v8',
        'radv_build_id_override': prior['radv_build_id_override'],
        'files_lf_sha256': {},
        'repository_inputs_sha256': repository,
    }
    PROFILE.parent.mkdir(parents=True, exist_ok=True)
    PROFILE.write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8', newline='\n')
    verify(result)
    print(json.dumps({'mesa_changed': len(changed), 'absent': absent}))

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--freeze-archive', type=Path)
    parser.add_argument('--template', type=Path)
    args = parser.parse_args()
    if args.freeze_archive:
        if not args.template:
            parser.error('--template is required with --freeze-archive')
        freeze(args.freeze_archive, args.template)
    else:
        verify(json.loads(PROFILE.read_bytes()))
