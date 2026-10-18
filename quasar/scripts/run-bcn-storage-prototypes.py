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
p.add_argument('--case',action='append')
p.add_argument('--smoke',action='store_true')
p.add_argument('--resume',action='store_true')
p.add_argument('--resume-new-probe',action='store_true')
p.add_argument('--probe-directory',type=Path)
p.add_argument('--encoder',choices=['legacy','candidate','cooperative','round2','palette','paired','fast8','paired-fast8','rawcompare','rawcompare-quality','parallel','paired-parallel','parallel-linear','paired-parallel-linear','parallel-quality','paired-parallel-quality','weight-direct','paired-weight-direct','extra2','extra6','extra-selected','paired-extra2','paired-extra6','paired-extra-selected','single5','paired-single5','extra-late32','extra-late64','extra-late128','paired-extra-late32','paired-extra-late64','paired-extra-late128','deferred','paired-deferred'],default='legacy')
p.add_argument('--serial',default=required_device_serial())
p.add_argument('--performance-only',action='store_true')
p.add_argument('--performance-pattern',choices=['random','smooth',*[f'mode{i}' for i in range(8)]],default='random')
p.add_argument('--trials',type=int,default=3)
p.add_argument('--seed',type=int,default=0)
p.add_argument('--repeats',type=int,default=8)
p.add_argument('--performance-size',default='512x512')
a=p.parse_args()
root=Path(__file__).resolve().parents[2]
probe=root/'quasar/build-bcn-storage-prototype-20261017/probe'
if a.probe_directory:probe=a.probe_directory.resolve()
requested_size=tuple(map(int,a.performance_size.split('x')))
preflight=json.loads((probe/'build-manifest.json').read_text())
if max(requested_size)>preflight.get('maximum_extent',1024):raise SystemExit('Probe build does not support the requested performance size; no GPU work submitted')
if max(requested_size)>1024 and a.repeats>1 and not preflight.get('bounded_submissions',False):raise SystemExit('Large repeated benchmarks require the bounded-submission probe; no GPU work submitted')
driver=root/'quasar/build-v045-20261017/vulkan.quasar.so'
adb=['C:/Users/usuario/Downloads/platform-tools/adb.exe','-s',a.serial]
remote='/data/local/tmp/quasar-bcn-storage-prototypes-20261017'
if a.probe_directory:remote+='-followup'
a.output.mkdir(parents=True,exist_ok=a.resume)
digest=lambda data:hashlib.sha256(data).hexdigest()

def shell(command,timeout=25):
    return subprocess.check_output([*adb,'shell',command],timeout=timeout).decode(errors='replace')

def state():
    names=shell('ps -A -o NAME').splitlines()
    if any('eden_emulator' in name or 'vk-bcn-storage' in name or name.startswith(('com.winlator','com.faux.vktest')) for name in names):
        raise RuntimeError('Another graphics workload is active')
    battery=re.search(r'^\s*temperature:\s*(\d+)',shell('dumpsys battery'),re.M)
    faults={k:int(v) for k,v in re.findall(r'"(GHG_S|GTO_S|GPF_S|GCF_S|GRH_S|GRF_S)"\s*:\s*"(\d+)"',shell('cat /sys/kernel/gpu/gpu_info'))}
    if not battery or len(faults)!=6: raise RuntimeError('Device counters unavailable')
    return {'battery_c':int(battery[1])/10,'gpu_c':float(shell('cat /sys/kernel/gpu/gpu_tmu').split()[0]),'faults':faults}

def ready():
    return state()

manifest=json.loads((probe/'build-manifest.json').read_text())
result={'status':'RUNNING','driver_sha256':digest(driver.read_bytes()),'build_manifest':manifest,
    'runner_sha256':digest(Path(__file__).read_bytes()),'initial':ready(),'runs':[],
    'integrated_driver':False,'games_tested':False,'battery_pause_c':None,'gpu_pause_c':None,'dvfs_controlled':False}
