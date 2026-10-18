import hashlib
import json
from pathlib import Path

root=Path(__file__).resolve().parents[2]
parent=root/'quasar/radv-integration/vendored-mesa-bcn-followup-20261017/source.json'
destination=root/'quasar/radv-integration/vendored-mesa-bcn-round3-20261017/source.json'
if destination.exists():raise SystemExit('Refusing to replace a pinned build profile')
profile=json.loads(parent.read_bytes())
sha=lambda data:hashlib.sha256(data).hexdigest()
canonical=lambda data:data if b'\0' in data else data.replace(b'\r\n',b'\n')
changed=[]
inherited=root/'quasar/radv-integration/vendored-mesa-bcn-round2-20261017/source.json'
inherited_inputs=json.loads(inherited.read_bytes())['repository_inputs_sha256']
earliest=root/'artifacts/bcn-round3-20261017/bc4-kernels02/results.json'
earliest_inputs=json.loads(earliest.read_bytes())['manifest']['sources_sha256']
inherited_changes=[]
for name,prior in profile['repository_inputs_sha256'].items():
    actual=sha(canonical((root/name).read_bytes()))
    if actual!=prior:
        if name=='quasar/shaders/quasar_bptc_decode.comp' and actual==inherited_inputs[name]:inherited_changes.append(name)
        elif name in ['quasar/shaders/bcn-storage-prototype.comp','quasar/include/quasar_astc_bc5.h','quasar/include/quasar_astc_experiment.h'] and sha((root/name).read_bytes())==earliest_inputs.get(name):inherited_changes.append(name)
        elif name!='quasar/shaders/quasar_rgtc_decode.comp':raise SystemExit('Unexpected source change: '+name)
        changed.append(name);profile['repository_inputs_sha256'][name]=actual
if sorted(set(changed)-set(inherited_changes))!=['quasar/shaders/quasar_rgtc_decode.comp']:raise SystemExit('Expected exactly one new runtime source change')
profile['profile']=destination.parent.name
profile['parent_profile']={'path':parent.relative_to(root).as_posix(),'sha256':sha(parent.read_bytes()),'changed_inputs':changed,'added_inputs':[]}
profile['inherited_round2_inputs']={'profile_sha256':sha(inherited.read_bytes()),'inputs':inherited_changes}
profile['start_of_round_evidence_sha256']=sha(earliest.read_bytes())
profile['radv_build_id_override']=sha(json.dumps(profile['repository_inputs_sha256'],sort_keys=True).encode())[:40]
destination.parent.mkdir(parents=True,exist_ok=False)
destination.write_text(json.dumps(profile,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps({'profile':str(destination),'build_id':profile['radv_build_id_override'],'changed':changed}))
