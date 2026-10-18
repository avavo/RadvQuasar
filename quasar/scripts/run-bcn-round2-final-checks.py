from quasar_lab_device import required_adb_target
from pathlib import Path
import subprocess
import sys

root=Path(__file__).resolve().parents[2]
common=['--serial',required_adb_target()]
storage=['--probe-directory',str(root/'quasar/build-bcn-round2-20261017/probe'),*common]
folder=root/'artifacts/bcn-round2-20261017'
plan=[
    ('run-bcn-storage-prototypes.py',['--output',str(folder/'bc5-fast8-paired01'),*storage,'--encoder','paired-fast8','--case','bc5-astc','--performance-only','--repeats','128']),
    ('run-bcn-round2-direct.py',['--output',str(folder/'bc6-paired01'),*common,'--codec','bc6u-split','--codec','bc6s-split','--kernels','1','--compare','--repeats','128']),
    ('run-bcn-round2-direct.py',['--output',str(folder/'bc6-memory01'),*common,'--codec','bc6u-split','--codec','bc6s-split','--kernels','1,4','--stage','memory']),
    ('run-bcn-storage-prototypes.py',['--output',str(folder/'bc5-fast8-seed01'),*storage,'--encoder','fast8','--case','bc5-astc','--seed','20261017','--smoke']),
    ('run-bcn-storage-prototypes.py',['--output',str(folder/'bc7-round2-seed01'),*storage,'--encoder','round2','--case','bc7-astc','--case','bc7s-astc','--seed','20261017','--smoke']),
]
for script,args in plan:
    print('ROUND2_FINAL_STAGE',script,args[1],flush=True)
    subprocess.run([sys.executable,str(root/'quasar/scripts'/script),*args],check=True,cwd=root)
print('ROUND2_FINAL_CHECKS_COMPLETE',flush=True)
