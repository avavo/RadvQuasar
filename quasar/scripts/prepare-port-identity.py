"""Pin the identity closure without changing previous source profiles."""
import hashlib
import json
from pathlib import Path

root = Path(__file__).resolve().parents[2]
parent = root / 'quasar/radv-integration/vendored-mesa-port-policy-r4-20261019/source.json'
destination = root / 'quasar/radv-integration/vendored-mesa-port-policy-r5-20261019/source.json'
allowed = {
    'mesa/src/amd/common/ac_gpu_info.c',
    'mesa/src/amd/common/ac_gpu_info.h',
    'mesa/src/amd/common/ac_linux_drm.h',
    'mesa/src/amd/common/amd_family.c',
    'mesa/src/amd/vulkan/nir/radv_nir_lower_descriptors.c',
    'mesa/src/amd/vulkan/radv_formats.c',
    'mesa/src/amd/vulkan/radv_formats.h',
    'mesa/src/amd/vulkan/radv_physical_device.c',
    'mesa/src/amd/vulkan/radv_physical_device.h',
    'mesa/src/amd/vulkan/radv_shader.h',
    'mesa/src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.h',
    'quasar/include/quasar_cache_policy.h',
    'quasar/include/quasar_device_contract.h',
    'quasar/src/quasar_cache_policy.c',
    'quasar/tests/port-platform-host.c.in',
}

profile = json.loads(parent.read_bytes())
digest = lambda data: hashlib.sha256(data if b'\0' in data else data.replace(b'\r\n', b'\n')).hexdigest()
changed = set()
for name, old in profile['repository_inputs_sha256'].items():
    actual = digest((root / name).read_bytes())
    if actual != old:
        if name not in allowed: raise RuntimeError('Unexpected source change: ' + name)
        changed.add(name)
        profile['repository_inputs_sha256'][name] = actual
if changed != allowed: raise RuntimeError('Missing expected changes: ' + repr(allowed - changed))
added = {'quasar/scripts/test-port-identity.py'}
for name in added:
    if name in profile['repository_inputs_sha256']: raise RuntimeError('Input already pinned: ' + name)
    profile['repository_inputs_sha256'][name] = digest((root / name).read_bytes())
profile['repository_inputs_sha256'] = dict(sorted(profile['repository_inputs_sha256'].items()))
profile['profile'] = destination.parent.name
profile['derived_from'] = parent.parent.name
profile['parent_profile'] = {'path': parent.relative_to(root).as_posix(),
    'sha256': hashlib.sha256(parent.read_bytes()).hexdigest(), 'changed_inputs': sorted(changed), 'added_inputs': sorted(added)}
profile['change'] = 'Identity closure: one canonical model enum with preserved 0/3/8 ABI, normalized IP family policy, compiler-owned descriptor metadata, merged equivalent processor targets, unused native-ETC2 state removed and shared module lookup. Stale comments removed; required SDK and Vulkan identifiers retained.'
profile['cache_identity_reason'] = 'Compiler-key size and descriptor offset remain fixed; model IDs and selected processor targets match. Shader defaults and policy bytes are unchanged; native UUID/output comparisons are separate.'

destination.parent.mkdir(parents=True, exist_ok=False)
destination.write_text(json.dumps(profile, indent=2) + '\n', encoding='utf-8', newline='\n')
print(json.dumps({'profile': destination.relative_to(root).as_posix(), 'changed_inputs': len(changed),
                  'added_inputs': len(added), 'pinned_inputs': len(profile['repository_inputs_sha256'])}))
