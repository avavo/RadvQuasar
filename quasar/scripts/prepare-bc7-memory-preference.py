"""Pin BC7 alias preference only for conflicting explicitly enabled options."""
import hashlib
import json
from pathlib import Path

root = Path(__file__).resolve().parents[2]
parent = root / 'quasar/radv-integration/vendored-mesa-astc-opt-20261019/source.json'
destination = root / 'quasar/radv-integration/vendored-mesa-bc7-memory-preference-20261020/source.json'
expected = {'mesa/src/amd/vulkan/radv_formats.c', 'mesa/src/amd/vulkan/radv_physical_device.c'}
added = {'quasar/scripts/prepare-bc7-memory-preference.py', 'quasar/scripts/compare-stability-memory.py',
         'quasar/scripts/test-bc7-option-conflict.py', 'quasar/tools/vk-texture-stream-stability.c'}
profile = json.loads(parent.read_bytes())
digest = lambda data: hashlib.sha256(data if b'\0' in data else data.replace(b'\r\n', b'\n')).hexdigest()
changed = set()
for name, prior in profile['repository_inputs_sha256'].items():
    actual = digest((root / name).read_bytes())
    if actual != prior:
        assert name in expected, name
        changed.add(name)
        profile['repository_inputs_sha256'][name] = actual
assert changed == expected, expected - changed
for name in added:
    assert name not in profile['repository_inputs_sha256']
    profile['repository_inputs_sha256'][name] = digest((root / name).read_bytes())
profile['repository_inputs_sha256'] = dict(sorted(profile['repository_inputs_sha256'].items()))
profile['profile'] = destination.parent.name
profile['derived_from'] = parent.parent.name
profile['parent_profile'] = {'path': parent.relative_to(root).as_posix(),
    'sha256': hashlib.sha256(parent.read_bytes()).hexdigest(),
    'changed_inputs': sorted(changed), 'added_inputs': sorted(added)}
profile['change'] = 'When BC7 ASTC8, compressed mode 2 and BC7 alias are all requested, prefer the BC3 carrier eligible for shared storage. Other target selections remain the same. This restores r2 allocation sizes on compatible images without a global format/default change. Experimental POPS and native ASTC HDR changes are excluded.'
profile['cache_identity_reason'] = 'Separate quasar-bc7-alias-preference-v1 tag for the three conflicting options only. Default and uncontested mode UUIDs are inherited.'
destination.parent.mkdir(parents=True, exist_ok=False)
destination.write_text(json.dumps(profile, indent=2) + '\n', encoding='utf-8', newline='\n')
print(json.dumps({'status': 'PASS', 'changed': len(changed), 'added': len(added), 'pinned': len(profile['repository_inputs_sha256'])}), flush=True)