result['encoder']=a.encoder
result['adb_target']=a.serial
result['performance_pattern']=a.performance_pattern
result['seed']=a.seed
result['warm_repeats']=a.repeats
result['performance_size']=a.performance_size
if shell('getprop ro.serialno').strip()!=required_device_serial():raise RuntimeError('Unexpected physical device')
if a.resume:
    previous=json.loads((a.output/'results.json').read_text())
    if previous['driver_sha256']!=result['driver_sha256']: raise RuntimeError('Resume driver differs')
    if previous.get('encoder','legacy')!=a.encoder:raise RuntimeError('Resume encoder differs')
    if previous.get('performance_pattern','random')!=a.performance_pattern:raise RuntimeError('Resume pattern differs')
    if previous.get('seed',0)!=a.seed:raise RuntimeError('Resume seed differs')
    if previous.get('warm_repeats',8)!=a.repeats:raise RuntimeError('Resume repetitions differ')
    if previous.get('performance_size','512x512')!=a.performance_size:raise RuntimeError('Resume size differs')
    if previous['build_manifest']!=manifest:
        old=previous.get('build_updates',[{'manifest':previous['build_manifest']}])[-1]['manifest']['output_sha256']
        new=manifest['output_sha256']
        if not a.resume_new_probe or {k:v for k,v in old.items() if k.endswith('.spv')}!={k:v for k,v in new.items() if k.endswith('.spv')}:
            raise RuntimeError('Resume shader artifacts differ')
        previous.setdefault('build_updates',[]).append({'time_unix':time.time(),'manifest':manifest,
            'reason':'Classify BC6H signed negative infinity separately from unexpected nonfinite output; GPU shaders unchanged'})
    if previous['initial']['faults']!=result['initial']['faults']: raise RuntimeError('GPU fault counters changed')
    result=previous
    result['battery_pause_c']=None
    result.setdefault('policy_updates',[]).append({'time_unix':time.time(),'temperature_pause':False,'requested_by_user':True})
    result.setdefault('resumes',[]).append({'time_unix':time.time(),'previous_error':result.pop('error',None)})
    result['status']='RUNNING'

def save():
    (a.output/'results.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')

