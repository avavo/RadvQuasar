"""Pin the port-policy refactor as a new profile, preserving the delivered parent identity."""
import hashlib
import json
from pathlib import Path

root = Path(__file__).resolve().parents[2]
parent = root / 'quasar/radv-integration/vendored-mesa-spiderman-alias-20261018/source.json'
destination = root / 'quasar/radv-integration/vendored-mesa-port-policy-20261019/source.json'
profile = json.loads(parent.read_bytes())
expected = {
    'mesa/src/amd/common/ac_cmdbuf.h',
    'mesa/src/amd/common/ac_gpu_info.c',
    'mesa/src/amd/common/ac_surface.c',
    'mesa/src/amd/vulkan/meta/radv_meta_clear.c',
    'mesa/src/amd/vulkan/radv_cmd_buffer.c',
    'quasar/include/quasar_gpu_policy.h',
    'quasar/include/quasar_register_policy.h',
}
added = {
    'quasar/include/quasar_linear_clear.h',
    'quasar/scripts/test-port-policy.py',
    'quasar/tests/port-linear-clear-harness.c.in',
    'quasar/tests/port-register-harness.c.in',
}

def digest(data):
    return hashlib.sha256(data if b'\0' in data else data.replace(b'\r\n', b'\n')).hexdigest()

changed = set()
for name, previous in profile['repository_inputs_sha256'].items():
    actual = digest((root / name).read_bytes())
    if actual != previous:
        if name not in expected:
            raise SystemExit('Unexpected source change: ' + name)
        changed.add(name)
        profile['repository_inputs_sha256'][name] = actual
if changed != expected:
    raise SystemExit('Missing expected changes: ' + repr(expected - changed))
for name in added:
    if name in profile['repository_inputs_sha256']:
        raise SystemExit('Input was not new: ' + name)
    profile['repository_inputs_sha256'][name] = digest((root / name).read_bytes())
profile['repository_inputs_sha256'] = dict(sorted(profile['repository_inputs_sha256'].items()))
profile['profile'] = destination.parent.name
profile['parent_profile'] = {
    'path': parent.relative_to(root).as_posix(),
    'sha256': hashlib.sha256(parent.read_bytes()).hexdigest(),
    'changed_inputs': sorted(changed),
    'added_inputs': sorted(added),
}
profile['derived_from'] = parent.parent.name
profile['change'] = 'Local PM4 register-index assembly, descriptor resource-level and CMASK/blend policies, compute program address packing, and a separately validated linear-clear planner. Public ABI, hardware constants, upstream headers and notices retained.'
profile['radv_build_id_inherited_from_parent'] = True
profile['cache_identity_reason'] = 'Shader inputs and compiler-info layout unchanged; policies preserve the previous emitted values. No cache UUID measurement is claimed without device validation.'
profile.pop('parent_delta', None)
profile.pop('parent_profile_sha256', None)
destination.parent.mkdir(parents=True, exist_ok=False)
destination.write_text(json.dumps(profile, indent=2) + '\n', encoding='utf-8', newline='\n')
print(json.dumps({'profile': str(destination.relative_to(root)), 'changed_inputs': len(changed),
                  'added_inputs': len(added), 'pinned_inputs': len(profile['repository_inputs_sha256'])}))
