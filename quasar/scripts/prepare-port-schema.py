"""Pin the final contract-schema round with the removed static export maps."""
import hashlib
import json
from pathlib import Path

root = Path(__file__).resolve().parents[2]
parent = root / 'quasar/radv-integration/vendored-mesa-port-policy-r6-20261019/source.json'
destination = root / 'quasar/radv-integration/vendored-mesa-port-policy-r7-20261019/source.json'
allowed = {
 'mesa/src/amd/common/ac_gpu_info.h', 'mesa/src/amd/common/ac_gpu_info.c',
 'mesa/src/amd/common/ac_descriptors.c', 'mesa/src/amd/common/ac_cmdbuf.c',
 'mesa/src/amd/vulkan/radv_buffer_view.c', 'mesa/src/amd/vulkan/radv_descriptors.h',
 'mesa/src/amd/vulkan/radv_cmd_buffer.c', 'mesa/src/amd/vulkan/radv_pipeline_graphics.c',
 'mesa/src/amd/vulkan/nir/radv_nir_lower_descriptors.c',
 'mesa/src/amd/vulkan/meta/radv_meta.h', 'mesa/src/amd/vulkan/radv_shader.h',
 'mesa/src/compiler/nir/nir.h', 'mesa/src/compiler/spirv/vtn_variables.c',
 'mesa/src/vulkan/meson.build',
 'quasar/include/quasar_register_policy.h', 'quasar/src/quasar_meta_bc.c',
 'quasar/src/quasar_nir_raster.c', 'quasar/tests/raster-nir.c',
}
removed = {'mesa/src/vulkan/vulkan-android.sym', 'mesa/src/vulkan/vulkan.sym'}
added = {'mesa/src/vulkan/vk_icd_map.py', 'quasar/include/quasar_shader_contract.h',
         'quasar/include/quasar_spirv_io.h', 'quasar/scripts/test-port-schema.py',
         'quasar/tests/port-schema-host.c.in'}
profile = json.loads(parent.read_bytes())
digest = lambda data: hashlib.sha256(data if b'\0' in data else data.replace(b'\r\n', b'\n')).hexdigest()
changed = set()
for name, old in list(profile['repository_inputs_sha256'].items()):
    if name in removed:
        assert not (root / name).exists()
        del profile['repository_inputs_sha256'][name]
        continue
    value = digest((root / name).read_bytes())
    if value != old:
        assert name in allowed, name
        changed.add(name)
        profile['repository_inputs_sha256'][name] = value
assert changed == allowed, allowed - changed
for name in added:
    assert name not in profile['repository_inputs_sha256']
    profile['repository_inputs_sha256'][name] = digest((root / name).read_bytes())
profile['repository_inputs_sha256'] = dict(sorted(profile['repository_inputs_sha256'].items()))
profile['removed_repository_inputs'] = sorted(set(profile['removed_repository_inputs']) | removed)
profile['upstream_absent'] = sorted(set(profile['upstream_absent']) | {name.removeprefix('mesa/') for name in removed})
profile['changed_or_added_mesa_files'] = sorted((set(profile['changed_or_added_mesa_files']) | {
    name.removeprefix('mesa/') for name in allowed | added if name.startswith('mesa/')}) - {
    name.removeprefix('mesa/') for name in removed})
profile['profile'] = destination.parent.name
profile['derived_from'] = parent.parent.name
profile['parent_profile'] = {'path': parent.relative_to(root).as_posix(),
    'sha256': hashlib.sha256(parent.read_bytes()).hexdigest(), 'changed_inputs': sorted(changed),
    'removed_inputs': sorted(removed), 'added_inputs': sorted(added)}
profile['change'] = 'Explicit Quasar descriptor/hardware/meta-key schema with preserved bytes; named color-register layouts; grouped SPIR-V stage rules and GS copy-input metadata; one export-map generator using existing canonical ICD lists. Namespace/representation changes are separate from implementation work and do not establish independent authorship.'
profile['cache_identity_reason'] = 'Compiler key 64 bytes, hardware key 8 bytes, meta key 12 bytes and NIR variable-data flag layout preserved. Meta namespace retains its numeric slot. Native cache UUID, exact BCn output and real NIR are validated separately.'
destination.parent.mkdir(parents=True, exist_ok=False)
destination.write_text(json.dumps(profile, indent=2) + '\n', encoding='utf-8', newline='\n')
print(json.dumps({'changed': len(changed), 'removed': len(removed), 'added': len(added),
    'pinned': len(profile['repository_inputs_sha256'])}))
