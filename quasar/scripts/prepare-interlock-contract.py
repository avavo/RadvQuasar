"""Pin the opt-in hybrid POPS protocol experiment and its coherent contract probe."""
import hashlib
import json
from pathlib import Path

root = Path(__file__).resolve().parents[2]
parent = root / 'quasar/radv-integration/vendored-mesa-astc-opt-20261019/source.json'
destination = root / 'quasar/radv-integration/vendored-mesa-interlock-contract-20261020/source.json'
expected = {
    'mesa/src/amd/compiler/aco_ir.cpp',
    'mesa/src/amd/compiler/aco_ir.h',
    'mesa/src/amd/compiler/aco_lower_to_hw_instr.cpp',
    'mesa/src/amd/compiler/instruction_selection/aco_select_nir_intrinsics.cpp',
    'mesa/src/amd/vulkan/radv_physical_device.c',
}
added = {
    'quasar/tools/vk-interlock-contract-probe.c',
    'quasar/tests/graphics/scenes/pops-order.frag',
    'quasar/tests/graphics/scenes/pops-order.vert',
    'quasar/scripts/prepare-interlock-contract.py',
    'quasar/scripts/compare-stability-memory.py',
}
profile = json.loads(parent.read_bytes())
digest = lambda data: hashlib.sha256(data if b'\0' in data else data.replace(b'\r\n', b'\n')).hexdigest()
changed = set()
for name, old in profile['repository_inputs_sha256'].items():
    actual = digest((root / name).read_bytes())
    if actual != old:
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
profile['parent_profile'] = {
    'path': parent.relative_to(root).as_posix(),
    'sha256': hashlib.sha256(parent.read_bytes()).hexdigest(),
    'changed_inputs': sorted(changed), 'added_inputs': sorted(added),
}
profile['change'] = 'Experimental Xclipse hybrid POPS collision-wave protocol, available only with the existing RADV_XCLIPSE_POPS opt-in. A coherent ordered pixel contract must pass before default promotion. Non-interlock shaders and BCn selection defaults are unchanged.'
profile['cache_identity_reason'] = 'New quasar940-pops-collision-v2 tag only when Xclipse POPS is enabled. Default and BCn mode cache tags are inherited.'
destination.parent.mkdir(parents=True, exist_ok=False)
destination.write_text(json.dumps(profile, indent=2) + '\n', encoding='utf-8', newline='\n')
print(json.dumps({'status': 'PASS', 'changed': len(changed), 'added': len(added), 'pinned': len(profile['repository_inputs_sha256'])}))
