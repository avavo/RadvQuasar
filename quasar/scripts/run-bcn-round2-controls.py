from quasar_lab_device import required_device_serial
import argparse
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess
import time

p=argparse.ArgumentParser();p.add_argument('--serial',required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--resume',action='store_true')
a=p.parse_args();root=Path(__file__).resolve().parents[2];a.output.mkdir(parents=True,exist_ok=a.resume)
adb=['C:/Users/usuario/Downloads/platform-tools/adb.exe','-s',a.serial]
remote='/data/local/tmp/quasar-bcn-round2-controls';probe=root/'quasar/build-bcn-options-20261017/probe'
drivers={'baseline':root/'quasar/build-bcn-followup-20261017/vulkan.quasar.so','candidate':root/'quasar/build-bcn-round2-20261017/vulkan.quasar.so'}
sha=lambda data:hashlib.sha256(data).hexdigest()

def shell(command):return subprocess.check_output([*adb,'shell',command],timeout=25).decode(errors='replace')

def state():
    names=shell('ps -A -o NAME').splitlines()
    if any('eden_emulator' in name or 'vk-bcn-' in name or name.startswith(('com.winlator','com.faux.vktest')) for name in names):raise RuntimeError('Graphics workload is active')
    battery=re.search(r'^\s*temperature:\s*(\d+)',shell('dumpsys battery'),re.M)
    faults={k:int(v) for k,v in re.findall(r'"(GHG_S|GTO_S|GPF_S|GCF_S|GRH_S|GRF_S)"\s*:\s*"(\d+)"',shell('cat /sys/kernel/gpu/gpu_info'))}
    if not battery or len(faults)!=6:raise RuntimeError('Missing counters')
    return {'battery_c':int(battery[1])/10,'faults':faults}

result={'status':'RUNNING','drivers':{k:sha(v.read_bytes()) for k,v in drivers.items()},'runs':[],'battery_pause_c':None,'games_tested':False}
if a.resume:
    previous=json.loads((a.output/'results.json').read_text())
    if previous['drivers']!=result['drivers']:raise RuntimeError('Resume driver differs')
    result=previous;result['status']='RUNNING';result.setdefault('resumes',[]).append({'previous_error':result.pop('error',None)})
def save():(a.output/'results.json').write_text(json.dumps(result,indent=2)+'\n')
def ready():
    return state()

try:
    if shell('getprop ro.serialno').strip()!=required_device_serial():raise RuntimeError('Unexpected device')
    current=ready()
    if 'initial' not in result:result['initial']=current
    if current['faults']!=result['initial']['faults']:raise RuntimeError('Faults changed')
    save();shell('mkdir -p '+remote)
    files=[(path,key+'.so') for key,path in drivers.items()]+[(path,path.name) for path in probe.iterdir() if path.suffix=='.spv' or path.name=='vk-bcn-pattern-probe']
    result['files']={}
    for local,name in files:
        subprocess.run([*adb,'push',str(local),remote+'/'+name],check=True,capture_output=True,timeout=30)
        digest=sha(local.read_bytes())
        if shell('sha256sum '+shlex.quote(remote+'/'+name)).split()[0]!=digest:raise RuntimeError('Transferred file differs')
        result['files'][name]=digest
    shell('chmod 700 '+remote+'/vk-bcn-pattern-probe');save()
    plan=[]
    for scene in ['tight','padded','unaligned','tiny','mip','array','volume','imagecopy','blockcopy','state','linear','multiregion','mipbatch']:
        for driver in drivers:plan.append((driver,'bc4',scene,1,0))
    for fmt in ['bc4sn','bc5','bc5sn','bc6u','bc6s','bc7','bc7s']:
        for scene in (['float','mip','volume'] if fmt.startswith('bc6') else ['tight','mip','volume']):plan.append(('candidate',fmt,scene,0,0))
    for trial in range(1,4):
        for driver in (list(drivers) if trial%2 else list(reversed(drivers))):plan.append((driver,'bc4','bench',1,trial))
    for driver,fmt,scene,mode,trial in plan:
        name=f'{driver}-{fmt}-{scene}-{trial}'
        if any(r['name']==name and r['exit'] in [0,1] and r['results'] for r in result['runs']):continue
        before=ready()
        env={'MESA_SHADER_CACHE_DISABLE':'true','RADV_XCLIPSE_ADPF':'0','QUASAR_LOG':'0','QUASAR_DIAG':'0','QUASAR_BCN_COMPRESSED':str(mode)}
        command=['timeout','-s','KILL','30','env',*[k+'='+v for k,v in env.items()],remote+'/vk-bcn-pattern-probe',remote+'/'+driver+'.so',remote,fmt,scene,'core']
        execution=subprocess.run([*adb,'shell',shlex.join(command)],capture_output=True,timeout=40)
        log=execution.stdout+execution.stderr;(a.output/(name+'.log')).write_bytes(log);after=state()
        fields=[dict(re.findall(r'(\w+)=(\S+)',line)) for line in log.decode(errors='replace').splitlines() if line.startswith(('bcn_pattern=','bcn_bench=','bcn_cold_upload ','bcn_state='))]
        result['runs'].append({'name':name,'driver':driver,'format':fmt,'scene':scene,'trial':trial,'before':before,'after':after,'exit':execution.returncode,'results':fields,'log_sha256':sha(log)});save()
        if execution.returncode not in [0,1] or not fields or after['faults']!=result['initial']['faults']:raise RuntimeError('Execution failure or GPU fault: '+name)
        if any(int(item.get('guard_violations','0')) for item in fields):raise RuntimeError('Guard violation')
        if fmt!='bc4' and execution.returncode:raise RuntimeError('Default decoder regression: '+name)
        if fmt=='bc4' and scene!='bench' and any(int(item.get('max_delta','0'))>2 for item in fields):raise RuntimeError('BC4 carrier error increased')
        print(name,fields,flush=True)
    result['final']=ready();result['status']='COMPLETE_WITH_INHERITED_BC4_ROUNDING';save()
except Exception as error:
    result['status']='STOPPED';result['error']=str(error);save();raise
