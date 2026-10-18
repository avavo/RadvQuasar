from quasar_lab_device import default_adb_target, required_device_serial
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
p.add_argument('--serial',default=default_adb_target(), required=not default_adb_target())
p.add_argument('--stage',choices=['scout','validate','memory'],default='scout')
p.add_argument('--codec',action='append')
p.add_argument('--kernels',default='1,4,8,16')
p.add_argument('--trials',type=int,default=3)
p.add_argument('--resume',action='store_true')
p.add_argument('--compare',action='store_true')
p.add_argument('--repeats',type=int,default=8)
a=p.parse_args();root=Path(__file__).resolve().parents[2]
probe=root/'quasar/build-bcn-round2-20261017/probe'
driver=root/'quasar/build-v045-20261017/vulkan.quasar.so'
adb=['C:/Users/usuario/Downloads/platform-tools/adb.exe','-s',a.serial]
remote='/data/local/tmp/quasar-bcn-round2-direct'
sha=lambda data:hashlib.sha256(data).hexdigest()
manifest=json.loads((probe/'build-manifest.json').read_text())
codecs=a.codec or ['bc4','bc4sn','bc5','bc5sn','bc6u-f16','bc6u-split','bc6s-f16','bc6s-split']
kernels=[int(v) for v in a.kernels.split(',')]
if any(c not in ['bc4','bc4sn','bc5','bc5sn','bc6u-f16','bc6u-split','bc6s-f16','bc6s-split'] for c in codecs):raise ValueError('Unknown codec')
plan=[]
if a.stage=='memory':
    for codec in codecs:
        for kernel in kernels:plan.append(('memory',codec,kernel,4096,4096,0))
elif a.stage=='validate':
    for size in [(65,33),(257,129)]:
        for codec in codecs:
            for kernel in kernels:plan.append(('quality',codec,kernel,*size,0))
else:
    for trial in range(a.trials):
        for codec in codecs:
            for kernel in (kernels if trial%2==0 else list(reversed(kernels))):plan.append(('performance',codec,kernel,512,512,trial))
a.output.mkdir(parents=True,exist_ok=a.resume)
result={'status':'RUNNING','driver_sha256':sha(driver.read_bytes()),'manifest':manifest,'runs':[],'plan':plan,
        'temperature_pause':False,'games_tested':False,'transparent_driver_integration':False,'dvfs_controlled':False,
        'paired_kernels':a.compare,'warm_repeats':a.repeats}
if a.resume:
    prior=json.loads((a.output/'results.json').read_text())
    if prior['plan']!=[list(v) for v in plan] or prior['driver_sha256']!=result['driver_sha256']:raise RuntimeError('Resume differs')
    if prior.get('paired_kernels',False)!=a.compare or prior.get('warm_repeats',8)!=a.repeats:raise RuntimeError('Resume mode differs')
    for name,digest in prior['manifest']['output_sha256'].items():
        if name.startswith(('direct-','vk-bcn-split','bcn-split','fstri.')) and manifest['output_sha256'].get(name)!=digest:raise RuntimeError('Decoder artifact differs')
    result=prior;result['status']='RUNNING';result.setdefault('resumes',[]).append({'previous_error':result.pop('error',None),'time_unix':time.time()})
def save():(a.output/'results.json').write_text(json.dumps(result,indent=2)+'\n')
def shell(cmd):return subprocess.check_output([*adb,'shell',cmd],timeout=30).decode(errors='replace')
def state():
    names=shell('ps -A -o NAME').splitlines()
    if any('eden_emulator' in v or 'vk-bcn-' in v or v.startswith(('com.winlator','com.faux.vktest')) for v in names):raise RuntimeError('Another graphics workload is active')
    battery=re.search(r'^\s*temperature:\s*(\d+)',shell('dumpsys battery'),re.M)
    faults={k:int(v) for k,v in re.findall(r'"(GHG_S|GTO_S|GPF_S|GCF_S|GRH_S|GRF_S)"\s*:\s*"(\d+)"',shell('cat /sys/kernel/gpu/gpu_info'))}
    if not battery or len(faults)!=6:raise RuntimeError('Missing counters')
    return {'battery_c':int(battery[1])/10,'faults':faults,'time_unix':time.time()}
