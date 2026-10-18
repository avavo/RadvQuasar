import hashlib
import json
from pathlib import Path

root=Path(__file__).resolve().parents[2]
parent=root/'quasar/radv-integration/vendored-mesa-v045-20261017/source.json'
destination=root/'quasar/radv-integration/vendored-mesa-bcn-round2-20261017/source.json'
if destination.exists():raise SystemExit('Refusing to replace a pinned build profile')
profile=json.loads(parent.read_bytes())
sha=lambda data:hashlib.sha256(data).hexdigest()
canonical=lambda data:data if b'\0' in data else data.replace(b'\r\n',b'\n')
allowed={'mesa/src/amd/vulkan/meson.build','quasar/src/quasar_meta_bc.c',
         'quasar/shaders/quasar_bptc_decode.comp','quasar/shaders/quasar_bc_carrier.comp','quasar/shaders/quasar_rgtc_decode.comp'}
changed=[]
for name,prior in profile['repository_inputs_sha256'].items():
    actual=sha(canonical((root/name).read_bytes()))
    if actual!=prior:
        if name not in allowed:raise SystemExit('Unexpected source change: '+name)
        changed.append(name)
        profile['repository_inputs_sha256'][name]=actual
added=[]
for directory in ['quasar/include','quasar/src','quasar/shaders']:
    for path in sorted((root/directory).rglob('*')):
        if path.is_file():
            name=path.relative_to(root).as_posix()
            if name not in profile['repository_inputs_sha256']:added.append(name)
            profile['repository_inputs_sha256'][name]=sha(canonical(path.read_bytes()))
profile['profile']=destination.parent.name
profile['parent_profile']={'path':parent.relative_to(root).as_posix(),'sha256':sha(parent.read_bytes()),
                           'changed_inputs':sorted(changed),'added_inputs':added}
profile['radv_build_id_override']=sha(json.dumps(profile['repository_inputs_sha256'],sort_keys=True).encode())[:40]
for name in changed:
    if name.startswith('mesa/') and name[5:] not in profile['changed_or_added_mesa_files']:
        profile['changed_or_added_mesa_files'].append(name[5:])
destination.parent.mkdir(parents=True,exist_ok=False)
destination.write_text(json.dumps(profile,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps({'profile':str(destination),'build_id':profile['radv_build_id_override'],'changed':changed,'added':added}),flush=True)
