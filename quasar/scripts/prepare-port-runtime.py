"""Pin the runtime consolidation while retaining earlier source manifests."""
import hashlib
import json
from pathlib import Path

root = Path(__file__).resolve().parents[2]
parent = root / 'quasar/radv-integration/vendored-mesa-port-policy-r5-20261019/source.json'
destination = root / 'quasar/radv-integration/vendored-mesa-port-policy-r6-20261019/source.json'
allowed = {
    'mesa/src/amd/addrlib/src/amdgpu_asic_addr.h',
    'mesa/src/amd/common/ac_gpu_info.c', 'mesa/src/amd/common/ac_gpu_info.h',
    'mesa/src/amd/common/ac_descriptors.c', 'mesa/src/amd/common/ac_cmdbuf.c',
    'mesa/src/amd/common/ac_linux_drm.c',
    'mesa/src/amd/compiler/instruction_selection/aco_select_nir.cpp',
    'mesa/src/amd/vulkan/radv_android.c', 'mesa/src/amd/vulkan/radv_buffer_view.c',
    'mesa/src/amd/vulkan/radv_cmd_buffer.c', 'mesa/src/amd/vulkan/radv_descriptors.h',
    'mesa/src/amd/vulkan/radv_pipeline_graphics.c', 'mesa/src/amd/vulkan/radv_queue.c',
    'mesa/src/amd/vulkan/radv_radeon_winsys.h',
    'mesa/src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c',
    'mesa/src/amd/vulkan/winsys/amdgpu/radv_amdgpu_cs.c',
    'mesa/src/util/os_misc.c', 'mesa/src/util/u_gralloc/meson.build',
    'mesa/src/util/u_gralloc/u_gralloc_fallback.c',
    'mesa/src/vulkan/runtime/vk_android.c',
    'quasar/include/quasar_device_contract.h',
    'quasar/scripts/test-port-identity.py', 'quasar/scripts/test-port-integration.py',
}
profile = json.loads(parent.read_bytes())
digest = lambda data: hashlib.sha256(data if b'\0' in data else data.replace(b'\r\n', b'\n')).hexdigest()
changed = set()
for name, old in profile['repository_inputs_sha256'].items():
    actual = digest((root / name).read_bytes())
    if actual != old:
        if name not in allowed: raise RuntimeError('Unexpected change: ' + name)
        changed.add(name)
        profile['repository_inputs_sha256'][name] = actual
assert changed == allowed, allowed - changed
added = {'quasar/scripts/test-port-runtime.py'}
for name in added:
    assert name not in profile['repository_inputs_sha256']
    profile['repository_inputs_sha256'][name] = digest((root / name).read_bytes())
profile['repository_inputs_sha256'] = dict(sorted(profile['repository_inputs_sha256'].items()))
profile['profile'] = destination.parent.name
profile['derived_from'] = parent.parent.name
profile['parent_profile'] = {'path': parent.relative_to(root).as_posix(),
    'sha256': hashlib.sha256(parent.read_bytes()).hexdigest(),
    'changed_inputs': sorted(changed), 'added_inputs': sorted(added)}
profile['change'] = 'One compiler-owned descriptor generation without a duplicate radeon_info field; Android frame accounting consolidated in the common release entrypoint; redundant option wrapper removed; SGPU kernel family owned by the Quasar platform contract. Redundant dependencies/comments and gralloc feature namespace cleaned separately.'
profile['cache_identity_reason'] = 'The 64-byte compiler key and its descriptor enum offset are unchanged. All consumers read the same compiler-owned value. Cache UUID and exact native output are validated separately.'
destination.parent.mkdir(parents=True, exist_ok=False)
destination.write_text(json.dumps(profile, indent=2) + '\n', encoding='utf-8', newline='\n')
print(json.dumps({'profile': destination.relative_to(root).as_posix(), 'changed_inputs': len(changed),
    'added_inputs': len(added), 'pinned_inputs': len(profile['repository_inputs_sha256'])}))