try:
    if shell('getprop ro.serialno').strip()!=required_device_serial():raise RuntimeError('Unexpected physical device')
    current=state()
    if 'initial' not in result:result['initial']=current
    if current['faults']!=result['initial']['faults']:raise RuntimeError('Faults changed')
    save();shell('mkdir -p '+remote)
    files=[(driver,'candidate.so')]+[(probe/f,f) for f in manifest['outputs'] if f.endswith('.spv') or f=='vk-bcn-split-mips']
    for local,name in files:
        if local!=driver and sha(local.read_bytes())!=manifest['outputs'][name]['sha256']:raise RuntimeError('Stale manifest')
        subprocess.run([*adb,'push',str(local),remote+'/'+name],capture_output=True,check=True,timeout=30)
        if shell('sha256sum '+shlex.quote(remote+'/'+name)).split()[0]!=sha(local.read_bytes()):raise RuntimeError('Transfer differs')
    shell('chmod 700 '+remote+'/vk-bcn-split-mips')
    if result['runs'] and result['runs'][-1]['purpose']=='quality' and 'capture' not in result['runs'][-1]:
        record=result['runs'][-1];filename=record['name']+'.samples'
        subprocess.run([*adb,'pull','-z','lz4',remote+'/capture.samples',str(a.output/filename)],check=True,capture_output=True,timeout=180)
        data=(a.output/filename).read_bytes();record['capture']={'name':filename,'bytes':len(data),'sha256':sha(data)};save()
    done={r['name'] for r in result['runs'] if r['exit']==0 and (r['purpose']!='quality' or 'capture' in r)}
    for purpose,codec,kernel,w,h,trial in plan:
        name=f'{purpose}-{codec}-lanes{kernel}-{w}x{h}-{trial}'
        if name in done:continue
        before=state()
        env={'MESA_SHADER_CACHE_DISABLE':'true','RADV_XCLIPSE_ADPF':'0','QUASAR_LOG':'0','QUASAR_DIAG':'0','QUASAR_BCN_COMPRESSED':'0','ROUND2_KERNEL':str(kernel)}
        env['ROUND2_REPEATS']=str(a.repeats)
        if a.compare:env['ROUND2_COMPARE']='1'
        if codec.startswith(('bc4','bc5')):env['ROUND2_RGTC']=codec
        if purpose=='quality':env['PROTO_DUMP']=remote+'/capture'
        layout='split' if codec.endswith('split') else 'f16'
        sign='signed' if codec.startswith('bc6s') else 'unsigned'
        cmd=['timeout','-s','KILL','60','env',*[k+'='+v for k,v in env.items()],remote+'/vk-bcn-split-mips',remote+'/candidate.so',remote,layout,str(w),str(h),sign,purpose]
        execution=subprocess.run([*adb,'shell',shlex.join(cmd)],capture_output=True,timeout=70)
        raw=execution.stdout+execution.stderr;log=raw.decode(errors='replace');(a.output/(name+'.log')).write_bytes(raw)
        after=state();record={'name':name,'purpose':purpose,'codec':codec,'kernel':kernel,'size':[w,h],'trial':trial,'before':before,'after':after,'exit':execution.returncode,'log_sha256':sha(raw),'log':log}
        result['runs'].append(record);save()
        if execution.returncode or 'split_test=DONE' not in log or purpose!='memory' and 'guard_violations=0' not in log:raise RuntimeError('Execution failed: '+name)
        if after['faults']!=result['initial']['faults']:raise RuntimeError('GPU fault counter changed')
        if purpose=='quality':
            filename=name+'.samples'
            subprocess.run([*adb,'pull','-z','lz4',remote+'/capture.samples',str(a.output/filename)],check=True,capture_output=True,timeout=180)
            data=(a.output/filename).read_bytes();record['capture']={'name':filename,'bytes':len(data),'sha256':sha(data)};save()
        timings=[line for line in log.splitlines() if line.startswith('split_conversion ') and 'phase=warm' in line]
        print(name,timings,'battery='+str(after['battery_c']),flush=True)
    result['final']=state();result['status']='COMPLETE';save()
except Exception as error:
    result['status']='STOPPED';result['error']=str(error);save();raise
