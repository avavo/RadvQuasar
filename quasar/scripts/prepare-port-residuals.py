"""Freeze the reviewed compute-ID and streamout integration changes."""
import hashlib
import json
from pathlib import Path

root = Path(__file__).resolve().parents[2]
parent = root/'quasar/radv-integration/vendored-mesa-bc7-astc8-20261019/source.json'
destination = root/'quasar/radv-integration/vendored-mesa-port-residuals-20261019/source.json'
expected = {'mesa/src/amd/common/ac_gpu_info.c', 'mesa/src/amd/vulkan/radv_shader.c',
            'quasar/include/quasar_gpu_policy.h'}
added = {'quasar/scripts/test-port-residuals.py'}
profile = json.loads(parent.read_bytes())
digest = lambda data: hashlib.sha256(data if b'\0' in data else data.replace(b'\r\n', b'\n')).hexdigest()
changed = set()
for name, prior in list(profile['repository_inputs_sha256'].items()):
    actual = digest((root/name).read_bytes())
    if actual != prior:
        assert name in expected, name
        changed.add(name)
        profile['repository_inputs_sha256'][name] = actual
assert changed == expected, expected-changed
for name in added:
    assert name not in profile['repository_inputs_sha256']
    profile['repository_inputs_sha256'][name] = digest((root/name).read_bytes())
profile['repository_inputs_sha256'] = dict(sorted(profile['repository_inputs_sha256'].items()))
profile['profile'] = destination.parent.name
profile['derived_from'] = parent.parent.name
profile['parent_profile'] = {'path':parent.relative_to(root).as_posix(),
    'sha256':hashlib.sha256(parent.read_bytes()).hexdigest(), 'changed_inputs':sorted(changed),
    'added_inputs':sorted(added)}
profile['change'] = 'Compute local-ID layout uses the Quasar ISA/accelerator contract; NGG streamout consumes the Quasar capability policy. Same observable decisions, no clean-room or zero-ancestry claim.'
profile['cache_identity_reason'] = 'No key or flag layout changes. Equivalent decisions checked against actual prior assignments; cache UUID inherited. Device validation pending.'
destination.parent.mkdir(parents=True, exist_ok=False)
destination.write_text(json.dumps(profile,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps({'changed':len(changed),'added':len(added),'pinned':len(profile['repository_inputs_sha256'])}))
