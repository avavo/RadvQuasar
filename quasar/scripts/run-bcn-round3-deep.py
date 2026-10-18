from quasar_lab_device import required_adb_target
from pathlib import Path
import subprocess
import sys
import json
import re

root=Path(__file__).resolve().parents[2];folder=root/'artifacts/bcn-round3-20261017'
base=['--probe-directory',str(root/'quasar/build-bcn-round3-20261017/probe-bounded'),'--serial',required_adb_target()]
shared=[*base,'--case','bc7-astc','--case','bc7s-astc','--repeats','128']
recovery=json.loads((folder/'recovery-control01.json').read_bytes())
faults=subprocess.check_output(['C:/Users/usuario/Downloads/platform-tools/adb.exe','-s',required_adb_target(),'shell','cat /sys/kernel/gpu/gpu_info'],text=True)
observed={k:int(v) for k,v in re.findall(r'"(GHG_S|GTO_S|GPF_S|GCF_S|GRH_S|GRF_S)"\s*:\s*"(\d+)"',faults)}
if recovery['status']!='PASS' or observed!=recovery['after']:raise RuntimeError('Recovery control is stale or failed')
plan=[]
plan.append(['--output',str(folder/'bc7-4k-extra-bounded01'),*base,'--encoder','extra-selected','--case','bc7-astc','--performance-only','--performance-size','4096x4096','--repeats','8','--trials','3'])
for encoder,name,trials in [('extra-late64','bc7-late64-device01',1),('single5','bc7-single5-device01',1),('deferred','bc7-deferred-device01',3)]:
    plan.append(['--output',str(folder/name),*shared,'--encoder',encoder,'--trials',str(trials)])
plan.append(['--output',str(folder/'bc7-deferred-paired01'),*shared,'--encoder','paired-deferred','--performance-only','--trials','3'])
plan.append(['--output',str(folder/'bc7-deferred-seed01'),*shared,'--encoder','deferred','--seed','20261017','--smoke'])
for encoder,case,name in [('legacy','bc7-rgba8','bc7-4k-raw-bounded01'),('weight-direct','bc7-astc','bc7-4k-quality-bounded01'),('deferred','bc7-astc','bc7-4k-deferred01')]:
    plan.append(['--output',str(folder/name),*base,'--encoder',encoder,'--case',case,'--performance-only','--performance-size','4096x4096','--repeats','8','--trials','3'])
for args in plan:
    print('ROUND3_DEEP_STAGE',args[1],flush=True)
    subprocess.run([sys.executable,str(root/'quasar/scripts/run-bcn-storage-prototypes.py'),*args],check=True,cwd=root)
print('ROUND3_DEEP_COMPLETE',flush=True)
