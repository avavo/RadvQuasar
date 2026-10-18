from quasar_lab_device import required_adb_target
from pathlib import Path
import subprocess
import sys
import argparse
import json

root=Path(__file__).resolve().parents[2];folder=root/'artifacts/bcn-round3-20261017'
p=argparse.ArgumentParser();p.add_argument('--resume',action='store_true');a=p.parse_args()
shared=['--probe-directory',str(root/'quasar/build-bcn-round3-20261017/probe-bounded'),'--serial',required_adb_target()]
large=shared
plan=[('run-bc4-round3.py',['--name','bc4-large01','--paired','--large'])]
for encoder,name,trials in [('extra2','bc7-extra2-device01',3),('extra-selected','bc7-extra-selected-device01',3),('extra6','bc7-extra6-device01',1)]:
    plan.append(('run-bcn-storage-prototypes.py',['--output',str(folder/name),*shared,'--encoder',encoder,'--case','bc7-astc','--case','bc7s-astc','--repeats','128','--trials',str(trials)]))
for encoder,case,name in [('legacy','bc7-rgba8','bc7-4k-raw01'),('cooperative','bc7-astc','bc7-4k-fast01'),('weight-direct','bc7-astc','bc7-4k-quality01'),('extra-selected','bc7-astc','bc7-4k-extra01')]:
    plan.append(('run-bcn-storage-prototypes.py',['--output',str(folder/name),*large,'--encoder',encoder,'--case',case,'--performance-only','--performance-size','4096x4096','--repeats','8','--trials','3']))
for script,args in plan:
    output=folder/args[1] if script=='run-bc4-round3.py' else Path(args[1])
    if a.resume and (output/'results.json').exists():
        previous=json.loads((output/'results.json').read_bytes())
        if previous['status'].startswith('COMPLETE'):continue
        if (output/'classification.json').exists():
            classification=json.loads((output/'classification.json').read_bytes())
            if classification['status']=='REJECTED_GPU_TIMEOUT':
                print('PREVIOUSLY_REJECTED_DATASET',output,flush=True);continue
        raise RuntimeError('Dataset requires explicit recovery: '+str(output))
    print('ROUND3_EXPANDED_STAGE',script,args[1],flush=True)
    subprocess.run([sys.executable,str(root/'quasar/scripts'/script),*args],check=True,cwd=root)
print('ROUND3_EXPANDED_COMPLETE',flush=True)
