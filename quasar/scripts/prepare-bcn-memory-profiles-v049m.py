"""Pin the source inputs and cache identity for the Quasar v0.4.9M build."""
import hashlib
import json
from pathlib import Path

root = Path(__file__).resolve().parents[2]
parent = root / 'quasar/radv-integration/vendored-mesa-v049l/source.json'
destination = root / 'quasar/radv-integration/vendored-mesa-v049m/source.json'
if destination.exists():
    raise SystemExit(f'Refusing to replace pinned profile: {destination}')

sha = lambda data: hashlib.sha256(data).hexdigest()
canonical = lambda data: data if b'\0' in data else data.replace(b'\r\n', b'\n')
profile = json.loads(parent.read_bytes())
inputs = profile['repository_inputs_sha256']
changed = []
for name, previous in list(inputs.items()):
    actual = sha(canonical((root / name).read_bytes()))
    if actual != previous:
        changed.append(name)
        inputs[name] = actual

added = []
for directory in ('quasar/include', 'quasar/src', 'quasar/shaders'):
    for path in sorted((root / directory).rglob('*')):
        if path.is_file():
            name = path.relative_to(root).as_posix()
            if name not in inputs:
                added.append(name)
            inputs[name] = sha(canonical(path.read_bytes()))

explicit_inputs = (
    'quasar/bcn-selector/selector.c',
    'quasar/scripts/package-bcnshim.py',
    'quasar/scripts/test-bc7-default-policy.py',
    'quasar/scripts/test-bcn-selector-policy.py',
    'quasar/scripts/prepare-bcn-memory-profiles-v049m.py',
    'quasar/docs/bcn-memory-profiles.md',
    'quasar/radv-integration/bcnshim-1.0.12/INTEGRACAO.md',
    'quasar/radv-integration/bcnshim-1.0.12/ATTACHED-PAYLOAD.md',
)
for name in explicit_inputs:
    actual = sha(canonical((root / name).read_bytes()))
    if name not in inputs:
        added.append(name)
    elif inputs[name] != actual and name not in changed:
        changed.append(name)
    inputs[name] = actual

inputs = dict(sorted(inputs.items()))
profile['repository_inputs_sha256'] = inputs
profile['profile'] = destination.parent.name
profile['parent_profile'] = {
    'path': parent.relative_to(root).as_posix(),
    'sha256': sha(parent.read_bytes()),
    'changed_inputs': sorted(changed),
    'added_inputs': sorted(added),
}
profile['release'] = 'Quasar v0.4.9M'
profile['radv_build_id_override'] = sha(json.dumps(inputs, sort_keys=True).encode())[:40]
profile['external_binary_payloads'] = [{
    'name': 'BCnShim v1.0.12 user attachment payload/vulkan.samsung.so',
    'bytes': 3356456,
    'sha256': 'f6d7551e3578bf8a5a0e1f9a84d3e1060a52bc6a3b6f88ded8b1b3a632353780',
    'attachment_sha256': '92518d199784c803a47b1e091a06be1c90f443a108fb2f5f1cf9967190bfdccb',
    'device_tested': False,
}]
destination.parent.mkdir(parents=True, exist_ok=False)
destination.write_text(json.dumps(profile, indent=2) + '\n', encoding='utf-8', newline='\n')
print(json.dumps({'profile': destination.relative_to(root).as_posix(),
                  'build_id': profile['radv_build_id_override'],
                  'changed': sorted(changed), 'added': sorted(set(added)),
                  'pinned_inputs': len(inputs)}, ensure_ascii=False))
