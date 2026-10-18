"""R4 device controls: BC5 ASTC, optimized BC6H decode and optional BC6H RGB9E5."""
from quasar_lab_device import default_adb_target, required_device_serial
import argparse
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess
import time

p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);p.add_argument('--serial',default=default_adb_target(), required=not default_adb_target());a=p.parse_args()
root=Path(__file__).resolve().parents[2];a.output.mkdir(parents=True,exist_ok=False)
adb=['C:/Users/usuario/Downloads/platform-tools/adb.exe','-s',a.serial]
remote='/data/local/tmp/quasar-bcn-r4-controls';probe=root/'quasar/build-bcn-r4-20261017/probe'
drivers={'baseline':root/'packages/quasar940-adrenotools/quasar4-bcn-r3-experimental-20261017/vulkan.quasar.so',
         'candidate':root/'quasar/build-bcn-r4-20261017/vulkan.quasar.so'}
sha=lambda data:hashlib.sha256(data).hexdigest()
def shell(cmd):return subprocess.check_output([*adb,'shell',cmd],timeout=30).decode(errors='replace')
def state():
    rows=[line.split(None,1) for line in shell('ps -A -o PID,NAME').splitlines()[1:] if line.strip()]
    if any('eden_emulator' in v or 'vk-bc' in v or v.startswith('com.winlator') for _,v in rows):raise RuntimeError('Graphics workload is active')
    # A cached com.faux.vktest is tolerated only while its CPU time stays unchanged (idle).
    idle={}
    for pid,v in rows:
        if v.startswith('com.faux.vktest'):
            fields=shell(f'cat /proc/{pid}/stat').split(')')[-1].split()
            idle[v]=int(fields[11])+int(fields[12])
    if 'initial' in result and idle!=result['initial'].get('idle_background',{}):raise RuntimeError('Background Vulkan app became active')
    battery=re.search(r'^\s*temperature:\s*(\d+)',shell('dumpsys battery'),re.M)
    faults={k:int(v) for k,v in re.findall(r'"(GHG_S|GTO_S|GPF_S|GCF_S|GRH_S|GRF_S)"\s*:\s*"(\d+)"',shell('cat /sys/kernel/gpu/gpu_info'))}
    if not battery or len(faults)!=6:raise RuntimeError('Missing counters')
    return {'battery_c':int(battery[1])/10,'faults':faults,'time_unix':time.time(),'idle_background':idle}

# (driver, format, scene, env, expectation). Expectations:
#   exact   - default decoder, must PASS bit-exact as before
#   astc    - BC5 ASTC carrier: lossy R/G, B and A must be exact
#   rgb9e5  - optional BC6H RGB9E5: lossy, recorded
#   carrier - BC4 UNORM in a BC3 alpha block: keeps the known limit of two levels
#   bench   - timing only
plan=[]
astc_scenes=['tight','padded','unaligned','tiny','mip','array','imagecopy','blockcopy','state','linear','multiregion','mipbatch','swizzle']
for scene in astc_scenes:plan.append(('candidate','bc5',scene,{},'astc'))
for scene in ['tight','mip']:plan.append(('baseline','bc5',scene,{},'exact'))
for scene in ['tight','mip','array']:plan.append(('candidate','bc5',scene,{'QUASAR_BC5_ASTC':'0'},'exact'))
plan.append(('candidate','bc5','volume',{},'exact'))
for scene in ['tight','mip','volume','array']:plan.append(('candidate','bc5sn',scene,{},'exact'))
for fmt in ['bc6u','bc6s']:
    for scene in ['float','mip','volume','array','unaligned','tiny','imagecopy','padded']:plan.append(('candidate',fmt,scene,{},'exact'))
for scene in ['float','mip','volume','array','unaligned']:plan.append(('candidate','bc6u',scene,{'QUASAR_BC6H_RGB9E5':'1'},'rgb9e5'))
plan.append(('candidate','bc6s','float',{'QUASAR_BC6H_RGB9E5':'1'},'exact'))
for scene in ['tight','padded','unaligned','tiny','mip','array','volume','imagecopy','blockcopy','state','linear','multiregion','mipbatch']:
    plan.append(('candidate','bc4',scene,{},'carrier'))
for scene in ['tight','mip','volume','linear']:plan.append(('candidate','bc4',scene,{'QUASAR_BCN_COMPRESSED':'0'},'exact'))
for scene in ['tight','mip','volume']:plan.append(('candidate','bc4sn',scene,{},'exact'))
for fmt in ['bc7','bc7s']:
    for scene in ['tight','padded','unaligned','tiny','mip','array','volume','imagecopy','blockcopy']:plan.append(('candidate',fmt,scene,{},'exact'))