try:
    shell('mkdir -p '+remote)
    files=[(driver,'candidate.so')]+[(probe/name,name) for name in manifest['outputs'] if name=='vk-bcn-storage-prototype' or name.endswith('.spv')]
    result.setdefault('transferred_sha256',{})
    for source,name in files:
        expected=result['driver_sha256'] if name=='candidate.so' else manifest['output_sha256'][name]
        if digest(source.read_bytes())!=expected:raise RuntimeError('Build output changed before transfer: '+name)
        subprocess.run([*adb,'push',str(source),remote+'/'+name],check=True,capture_output=True,timeout=30)
        if shell('sha256sum '+shlex.quote(remote+'/'+name)).split()[0]!=expected: raise RuntimeError('Transferred file differs')
        result['transferred_sha256'][name]=expected
    shell('chmod 700 '+remote+'/vk-bcn-storage-prototype')
    cases=['bc5-rg8','bc5-astc','bc7-rgba8','bc7-astc','bc7s-rgba8','bc7s-astc',
        'bc6u-f16orig','bc6u-f16only','bc6u-rgb9','bc6u-split',
        'bc6s-f16orig','bc6s-f16only','bc6s-rgb9','bc6s-split']
    if a.case:
        if any(case not in cases for case in a.case): raise RuntimeError('Unknown case')
        cases=[case for case in cases if case in a.case]
    planned=[] if a.performance_only else [('quality',case,128,128,'random',0) for case in cases]
    if not a.smoke:
        if not a.performance_only:
            planned += [('quality',case,257,129,'random',0) for case in cases]
            planned += [('quality',case,128,128,'smooth',0) for case in cases if case.startswith(('bc5','bc7'))]
        for trial in range(a.trials):
            pw,ph=map(int,a.performance_size.split('x'))
            if not 1<=pw<=4096 or not 1<=ph<=4096:raise ValueError('Invalid performance size')
            planned += [('performance',case,pw,ph,a.performance_pattern,trial+1) for case in (cases if trial%2==0 else list(reversed(cases)))]
    completed={run['name'] for run in result['runs'] if run['exit']==0 and any(item.get('storage_prototype')=='DONE' for item in run['results'])}
    for purpose,case,w,h,pattern,trial in planned:
        name=f'{purpose}-{case}-{w}x{h}-{pattern}-{trial}'
        if name in completed: continue
        before=ready()
        environment={'MESA_SHADER_CACHE_DISABLE':'true','RADV_XCLIPSE_ADPF':'0','QUASAR_LOG':'0','QUASAR_DIAG':'0',
            'QUASAR_BCN_COMPRESSED':'0','RADV_XCLIPSE_NATIVE_ASTC':'1'}
        if a.encoder=='candidate':environment['PROTO_CANDIDATE']='1'
        if a.encoder in ['cooperative','round2']:environment['PROTO_COOPERATIVE']='1'
        if a.encoder=='round2':environment['PROTO_ROUND2']='1'
        if a.encoder=='palette':environment['PROTO_PALETTE']='1'
        if a.encoder=='fast8':environment['PROTO_FAST8']='1'
        if a.encoder=='parallel':environment.update({'PROTO_COOPERATIVE':'1','PROTO_PARALLEL':'1'})
        if a.encoder=='parallel-linear':environment.update({'PROTO_COOPERATIVE':'1','PROTO_PARALLEL':'2'})
        if a.encoder=='parallel-quality':environment.update({'PROTO_COOPERATIVE':'1','PROTO_PARALLEL':'1','PROTO_ROUND2':'1'})
        if a.encoder=='paired-parallel-quality':environment.update({'PROTO_COOPERATIVE':'1','PROTO_ROUND2':'1','PROTO_COMPARE':'1','PROTO_COMPARE_PARALLEL':'3'})
        if a.encoder=='weight-direct':environment.update({'PROTO_COOPERATIVE':'1','PROTO_ROUND2':'1','PROTO_WEIGHT_DIRECT':'1'})
        if a.encoder=='paired-weight-direct':environment.update({'PROTO_COOPERATIVE':'1','PROTO_ROUND2':'1','PROTO_COMPARE':'1','PROTO_COMPARE_WEIGHT_DIRECT':'1'})
        if a.encoder.startswith('extra'):environment.update({'PROTO_COOPERATIVE':'1','PROTO_ROUND2':'1','PROTO_EXTRA':a.encoder[5:]})
        if a.encoder.startswith('paired-extra'):environment.update({'PROTO_COOPERATIVE':'1','PROTO_ROUND2':'1','PROTO_WEIGHT_DIRECT':'1','PROTO_COMPARE':'1','PROTO_COMPARE_EXTRA':a.encoder[12:]})
        if a.encoder=='single5':environment.update({'PROTO_COOPERATIVE':'1','PROTO_ROUND2':'1','PROTO_EXTRA':'selected','PROTO_SINGLE5':'1'})
        if a.encoder=='paired-single5':environment.update({'PROTO_COOPERATIVE':'1','PROTO_ROUND2':'1','PROTO_EXTRA':'selected','PROTO_COMPARE':'1','PROTO_COMPARE_SINGLE5':'1'})
        if a.encoder=='deferred':environment.update({'PROTO_COOPERATIVE':'1','PROTO_ROUND2':'1','PROTO_DEFERRED':'1'})
        if a.encoder=='paired-deferred':environment.update({'PROTO_COOPERATIVE':'1','PROTO_ROUND2':'1','PROTO_COMPARE':'1','PROTO_COMPARE_DEFERRED':'1'})
        if a.encoder=='paired-parallel':environment.update({'PROTO_COOPERATIVE':'1','PROTO_COMPARE':'1','PROTO_COMPARE_PARALLEL':'1'})
        if a.encoder=='paired-parallel-linear':environment.update({'PROTO_COOPERATIVE':'1','PROTO_COMPARE':'1','PROTO_COMPARE_PARALLEL':'2'})
        if a.encoder in ['rawcompare','rawcompare-quality']:
            if purpose!='performance':raise RuntimeError('Raw comparison requires performance-only')
            environment['PROTO_RAW_COMPARE']='1'
            if case.startswith('bc5'):environment['PROTO_FAST8']='1'
            else:
                environment['PROTO_COOPERATIVE']='1'
                if a.encoder=='rawcompare-quality':environment['PROTO_ROUND2']='1'
        if a.encoder in ['paired','paired-fast8']:
            environment['PROTO_COMPARE']='1'
            if a.encoder=='paired-fast8':environment['PROTO_COMPARE_FAST8']='1'
            if case.startswith('bc7'):environment['PROTO_COOPERATIVE']='1'
            else:environment['PROTO_CANDIDATE']='1'
        environment['PROTO_SEED']=str(a.seed)
        environment['PROTO_REPEATS']=str(a.repeats)
        if purpose=='quality': environment['PROTO_DUMP']=remote+'/capture'
        command=['timeout','-s','KILL','60','env',*[key+'='+value for key,value in environment.items()],
            remote+'/vk-bcn-storage-prototype',remote+'/candidate.so',remote,case,str(w),str(h),pattern]
        execution=subprocess.run([*adb,'shell',shlex.join(command)],capture_output=True,timeout=70)
        log=execution.stdout+execution.stderr
        log_path=a.output/(name+'.log')
        if log_path.exists(): (a.output/(name+'.interrupted.log')).write_bytes(log_path.read_bytes())
        log_path.write_bytes(log)
        after=state()
        lines=[line for line in log.decode(errors='replace').splitlines() if line.startswith('storage_')]
        fields=[{'record':line.split()[0],**dict(re.findall(r'(\w+)=(\S+)',line))} for line in lines]
        record={'name':name,'case':case,'purpose':purpose,'width':w,'height':h,'pattern':pattern,'trial':trial,
            'probe_sha256':manifest['output_sha256']['vk-bcn-storage-prototype'],
            'before':before,'after':after,'exit':execution.returncode,'log_sha256':digest(log),'results':fields,'files':{}}
        result['runs'].append(record);save()
        if execution.returncode not in [0,3] or before['faults']!=after['faults'] or not any('storage_prototype' in item for item in fields):
            raise RuntimeError('Missing result, device fault, or execution failure: '+name)
        if any(int(item.get('guard_violations','0')) or int(item.get('unexpected_nonfinite',item.get('nonfinite','0'))) for item in fields):
            raise RuntimeError('Output guard or finite-value check failed: '+name)
        if purpose=='quality' and execution.returncode==0:
            for suffix in ['reference.f32','nearest.f32','linear.f32','source.bcn']+(['astc'] if 'astc' in case else [])+(['carrier-reference.f32'] if 'rgb9' in case else []):
                data=subprocess.check_output([*adb,'exec-out','cat',remote+'/capture.'+suffix],timeout=25)
                destination=a.output/(name+'.'+suffix);destination.write_bytes(data)
                record['files'][suffix]={'name':destination.name,'sha256':digest(data),'bytes':len(data)}
            save()
        print(name,'exit='+str(execution.returncode),'battery='+str(after['battery_c']),
            [(item.get('phase',item.get('filter',item.get('record'))),item.get('gpu_ms_per_upload'),item.get('max_abs'),item.get('strict_pass'))
             for item in fields if item['record'] in ['storage_conversion','storage_quality']],flush=True)
    result['status']='COMPLETE_WITH_SEPARATE_QUALITY_RESULTS'
    result['final']=ready();save()
    print('STORAGE_PROTOTYPES_COMPLETE',len(result['runs']),flush=True)
except Exception as error:
    result['status']='STOPPED';result['error']=str(error);save();raise
