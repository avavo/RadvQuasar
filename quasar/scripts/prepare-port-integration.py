"""Pin the second port-policy round without replacing the validated first-round profile."""
import hashlib
import json
from pathlib import Path

root = Path(__file__).resolve().parents[2]
parent = root / 'quasar/radv-integration/vendored-mesa-port-policy-20261019/source.json'
destination = root / 'quasar/radv-integration/vendored-mesa-port-policy-r2-20261019/source.json'
profile = json.loads(parent.read_bytes())
expected = {
    'quasar/include/quasar_device_contract.h', 'quasar/include/quasar_gpu_policy.h',
    'quasar/include/quasar_bo_pool.h', 'quasar/include/quasar_cache_policy.h',
    'mesa/src/amd/common/ac_gpu_info.c', 'mesa/src/amd/vulkan/radv_physical_device.c',
    'mesa/src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c', 'mesa/src/util/disk_cache_os.c',
}
added = {'quasar/scripts/test-port-integration.py', 'quasar/tests/port-integration-host.c.in'}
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
    assert name not in profile['repository_inputs_sha256']
    profile['repository_inputs_sha256'][name] = digest((root / name).read_bytes())
profile['repository_inputs_sha256'] = dict(sorted(profile['repository_inputs_sha256'].items()))
profile['profile'] = destination.parent.name
profile['parent_profile'] = {'path': parent.relative_to(root).as_posix(),
    'sha256': hashlib.sha256(parent.read_bytes()).hexdigest(), 'changed_inputs': sorted(changed), 'added_inputs': sorted(added)}
profile['derived_from'] = parent.parent.name
profile['change'] = 'Second port-policy round: DRM admission, chip-family compatibility, texture/geometry capabilities, tiling override, shared BO cache eligibility and import ownership, and shader-cache defaults in local Quasar modules. Protocol values and existing advertised behavior preserved.'
profile['cache_identity_reason'] = 'Compiler-info layout and shader inputs unchanged; capabilities preserve their existing values. Native UUID comparison is recorded separately.'
destination.parent.mkdir(parents=True, exist_ok=False)
destination.write_text(json.dumps(profile, indent=2) + '\n', encoding='utf-8', newline='\n')
print(json.dumps({'profile': destination.relative_to(root).as_posix(), 'changed_inputs': len(changed),
                  'added_inputs': len(added), 'pinned_inputs': len(profile['repository_inputs_sha256'])}))
