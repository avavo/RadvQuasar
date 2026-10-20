"""Pin the PM4 routing, shared geometry contract, DCC gate and unused-macro removal."""
import hashlib
import json
from pathlib import Path
root=Path(__file__).resolve().parents[2]
parent=root/'quasar/radv-integration/vendored-mesa-port-residuals-20261019/source.json'
destination=root/'quasar/radv-integration/vendored-mesa-port-contract-r9-20261019/source.json'
expected={'mesa/src/amd/common/ac_gpu_info.c','mesa/src/amd/common/ac_pm4.c',
    'mesa/src/amd/vulkan/radv_cmd_buffer.c','mesa/src/amd/vulkan/radv_image.c',
    'mesa/src/amd/vulkan/radv_pipeline_graphics.c','mesa/src/amd/vulkan/radv_query.c',
    'mesa/src/amd/vulkan/radv_queue.c','mesa/src/amd/vulkan/radv_shader_args.c',
    'quasar/include/quasar_gpu_policy.h','quasar/include/quasar_register_policy.h'}
added={'quasar/scripts/test-port-contract-r9.py'}
profile=json.loads(parent.read_bytes())
digest=lambda data:hashlib.sha256(data if b'\0' in data else data.replace(b'\r\n',b'\n')).hexdigest()
changed=set()
for name,prior in list(profile['repository_inputs_sha256'].items()):
    actual=digest((root/name).read_bytes())
    if actual!=prior:
        assert name in expected,name
        changed.add(name);profile['repository_inputs_sha256'][name]=actual
assert changed==expected,expected-changed
for name in added:
    assert name not in profile['repository_inputs_sha256']
    profile['repository_inputs_sha256'][name]=digest((root/name).read_bytes())
profile['repository_inputs_sha256']=dict(sorted(profile['repository_inputs_sha256'].items()))
profile['profile']=destination.parent.name
profile['derived_from']=parent.parent.name
profile['parent_profile']={'path':parent.relative_to(root).as_posix(),'sha256':hashlib.sha256(parent.read_bytes()).hexdigest(),
    'changed_inputs':sorted(changed),'added_inputs':sorted(added)}
profile['change']='Quasar PM4 preamble routing through opcode/window descriptors; one geometry-generation contract for eleven stage/query/streamout/ring decisions; explicit DCC-MSAA capability; two unused revision macros removed. Known behavior and attribution retained.'
profile['cache_identity_reason']='No key layouts, program indices, shaders or defaults change; inherited cache identity. Real prior/current host function comparisons pass. Device validation pending.'
destination.parent.mkdir(parents=True,exist_ok=False)
destination.write_text(json.dumps(profile,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps({'changed':len(changed),'added':len(added),'pinned':len(profile['repository_inputs_sha256'])}))
