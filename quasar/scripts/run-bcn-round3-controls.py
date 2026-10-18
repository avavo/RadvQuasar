from quasar_lab_device import default_adb_target, required_device_serial
import argparse
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess
import time

p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);p.add_argument('--serial',default=default_adb_target(), required=not default_adb_target());p.add_argument('--resume',action='store_true');a=p.parse_args()
root=Path(__file__).resolve().parents[2];a.output.mkdir(parents=True,exist_ok=a.resume)
adb=['C:/Users/usuario/Downloads/platform-tools/adb.exe','-s',a.serial]
remote='/data/local/tmp/quasar-bcn-round3-controls';probe=root/'quasar/build-bcn-round3-20261017/probe'
drivers={'baseline':root/'quasar/build-bcn-followup-20261017/vulkan.quasar.so','candidate':root/'quasar/build-bcn-round3-20261017/vulkan.quasar.so'}
sha=lambda data:hashlib.sha256(data).hexdigest()
def shell(cmd):return subprocess.check_output([*adb,'shell',cmd],timeout=30).decode(errors='replace')
def state():
    names=shell('ps -A -o NAME').splitlines()
    if any('eden_emulator' in v or 'vk-bc' in v or v.startswith(('com.winlator','com.faux.vktest')) for v in names):raise RuntimeError('Graphics workload is active')
    battery=re.search(r'^\s*temperature:\s*(\d+)',shell('dumpsys battery'),re.M)
    faults={k:int(v) for k,v in re.findall(r'"(GHG_S|GTO_S|GPF_S|GCF_S|GRH_S|GRF_S)"\s*:\s*"(\d+)"',shell('cat /sys/kernel/gpu/gpu_info'))}
    if not battery or len(faults)!=6:raise RuntimeError('Missing counters')
    return {'battery_c':int(battery[1])/10,'faults':faults,'time_unix':time.time()}
result={'status':'RUNNING','drivers':{k:sha(v.read_bytes()) for k,v in drivers.items()},'runs':[],'temperature_pause':False,'games_tested':False,'dvfs_controlled':False}
if a.resume:
    prior=json.loads((a.output/'results.json').read_bytes())
    if prior['drivers']!=result['drivers']:raise RuntimeError('Resume driver differs')
    result=prior;result['status']='RUNNING'
    old_probe=result.get('files',{}).get('vk-bcn-pattern-probe')
    for run in result['runs']:run.setdefault('probe_sha256',old_probe)
    result.setdefault('probe_history',[]).append(result.get('files',{}))
    result.setdefault('resumes',[]).append({'previous_error':result.pop('error',None),'time_unix':time.time(),'reason':'Added floating point reference for signed benchmarks; signed linear reference remains unsupported'})
    for run in result['runs']:
        if run['format']=='bc4sn' and run['scene'] in ['linear','bench'] and run['exit']==2:run['classification']='UNSUPPORTED_HARNESS_REFERENCE'
def save():(a.output/'results.json').write_text(json.dumps(result,indent=2)+'\n')
try:
    if shell('getprop ro.serialno').strip()!=required_device_serial():raise RuntimeError('Wrong physical device')
    current=state()
    if 'initial' not in result:result['initial']=current
    if current['faults']!=result['initial']['faults']:raise RuntimeError('Fault counters changed')
    save();shell('mkdir -p '+remote)
    result['files']={}
    for local,name in [(v,k+'.so') for k,v in drivers.items()]+[(v,v.name) for v in probe.iterdir() if v.suffix=='.spv' or v.name=='vk-bcn-pattern-probe']:
        subprocess.run([*adb,'push',str(local),remote+'/'+name],check=True,capture_output=True,timeout=30)
        digest=sha(local.read_bytes())
        if shell('sha256sum '+shlex.quote(remote+'/'+name)).split()[0]!=digest:raise RuntimeError('Transfer differs')
        result['files'][name]=digest
    shell('chmod 700 '+remote+'/vk-bcn-pattern-probe');save()
    plan=[]
    scenes=['tight','padded','unaligned','tiny','mip','array','volume','imagecopy','blockcopy','state','linear','multiregion','mipbatch']
    for fmt in ['bc4','bc4sn']:
        for scene in scenes:
            if fmt=='bc4sn' and scene=='linear':continue
            for driver in drivers:plan.append((driver,fmt,scene,0,0))
    for scene in ['tight','mip','array','volume','imagecopy','blockcopy']:
        for driver in drivers:plan.append((driver,'bc4',scene,1,0))
    for fmt in ['bc5','bc5sn','bc6u','bc6s','bc7','bc7s']:
        for scene in (['float','mip','volume'] if fmt.startswith('bc6') else ['tight','mip','volume']):plan.append(('candidate',fmt,scene,0,0))
    for trial in range(1,4):
        for fmt in ['bc4','bc4sn']:
            for driver in (list(drivers) if trial%2 else list(reversed(drivers))):plan.append((driver,fmt,'bench',0,trial))
    for driver,fmt,scene,mode,trial in plan:
        name=f'{driver}-{fmt}-{scene}-mode{mode}-{trial}'
        if any(run['name']==name and run['exit'] in [0,1] and run['results'] for run in result['runs']):continue
        before=state()
        env={'MESA_SHADER_CACHE_DISABLE':'true','RADV_XCLIPSE_ADPF':'0','QUASAR_LOG':'0','QUASAR_DIAG':'0','QUASAR_BCN_COMPRESSED':str(mode)}
        cmd=['timeout','-s','KILL','30','env',*[k+'='+v for k,v in env.items()],remote+'/vk-bcn-pattern-probe',remote+'/'+driver+'.so',remote,fmt,scene,'core']
        execution=subprocess.run([*adb,'shell',shlex.join(cmd)],capture_output=True,timeout=40)
        raw=execution.stdout+execution.stderr;log=raw.decode(errors='replace');log_name=name+'.log'
        if (a.output/log_name).exists():log_name=name+f'.attempt{len(result["runs"])+1}.log'
        (a.output/log_name).write_bytes(raw);after=state()
        fields=[dict(re.findall(r'(\w+)=(\S+)',line)) for line in log.splitlines() if line.startswith(('bcn_pattern=','bcn_bench=','bcn_cold_upload ','bcn_state='))]
        result['runs'].append({'name':name,'driver':driver,'format':fmt,'scene':scene,'mode':mode,'trial':trial,'before':before,'after':after,'exit':execution.returncode,'results':fields,'probe_sha256':result['files']['vk-bcn-pattern-probe'],'log_name':log_name,'log_sha256':sha(raw)});save()
        if execution.returncode not in [0,1] or not fields or after['faults']!=result['initial']['faults']:raise RuntimeError('Execution failure or GPU fault: '+name)
        if any(int(v.get('guard_violations','0')) for v in fields):raise RuntimeError('Guard violation')
        if not mode and execution.returncode:raise RuntimeError('Default decoder regression: '+name)
        if mode and any(int(v.get('max_delta','0'))>2 for v in fields):raise RuntimeError('BC4 carrier regression')
        print(name,fields,flush=True)
    result['final']=state();result['status']='COMPLETE_WITH_SEPARATE_CARRIER_ACCURACY';save()
except Exception as error:
    result['status']='STOPPED';result['error']=str(error);save();raise
