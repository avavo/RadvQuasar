import hashlib
import json
from pathlib import Path

root = Path(__file__).resolve().parents[2]
parent = root / 'quasar/radv-integration/vendored-mesa-r4-reengine-20261018/source.json'
destination = root / 'quasar/radv-integration/vendored-mesa-r4-re4-auto-20261018/source.json'
profile = json.loads(parent.read_bytes())
expected = {
    'mesa/src/amd/vulkan/radv_instance.c',
    'mesa/src/vulkan/runtime/vk_xclipse_reengine.c',
    'mesa/src/vulkan/runtime/vk_xclipse_reengine.h',
}
sha = lambda data: hashlib.sha256(data).hexdigest()
changed = set()
for name, prior in profile['repository_inputs_sha256'].items():
    data = (root / name).read_bytes()
    actual = sha(data if b'\0' in data else data.replace(b'\r\n', b'\n'))
    if actual != prior:
        if name not in expected:
            raise SystemExit('Unexpected source change: ' + name)
        changed.add(name)
        profile['repository_inputs_sha256'][name] = actual
if changed != expected:
    raise SystemExit('Missing expected changes: ' + repr(expected - changed))
profile['profile'] = destination.parent.name
profile['parent_profile'] = {
    'path': parent.relative_to(root).as_posix(),
    'sha256': sha(parent.read_bytes()),
    'changed_inputs': sorted(changed),
    'added_inputs': [],
}
profile['radv_build_id_inherited_from_parent'] = True
destination.parent.mkdir(parents=True, exist_ok=False)
destination.write_text(json.dumps(profile, indent=2) + '\n', encoding='utf-8', newline='\n')
print(destination)
