from quasar_lab_device import required_adb_target, required_device_serial
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess
import time
import argparse
p=argparse.ArgumentParser();p.add_argument('--name',default='bc4-kernels01');p.add_argument('--paired',action='store_true');p.add_argument('--large',action='store_true');a=p.parse_args()
root=Path(__file__).resolve().parents[2];probe=root/'quasar/build-bcn-round3-20261017/probe'
folder=root/'artifacts/bcn-round3-20261017'/a.name;folder.mkdir(parents=True,exist_ok=False)
adb=['C:/Users/usuario/Downloads/platform-tools/adb.exe','-s',required_adb_target()];remote='/data/local/tmp/quasar-bc4-round3'
driver=root/'quasar/build-v045-20261017/vulkan.quasar.so';sha=lambda d:hashlib.sha256(d).hexdigest()
def shell(cmd):return subprocess.check_output([*adb,'shell',cmd],timeout=30).decode(errors='replace')
def state():
    names=shell('ps -A -o NAME').splitlines()
    if any('eden_emulator' in v or 'vk-bc' in v or v.startswith(('com.winlator','com.faux.vktest')) for v in names):raise RuntimeError('Another graphics workload is active')
    battery=re.search(r'^\s*temperature:\s*(\d+)',shell('dumpsys battery'),re.M)
    faults={k:int(v) for k,v in re.findall(r'"(GHG_S|GTO_S|GPF_S|GCF_S|GRH_S|GRF_S)"\s*:\s*"(\d+)"',shell('cat /sys/kernel/gpu/gpu_info'))}
    if not battery or len(faults)!=6:raise RuntimeError('Missing counters')
    return {'battery_c':int(battery[1])/10,'faults':faults,'time_unix':time.time()}
manifest=json.loads((probe/'build-manifest.json').read_text());result={'status':'RUNNING','manifest':manifest,'driver_sha256':sha(driver.read_bytes()),'temperature_pause':False,'games_tested':False,'runs':[]}
def save():(folder/'results.json').write_text(json.dumps(result,indent=2)+'\n')
try:
    if shell('getprop ro.serialno').strip()!=required_device_serial():raise RuntimeError('Wrong device')
    result['initial']=state();save();shell('mkdir -p '+remote)
    for local,name in [(driver,'candidate.so')]+[(probe/n,n) for n in manifest['outputs'] if n.startswith('bc4-') or n=='vk-bc4-round3']:
        subprocess.run([*adb,'push',str(local),remote+'/'+name],check=True,capture_output=True,timeout=30)
        if shell('sha256sum '+shlex.quote(remote+'/'+name)).split()[0]!=sha(local.read_bytes()):raise RuntimeError('Transfer differs')
    shell('chmod 700 '+remote+'/vk-bc4-round3')
    plan=[(1024,1024,'exhaustive',0),(257,129,'random',0),(1,1,'tiny',0)]+[(512,512,'random',i) for i in range(1,4)]
    if a.large:plan=[(4096,4096,'random',i) for i in range(1,4)]
    for w,h,pattern,trial in plan:
        for sign in ['unsigned','signed']:
            name=f'{sign}-{w}x{h}-{pattern}-{trial}';before=state()
            cmd=['timeout','-s','KILL','60','env','MESA_SHADER_CACHE_DISABLE=true','RADV_XCLIPSE_ADPF=0','QUASAR_LOG=0','QUASAR_DIAG=0','QUASAR_BCN_COMPRESSED=0',*(['BC4_PAIR=1'] if a.paired else []),remote+'/vk-bc4-round3',remote+'/candidate.so',remote,str(w),str(h),sign,pattern]
            process=subprocess.run([*adb,'shell',shlex.join(cmd)],capture_output=True,timeout=70);raw=process.stdout+process.stderr;log=raw.decode(errors='replace');after=state();(folder/(name+'.log')).write_bytes(raw)
            result['runs'].append({'name':name,'size':[w,h],'sign':sign,'pattern':pattern,'trial':trial,'before':before,'after':after,'exit':process.returncode,'log':log,'log_sha256':sha(raw)});save()
            if process.returncode not in [0,1] or 'bc4_probe=' not in log or 'guard_violations=0' not in log:raise RuntimeError('Probe failed')
            if after['faults']!=result['initial']['faults']:raise RuntimeError('GPU fault changed')
            print(name,'exit='+str(process.returncode),[v for v in log.splitlines() if v.startswith(('bc4_equivalence','bc4_probe'))],flush=True)
    result['final']=state();result['status']='COMPLETE_WITH_SEPARATE_EQUIVALENCE_RESULTS';save()
except Exception as error:
    result['status']='STOPPED';result['error']=str(error);save();raise
