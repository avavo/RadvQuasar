"""Pin the platform-adapter round without changing previous source profiles."""
import hashlib
import json
from pathlib import Path

root = Path(__file__).resolve().parents[2]
parent = root / 'quasar/radv-integration/vendored-mesa-port-policy-r3-20261019/source.json'
destination = root / 'quasar/radv-integration/vendored-mesa-port-policy-r4-20261019/source.json'
allowed = {
    'mesa/src/amd/common/ac_gpu_info.c',
    'mesa/src/amd/common/ac_linux_drm.c',
    'mesa/src/amd/vulkan/radv_android.c',
    'mesa/src/amd/vulkan/radv_cmd_buffer.c',
    'mesa/src/amd/vulkan/radv_device.c',
    'mesa/src/amd/vulkan/radv_physical_device.c',
    'mesa/src/amd/vulkan/radv_physical_device.h',
    'mesa/src/amd/vulkan/radv_shader.c',
    'mesa/src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c',
    'mesa/src/amd/vulkan/winsys/amdgpu/radv_amdgpu_winsys.c',
    'mesa/src/util/disk_cache_os.c',
    'mesa/src/vulkan/runtime/vk_fence.c',
    'mesa/src/vulkan/runtime/vk_semaphore.c',
    'quasar/include/quasar_cache_policy.h',
    'quasar/include/quasar_diagnostics.h',
    'quasar/include/quasar_memory_layout.h',
    'quasar/include/quasar_memory_pressure.h',
    'quasar/include/quasar_nir_raster.h',
    'quasar/include/quasar_options.h',
    'quasar/include/quasar_sync_policy.h',
    'quasar/src/quasar_cache_policy.c',
    'quasar/src/quasar_diagnostics.c',
    'quasar/src/quasar_nir_raster.c',
    'quasar/src/quasar_options.c',
    'quasar/src/quasar_sync_policy.c',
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
added = {'quasar/include/quasar_vk_sync.h', 'quasar/scripts/test-port-platform.py',
         'quasar/tests/port-platform-host.c.in', 'quasar/tests/raster-nir.c'}
for name in added:
    if name in profile['repository_inputs_sha256']: raise RuntimeError('Input already pinned: ' + name)
    profile['repository_inputs_sha256'][name] = digest((root / name).read_bytes())
profile['repository_inputs_sha256'] = dict(sorted(profile['repository_inputs_sha256'].items()))
profile['profile'] = destination.parent.name
profile['derived_from'] = parent.parent.name
profile['parent_profile'] = {'path': parent.relative_to(root).as_posix(),
    'sha256': hashlib.sha256(parent.read_bytes()).hexdigest(), 'changed_inputs': sorted(changed), 'added_inputs': sorted(added)}
profile['change'] = 'Platform adapters: bounded Android property access, build diagnostics, platform cache fingerprint/path, memory-budget reporting and auxiliary heap indices, external fence export, profiled Vulkan waits, BO residency and ordered NIR interface preparation. APIs, shader-cache layout and existing outputs retained.'
profile['cache_identity_reason'] = 'Cache input bytes and runtime policies are compared against the preceding profile; no shader defaults or compiler-key layout changed. Native UUID and raster/NIR comparisons are recorded separately.'
destination.parent.mkdir(parents=True, exist_ok=False)
destination.write_text(json.dumps(profile, indent=2) + '\n', encoding='utf-8', newline='\n')
print(json.dumps({'profile': destination.relative_to(root).as_posix(), 'changed_inputs': len(changed),
                  'added_inputs': len(added), 'pinned_inputs': len(profile['repository_inputs_sha256'])}))
