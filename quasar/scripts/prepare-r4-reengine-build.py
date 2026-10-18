"""Pin the R4 + RE Engine FUSE marker source profile: BCN R4 plus vk_xclipse_reengine.

The shader compiler is untouched, so the RADV build ID (shader/pipeline cache identity) is
inherited from R4 on purpose: caches built with R4 stay valid.
"""
import hashlib
import json
from pathlib import Path

root = Path(__file__).resolve().parents[2]
parent = root / 'quasar/radv-integration/vendored-mesa-bcn-r4-20261017/source.json'
destination = root / 'quasar/radv-integration/vendored-mesa-r4-reengine-20261018/source.json'
if destination.exists():
    raise SystemExit('Refusing to replace a pinned build profile')
profile = json.loads(parent.read_bytes())
sha = lambda data: hashlib.sha256(data).hexdigest()
canonical = lambda data: data if b'\0' in data else data.replace(b'\r\n', b'\n')
expected = {'mesa/src/amd/vulkan/radv_device.c', 'mesa/src/vulkan/runtime/meson.build'}
added = ['mesa/src/vulkan/runtime/vk_xclipse_reengine.c', 'mesa/src/vulkan/runtime/vk_xclipse_reengine.h']
changed = []
for name, prior in profile['repository_inputs_sha256'].items():
    actual = sha(canonical((root / name).read_bytes()))
    if actual != prior:
        if name not in expected:
            raise SystemExit('Unexpected source change: ' + name)
        changed.append(name)
        profile['repository_inputs_sha256'][name] = actual
if set(changed) != expected:
    raise SystemExit('Missing expected change: ' + str(sorted(expected - set(changed))))
for name in added:
    if name in profile['repository_inputs_sha256']:
        raise SystemExit('Already pinned: ' + name)
    profile['repository_inputs_sha256'][name] = sha(canonical((root / name).read_bytes()))
profile['profile'] = destination.parent.name
profile['parent_profile'] = {'path': parent.relative_to(root).as_posix(), 'sha256': sha(parent.read_bytes()),
                             'changed_inputs': sorted(changed), 'added_inputs': added}
profile['radv_build_id_inherited_from_parent'] = True
destination.parent.mkdir(parents=True, exist_ok=False)
destination.write_text(json.dumps(profile, indent=2) + '\n', encoding='utf-8', newline='\n')
print(json.dumps({'profile': str(destination), 'build_id': profile['radv_build_id_override'],
                  'changed': sorted(changed), 'added': added}))
