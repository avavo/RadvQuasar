"""Pin the third port-policy round while preserving the validated second-round profile."""
import hashlib
import json
from pathlib import Path

root = Path(__file__).resolve().parents[2]
parent = root / 'quasar/radv-integration/vendored-mesa-port-policy-r2-20261019/source.json'
destination = root / 'quasar/radv-integration/vendored-mesa-port-policy-r3-20261019/source.json'
profile = json.loads(parent.read_bytes())
expected = {
    'mesa/include/android_stub/sync/sync.h', 'mesa/src/amd/common/ac_cmdbuf.c',
    'mesa/src/amd/vulkan/radv_queue.c', 'mesa/src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c',
    'mesa/src/amd/vulkan/winsys/amdgpu/radv_amdgpu_cs.c', 'mesa/src/amd/vulkan/radv_formats.c',
    'mesa/src/amd/vulkan/radv_formats.h', 'mesa/src/amd/vulkan/radv_image.c',
    'mesa/src/amd/vulkan/radv_image_view.c', 'mesa/src/amd/vulkan/meta/radv_meta_copy.c',
    'mesa/src/amd/vulkan/radv_cmd_buffer.c', 'quasar/include/quasar_register_policy.h',
    'quasar/include/quasar_bc_format.h',
}
added = {'quasar/scripts/test-port-routing.py', 'quasar/tests/port-routing-host.c.in'}
digest = lambda data: hashlib.sha256(data if b'\0' in data else data.replace(b'\r\n', b'\n')).hexdigest()
changed = set()
for name, previous in profile['repository_inputs_sha256'].items():
    actual = digest((root / name).read_bytes())
    if actual != previous:
        if name not in expected: raise SystemExit('Unexpected source change: ' + name)
        changed.add(name)
        profile['repository_inputs_sha256'][name] = actual
if changed != expected: raise SystemExit('Missing expected changes: ' + repr(expected - changed))
for name in added:
    assert name not in profile['repository_inputs_sha256']
    profile['repository_inputs_sha256'][name] = digest((root / name).read_bytes())
profile['repository_inputs_sha256'] = dict(sorted(profile['repository_inputs_sha256'].items()))
profile['profile'] = destination.parent.name
profile['parent_profile'] = {'path': parent.relative_to(root).as_posix(),
    'sha256': hashlib.sha256(parent.read_bytes()).hexdigest(), 'changed_inputs': sorted(changed), 'added_inputs': sorted(added)}
profile['derived_from'] = parent.parent.name
profile['change'] = 'Third port-policy round: one canonical Android sync header, unused Android dependencies removed, shared decoder routing for emulated images/copies, paired view descriptors and GS register selection. Canonical third-party notices, ABI and emitted values preserved.'
profile['cache_identity_reason'] = 'No shader inputs or compiler-info layout changed; runtime selection and packet emission are checked against the preceding build. Native UUID comparison is separate.'
destination.parent.mkdir(parents=True, exist_ok=False)
destination.write_text(json.dumps(profile, indent=2) + '\n', encoding='utf-8', newline='\n')
print(json.dumps({'profile': destination.relative_to(root).as_posix(), 'changed_inputs': len(changed),
                  'added_inputs': len(added), 'pinned_inputs': len(profile['repository_inputs_sha256'])}))
