"""Pin the opt-in BC7 ASTC 8x8 build without replacing historical identities."""
import hashlib
import json
from pathlib import Path

root = Path(__file__).resolve().parents[2]
parent = root / 'quasar/radv-integration/vendored-mesa-port-policy-r7-20261019/source.json'
destination = root / 'quasar/radv-integration/vendored-mesa-bc7-astc8-20261019/source.json'
expected = {'mesa/src/amd/vulkan/radv_physical_device.c', 'mesa/src/amd/vulkan/radv_physical_device.h',
            'mesa/src/amd/vulkan/radv_formats.c', 'mesa/src/amd/vulkan/radv_image_view.c',
            'mesa/src/amd/vulkan/meson.build', 'quasar/include/quasar_bc_format.h',
            'quasar/src/quasar_meta_bc.c'}
added = {'quasar/include/quasar_astc_bc7_8x8.h', 'quasar/shaders/quasar_bc7_astc8.comp'}
profile = json.loads(parent.read_bytes())
digest = lambda data: hashlib.sha256(data if b'\0' in data else data.replace(b'\r\n', b'\n')).hexdigest()
changed = set()
for name, previous in profile['repository_inputs_sha256'].items():
    actual = digest((root / name).read_bytes())
    if actual != previous:
        assert name in expected, name
        changed.add(name)
        profile['repository_inputs_sha256'][name] = actual
assert changed == expected, expected - changed
for name in added:
    assert name not in profile['repository_inputs_sha256']
    profile['repository_inputs_sha256'][name] = digest((root / name).read_bytes())
profile['repository_inputs_sha256'] = dict(sorted(profile['repository_inputs_sha256'].items()))
profile['profile'] = destination.parent.name
profile['parent_profile'] = {'path': parent.relative_to(root).as_posix(),
    'sha256': hashlib.sha256(parent.read_bytes()).hexdigest(), 'changed_inputs': sorted(changed),
    'added_inputs': sorted(added)}
profile['derived_from'] = parent.parent.name
profile['changed_or_added_mesa_files'] = sorted(set(profile['changed_or_added_mesa_files']) |
    {name.removeprefix('mesa/') for name in changed if name.startswith('mesa/')})
profile['change'] = 'BC7 UNORM/sRGB to native ASTC 8x8 opt-in, cooperative 4-block decode, whole-carrier partial updates and matching mutable views. Default paths preserved.'
profile['cache_identity_reason'] = 'Default ABI and existing program keys unchanged; opt-in adds a separate UUID tag and appends new meta programs. No cache interchange claim for the opt-in.'
destination.parent.mkdir(parents=True, exist_ok=False)
destination.write_text(json.dumps(profile, indent=2) + '\n', encoding='utf-8', newline='\n')
print(json.dumps({'status': 'PASS', 'changed': len(changed), 'added': len(added),
                  'pinned': len(profile['repository_inputs_sha256'])}))
