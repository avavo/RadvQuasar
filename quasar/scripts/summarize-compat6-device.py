import hashlib
import json
from pathlib import Path
import re

root=Path(__file__).resolve().parents[2]
folder=root/'data/devices/SM-S926B/2026-10-13-compat6-device'
driver=root/'quasar/build-compat6-20261013/vulkan.compat6-r2.so'
digest=hashlib.sha256(driver.read_bytes()).hexdigest()
tags=['mesh','rgb','rgb-host','occlusion','pvrtc-0','pvrtc-1','pvrtc-2','pvrtc-3','android-release']
records={}
for tag in tags:
    path=folder/('final-'+tag+'.json'); record=json.loads(path.read_text());log=path.with_suffix('.log').read_text()
    if record['exit_code'] or not record['counters_stable'] or record['driver_sha256']!=digest:
        raise ValueError('Final driver execution not passed: '+tag)
    if 'probe=PASS' not in log or 'result=FAIL' in log or 'probe=FAIL' in log:
        raise ValueError('Probe did not report success: '+tag)
    records[tag]={'status':'PASS','record_sha256':hashlib.sha256(path.read_bytes()).hexdigest(),
        'log_sha256':hashlib.sha256(path.with_suffix('.log').read_bytes()).hexdigest()}
audit=json.loads((folder/'final-audit.json').read_text());text=(folder/'final-audit.log').read_text()
if audit['driver_sha256']!=digest or audit['exit_code'] or not audit['counters_stable'] or 'compat_mesh mesh=1 task=0' not in text:
    raise ValueError('Final advertised mesh/task policy differs')
result={'status':'GPU_TARGETED_PASS_KNOWN_SCENE_ISSUES','driver_sha256':digest,'gpu_tested_this_binary':True,
    'mesh_shader':True,'task_shader':False,'dx12_ultimate_certified':False,'game_tested_this_binary':False,
    'executions':records,'stock_srgb_reference':json.loads((folder/'srgb-reference-comparison.json').read_text()),
    'known_issues':['Faux Pipeline Barriers scene shows colored artifacts on the preceding Compat 6 binary; cause unresolved.',
        'Faux comparison of preceding Compat 6 reports 15 percent slower across comparable scenes; final R2 benchmark pending.',
        'Task shader gang submission rejected by SGPU with EINVAL; taskShader is disabled.',
        '17 optional unsupported features and PVRTC2 remain unavailable.'],
    'failed_experiments_retained':['mesh-r2-fault-inspected.json','mesh-mode1-fault-inspected.json','task-generated.json'],
    'fault_counters_note':'Earlier candidates incremented GHG_S and GTO_S from 0 to 2. Final binary targeted probes left both at 2; do not report zero faults for the session.'}
(folder/'validation.json').write_text(json.dumps(result,indent=2)+'\n')
print('compat6_final_targeted_validation=PASS executions='+str(len(records))+' driver_sha256='+digest)
