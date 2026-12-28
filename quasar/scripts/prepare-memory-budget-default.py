"""Create the v0.5.8 source identity for live Xclipse 940 memory budgets."""

import hashlib
import json
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[2]
PARENT = ROOT / 'quasar/radv-integration/vendored-mesa-v057/source.json'
DESTINATION = ROOT / 'quasar/radv-integration/vendored-mesa-v058/source.json'


def canonical(data):
    return data if b'\0' in data else data.replace(b'\r\n', b'\n')


def digest(data):
    return hashlib.sha256(canonical(data)).hexdigest()


def main():
    if DESTINATION.exists():
        existing = json.loads(DESTINATION.read_bytes())
        if existing.get('derived_from') != PARENT.parent.name:
            raise SystemExit(f'Refusing to overwrite unrelated source profile: {DESTINATION}')
    parent_bytes = PARENT.read_bytes()
    profile = json.loads(parent_bytes)
    changed = []
    for name, previous in list(profile['repository_inputs_sha256'].items()):
        path = ROOT / name
        if not path.is_file():
            raise SystemExit(f'Missing pinned source input: {name}')
        actual = digest(path.read_bytes())
        if actual != previous:
            changed.append(name)
            profile['repository_inputs_sha256'][name] = actual

    tracked = subprocess.check_output([
        'git', '-C', str(ROOT), 'ls-files', '-z', '--cached', '--others',
        '--exclude-standard', '--', 'quasar/scripts/', 'quasar/tests/',
    ])
    additions = []
    for raw_name in tracked.split(b'\0'):
        if not raw_name:
            continue
        name = raw_name.decode()
        if name in profile['repository_inputs_sha256']:
            continue
        path = ROOT / name
        if path.is_file():
            profile['repository_inputs_sha256'][name] = digest(path.read_bytes())
            additions.append(name)

    profile['profile'] = DESTINATION.parent.name
    profile['derived_from'] = PARENT.parent.name
    profile['parent_profile'] = {
        'path': PARENT.relative_to(ROOT).as_posix(),
        'sha256': hashlib.sha256(parent_bytes).hexdigest(),
        'changed_inputs': sorted(changed),
        'added_inputs': sorted(additions),
    }
    profile['change'] = (
        'Enable current Android MemAvailable-based VK_EXT_memory_budget reporting '
        'and the existing large-BO admission guard by default on Xclipse 940. '
        'Keep QUASAR_MEMORY_LIMITS=0 as an explicit opt-out. The reporting is '
        'advisory; the guard can reject new BO allocations beyond the fixed '
        'total-memory/GTT caps and does not reclaim existing BOs.'
    )
    profile['cache_identity_reason'] = (
        'The Quasar input identity changes with the default Xclipse 940 live '
        'memory-budget and large-BO guard policy. Pipeline code and the Mesa '
        'base are unchanged.'
    )
    profile['repository_inputs_sha256'] = dict(sorted(profile['repository_inputs_sha256'].items()))
    profile['radv_build_id_override'] = hashlib.sha256(
        json.dumps(profile['repository_inputs_sha256'], sort_keys=True).encode()
    ).hexdigest()[:40]
    DESTINATION.parent.mkdir(parents=True, exist_ok=True)
    DESTINATION.write_text(json.dumps(profile, indent=2) + '\n', encoding='utf-8', newline='\n')
    verify = subprocess.run([
        'py', '-3', str(ROOT / 'quasar/scripts/mesa-source.py'),
        '--profile', str(DESTINATION),
    ], cwd=ROOT, check=True, text=True, capture_output=True)
    print(verify.stdout.strip())
    print(json.dumps({
        'status': 'PASS', 'profile': DESTINATION.relative_to(ROOT).as_posix(),
        'changed_inputs': sorted(changed), 'added_inputs': sorted(additions),
        'build_id': profile['radv_build_id_override'],
        'pinned_inputs': len(profile['repository_inputs_sha256']),
    }))


if __name__ == '__main__':
    main()