plan.append(('candidate','bc7','linear',{},'exact'))
plan.append(('candidate','bc7','state',{},'exact'))
for trial in range(1,4):
    for fmt,env in [('bc4',{}),('bc5',{}),('bc6u',{}),('bc6s',{}),('bc7',{})]:
        for driver in (['baseline','candidate'] if trial%2 else ['candidate','baseline']):plan.append((driver,fmt,'bench',env,'bench'))
    plan.append(('candidate','bc6u','bench',{'QUASAR_BC6H_RGB9E5':'1'},'bench'))

result={'status':'RUNNING','drivers':{k:sha(v.read_bytes()) for k,v in drivers.items()},'runs':[],'temperature_pause':False,'games_tested':False,'dvfs_controlled':False}
def save():(a.output/'results.json').write_text(json.dumps(result,indent=2)+'\n')
try:
    if shell('getprop ro.serialno').strip()!=required_device_serial():raise RuntimeError('Wrong physical device')
    result['initial']=state();save();shell('mkdir -p '+remote)
    result['files']={}
    for local,name in [(v,k+'.so') for k,v in drivers.items()]+[(v,v.name) for v in probe.iterdir() if v.suffix=='.spv' or v.name=='vk-bcn-pattern-probe']:
        subprocess.run([*adb,'push',str(local),remote+'/'+name],check=True,capture_output=True,timeout=60)
        digest=sha(local.read_bytes())
        if shell('sha256sum '+shlex.quote(remote+'/'+name)).split()[0]!=digest:raise RuntimeError('Transfer differs')
        result['files'][name]=digest
    shell('chmod 700 '+remote+'/vk-bcn-pattern-probe');save()
    for index,(driver,fmt,scene,extra,expect) in enumerate(plan):
        tag='-'.join(f'{k}{v}' for k,v in extra.items()) or 'default'
        name=f'{index:03d}-{driver}-{fmt}-{scene}-{tag}'
        before=state()
        env={'MESA_SHADER_CACHE_DISABLE':'true','RADV_XCLIPSE_ADPF':'0','QUASAR_LOG':'0','QUASAR_DIAG':'0',**extra}
        cmd=['timeout','-s','KILL','45','env',*[k+'='+v for k,v in env.items()],remote+'/vk-bcn-pattern-probe',remote+'/'+driver+'.so',remote,fmt,scene,'core']
        execution=subprocess.run([*adb,'shell',shlex.join(cmd)],capture_output=True,timeout=60)
        raw=execution.stdout+execution.stderr;log=raw.decode(errors='replace')
        (a.output/(name+'.log')).write_bytes(raw);after=state()
        fields=[dict(re.findall(r'(\w+)=(\S+)',line)) for line in log.splitlines() if line.startswith(('bcn_pattern=','bcn_bench=','bcn_cold_upload ','bcn_state=','bcn_channels='))]
        run={'name':name,'driver':driver,'format':fmt,'scene':scene,'env':extra,'expect':expect,'before':before,'after':after,'exit':execution.returncode,'results':fields,'log_sha256':sha(raw)}
        if execution.returncode==2:run['classification']='UNSUPPORTED_HARNESS_SCENE'
        result['runs'].append(run);save()
        print(name,execution.returncode,fields,flush=True)
        if after['faults']!=result['initial']['faults']:raise RuntimeError('GPU fault counters changed: '+name)
        if execution.returncode==2:continue
        if execution.returncode not in [0,1] or not fields:raise RuntimeError('Execution failure: '+name)
        if any(int(v.get('guard_violations','0')) for v in fields):raise RuntimeError('Guard violation: '+name)
        if expect=='exact' and execution.returncode:raise RuntimeError('Exact decoder regression: '+name)
        if expect=='carrier' and any(int(v.get('max_delta','0'))>2 for v in fields):raise RuntimeError('BC4 carrier regression: '+name)
        if expect=='astc' and scene=='state':
            if execution.returncode or not any(v.get('bcn_state')=='PASS' for v in fields):raise RuntimeError('State test failed: '+name)
        elif expect=='astc':
            channels=[v for v in fields if 'bcn_channels' in v]
            if not channels:raise RuntimeError('Missing channel statistics: '+name)
            # The swizzle scene views the image as (A,R,G,B).
            constant,lossy=([0,3],[1,2]) if scene=='swizzle' else ([2,3],[0,1])
            for c in channels:
                worst=[int(x) for x in c['max'].split(',')]
                if any(worst[i] for i in constant):raise RuntimeError('BC5 ASTC constant channels not exact: '+name)
                if max(worst[i] for i in lossy)>64:raise RuntimeError('BC5 ASTC error out of bounds: '+name)
    result['final']=state();result['status']='COMPLETE';save()
except Exception as error:
    result['status']='STOPPED';result['error']=str(error);save();raise
