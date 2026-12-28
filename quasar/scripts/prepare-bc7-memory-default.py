"""Create the v0.5.7 source identity for the compact Xclipse 940 BC7 default."""

import hashlib
import json
from pathlib import Path

root = Path(__file__).resolve().parents[2]
parent = root / 'quasar/radv-integration/vendored-mesa-v055/source.json'
destination = root / 'quasar/radv-integration/vendored-mesa-v057/source.json'
allowed = {
    'mesa/src/amd/vulkan/radv_formats.c',
    'mesa/src/amd/vulkan/radv_physical_device.c',
    'quasar/docs/bcn-memory-profiles.md',
    'quasar/scripts/test-bc7-default-policy.py',
    'quasar/tests/test_pgo_reuse.py',
}
if destination.exists():
    existing = json.loads(destination.read_bytes())
    if existing.get('derived_from') != 'vendored-mesa-v055':
        raise SystemExit(f'Refusing to replace an unrelated profile: {destination}')
profile = json.loads(parent.read_bytes())
canonical = lambda data: data if b'\0' in data else data.replace(b'\r\n', b'\n')
digest = lambda data: hashlib.sha256(canonical(data)).hexdigest()
changed = []
for name, previous in profile['repository_inputs_sha256'].items():
    actual = digest((root / name).read_bytes())
    if actual != previous:
        if name not in allowed:
            raise SystemExit(f'Unexpected source change: {name}')
        changed.append(name)
        profile['repository_inputs_sha256'][name] = actual
if set(changed) != allowed:
    raise SystemExit(f'Expected both BC7 policy files to change, found: {sorted(changed)}')

profile['profile'] = destination.parent.name
profile['derived_from'] = parent.parent.name
profile['parent_profile'] = {
    'path': parent.relative_to(root).as_posix(),
    'sha256': hashlib.sha256(parent.read_bytes()).hexdigest(),
    'changed_inputs': sorted(changed),
}
profile['change'] = (
    'Use the compact BC3 carrier for BC7 on Xclipse 940 by default. Exact decoded '
    'BC4-BC7 storage remains available through QUASAR_940_BCN_EXACT=1. Include '
    'the exact-carrier selection in the Xclipse 940 pipeline-cache identity.'
)
profile['cache_identity_reason'] = (
    'Change the RADV build identity for the new default carrier and hash the '
    'QUASAR_940_BCN_EXACT selection in the Xclipse 940 cache UUID.'
)
profile['repository_inputs_sha256'] = dict(sorted(profile['repository_inputs_sha256'].items()))
profile['radv_build_id_override'] = hashlib.sha256(
    json.dumps(profile['repository_inputs_sha256'], sort_keys=True).encode()
).hexdigest()[:40]
profile['changed_or_added_mesa_files'] = sorted(
    set(profile['changed_or_added_mesa_files']) |
    {name.removeprefix('mesa/') for name in changed if name.startswith('mesa/')}
)
destination.parent.mkdir(parents=True, exist_ok=True)
destination.write_text(json.dumps(profile, indent=2) + '\n', encoding='utf-8', newline='\n')
print(json.dumps({
    'status': 'PASS',
    'profile': destination.relative_to(root).as_posix(),
    'changed_inputs': sorted(changed),
    'build_id': profile['radv_build_id_override'],
    'pinned_inputs': len(profile['repository_inputs_sha256']),
}))
