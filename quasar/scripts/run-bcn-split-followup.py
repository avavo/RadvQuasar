from quasar_lab_device import required_device_serial
import argparse
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess
import time

p=argparse.ArgumentParser()
p.add_argument('--output',type=Path,required=True)
p.add_argument('--prepare-only',action='store_true')
p.add_argument('--resume',action='store_true')
p.add_argument('--smoke',action='store_true')
p.add_argument('--serial',default=required_device_serial())
a=p.parse_args()
root=Path(__file__).resolve().parents[2]
probe=root/'quasar/build-bcn-followup-20261017/probe'
driver=root/'quasar/build-v045-20261017/vulkan.quasar.so'
adb=['C:/Users/usuario/Downloads/platform-tools/adb.exe','-s',a.serial]
remote='/data/local/tmp/quasar-bcn-split-followup-20261017'
sha=lambda data:hashlib.sha256(data).hexdigest()
manifest=json.loads((probe/'build-manifest.json').read_text())
plan=[]
for w,h in ([(65,33)] if a.smoke else [(65,33),(257,129)]):
    for sign in ['unsigned','signed']:
        for layout in ['f16','split']:plan.append(['quality',layout,w,h,sign,0])
if not a.smoke:
    for layout in ['f16','split']:plan.append(['memory',layout,4096,4096,'unsigned',0])
    for trial in range(1,4):
        for sign in ['unsigned','signed']:
            for layout in (['f16','split'] if trial%2 else ['split','f16']):plan.append(['performance',layout,512,512,sign,trial])
a.output.mkdir(parents=True,exist_ok=a.resume)
result={'status':'PREPARED','driver_sha256':sha(driver.read_bytes()),'manifest':manifest,'plan':plan,'runs':[],
        'battery_pause_c':None,'gpu_temperature_pause':False,'transparent_driver_integration':False,'games_tested':False,
        'real_decoder_source':True,'dvfs_controlled':False,'peak_gpu_memory_sample_interval_us':5000}
if a.resume:
    previous=json.loads((a.output/'results.json').read_text())
    for key in ['driver_sha256','manifest','plan']:
        if previous[key]!=result[key]:raise RuntimeError('Resume identity differs: '+key)
    result=previous
    result['battery_pause_c']=None
    result.setdefault('policy_updates',[]).append({'time_unix':time.time(),'temperature_pause':False,'requested_by_user':True})

def save():
    (a.output/'results.json').write_text(json.dumps(result,indent=2)+'\n')

def shell(command,timeout=25):
    return subprocess.check_output([*adb,'shell',command],timeout=timeout).decode(errors='replace')

def state():
    names=shell('ps -A -o NAME').splitlines()
    if any('eden_emulator' in name or 'vk-bcn-' in name or name.startswith(('com.winlator','com.faux.vktest')) for name in names):
        raise RuntimeError('Another graphics workload is active')
    match=re.search(r'^\s*temperature:\s*(\d+)',shell('dumpsys battery'),re.M)
    faults={k:int(v) for k,v in re.findall(r'"(GHG_S|GTO_S|GPF_S|GCF_S|GRH_S|GRF_S)"\s*:\s*"(\d+)"',shell('cat /sys/kernel/gpu/gpu_info'))}
    if not match or len(faults)!=6:raise RuntimeError('Device counters unavailable')
    return {'battery_c':int(match[1])/10,'faults':faults,'time_unix':time.time()}

def ready():
    return state()

save()
if a.prepare_only:
    print('PREPARED_NO_GPU_RUNS',len(plan));raise SystemExit(0)
try:
    initial=ready()
    if shell('getprop ro.serialno').strip()!=required_device_serial():raise RuntimeError('Unexpected physical device')
    if 'initial' not in result:result['initial']=initial
    elif result['initial']['faults']!=initial['faults']:raise RuntimeError('GPU fault counters changed since previous run')
    result['status']='RUNNING';save()
    for filename,entry in manifest['outputs'].items():
        if sha((probe/filename).read_bytes())!=entry['sha256']:raise RuntimeError('Build output differs: '+filename)
    shell('mkdir -p '+remote)
    for local,name in [(driver,'candidate.so')]+[(probe/f,f) for f in manifest['outputs'] if f.endswith('.spv') or f=='vk-bcn-split-mips']:
        subprocess.run([*adb,'push',str(local),remote+'/'+name],check=True,capture_output=True,timeout=30)
        if shell('sha256sum '+shlex.quote(remote+'/'+name)).split()[0]!=sha(local.read_bytes()):raise RuntimeError('Transfer digest differs')
    shell('chmod 700 '+remote+'/vk-bcn-split-mips')
    done={r['name'] for r in result['runs'] if r['exit']==0 and 'split_test=DONE' in r['log']}
    for purpose,layout,w,h,sign,trial in plan:
        name=f'{purpose}-{layout}-{w}x{h}-{sign}-{trial}'
        if name in done:continue
        before=ready()
        environment={'MESA_SHADER_CACHE_DISABLE':'true','RADV_XCLIPSE_ADPF':'0','QUASAR_LOG':'0','QUASAR_DIAG':'0','QUASAR_BCN_COMPRESSED':'0'}
        if purpose=='quality':environment['PROTO_DUMP']=remote+'/capture'
        command=['timeout','-s','KILL','60','env',*[k+'='+v for k,v in environment.items()],remote+'/vk-bcn-split-mips',
                 remote+'/candidate.so',remote,layout,str(w),str(h),sign,purpose]
        started=time.monotonic();execution=subprocess.run([*adb,'shell',shlex.join(command)],capture_output=True,timeout=70)
        log=(execution.stdout+execution.stderr).decode(errors='replace');(a.output/(name+'.log')).write_text(log)
        after=state()
        record={'name':name,'purpose':purpose,'layout':layout,'size':[w,h],'sign':sign,'trial':trial,'before':before,'after':after,
                'exit':execution.returncode,'wall_seconds':time.monotonic()-started,'log':log,'log_sha256':sha(log.encode())}
        result['runs'].append(record);save()
        if execution.returncode or 'split_test=DONE' not in log or 'guard_violations=0' not in log and purpose!='memory':
            raise RuntimeError('Probe failed: '+name)
        if after['faults']!=result['initial']['faults']:raise RuntimeError('GPU fault counter changed')
        if purpose=='quality':
            capture=subprocess.check_output([*adb,'exec-out','cat',remote+'/capture.samples'],timeout=30)
            filename=name+'.samples';(a.output/filename).write_bytes(capture)
            record['capture']={'name':filename,'sha256':sha(capture),'bytes':len(capture)};save()
        print(name,'battery='+str(after['battery_c']),flush=True)
    result['final']=ready();result['status']='COMPLETE';save()
except Exception as error:
    result['status']='STOPPED';result['error']=str(error);save();raise
