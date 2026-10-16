"""Compare BCn material rendering with the same shader fed by CPU-decoded RGBA8."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess
import time

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--adb', type=Path, required=True)
p.add_argument('--app', default='com.winlator.vanilla')
p.add_argument('--lab', default='files/quasar-lab/performance-wide-20261015')
p.add_argument('--driver', default='own-bptc.so')
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()
if not re.fullmatch(r'[A-Za-z0-9_.]+', a.app) or not re.fullmatch(r'files/quasar-lab/[A-Za-z0-9_-]+', a.lab) or not re.fullmatch(r'[A-Za-z0-9_.-]+', a.driver):
    p.error('Invalid app, lab or driver')
a.output.mkdir(parents=True, exist_ok=False)
adb = str(a.adb.resolve())
sha = lambda b: hashlib.sha256(b).hexdigest()
def call(*args):
    return subprocess.check_output([adb, *args], timeout=60)
def shell(script):
    return subprocess.run([adb, 'shell', '-T', 'run-as', a.app, 'sh'], input=script.encode(), capture_output=True, timeout=85)
base = call('shell', 'run-as', a.app, 'pwd').decode().strip() + '/' + a.lab
driver_sha = call('shell', 'run-as', a.app, 'sha256sum', base+'/'+a.driver).decode().split()[0]
probe_sha = call('shell', 'run-as', a.app, 'sha256sum', base+'/bcn-probe').decode().split()[0]
remote = base + '/materials-' + str(time.time_ns())
r = shell('mkdir '+shlex.quote(remote)+' '+shlex.quote(remote+'/control')+' '+shlex.quote(remote+'/compressed')+'\n')
r.check_returncode()
records = []
scenes = ['gather-r','gather-g','gather-b','gather-a','gather-swizzle','alpha-test',
          'alpha-blend','alpha-derivative','sample-grad','sample-bias']
for fmt in ['bc4','bc5','bc7','bc7s']:
    for scene in scenes:
        renders, sources = {}, []
        for kind in ['control','compressed']:
            battery = lambda: int(re.search(r'^\s*temperature:\s*(\d+)', call('shell','dumpsys','battery').decode(), re.M)[1])/10
            while battery() >= 42:
                print('Waiting: battery at or above 42 C', flush=True)
                time.sleep(5)
            active = subprocess.run([adb,'shell','pidof','com.faux.vktest:run'],capture_output=True,timeout=10).stdout.strip()
            if active: raise RuntimeError('Faux is running; no GPU work submitted')
            before = call('shell','cat','/sys/kernel/gpu/gpu_info')
            env = {'LD_LIBRARY_PATH':'/data/user/0/'+a.app+'/files/imagefs/usr/lib:/system/lib64',
                   'LD_PRELOAD':'/system/lib64/libcrypto.so','RADV_XCLIPSE_ADPF':'0',
                   'QUASAR_LOG':'0','QUASAR_DIAG':'0','TMPDIR':remote+'/'+kind}
            if kind == 'control': env['BCN_UNCOMPRESSED_CONTROL'] = '1'
            command = ['env', *[k+'='+v for k,v in env.items()], 'timeout','-s','KILL','60',
                       base+'/bcn-probe',base+'/'+a.driver,base+'/bcn',fmt,scene,'core']
            result = shell('cd '+shlex.quote(base)+'\n'+shlex.join(command)+'\n')
            after = call('shell','cat','/sys/kernel/gpu/gpu_info')
            log = result.stdout + result.stderr
            label = fmt+'-'+scene+'-'+kind
            (a.output/(label+'.log')).write_bytes(log)
            if before != after: raise RuntimeError('GPU fault: '+label)
            if result.returncode not in [0,1] or b'guard_violations=0' not in log or b'bcn_pattern=' not in log:
                raise RuntimeError('Render did not finish: '+label)
            data = call('exec-out','run-as',a.app,'cat',remote+'/'+kind+'/'+fmt+'-'+scene+'.rgba')
            renders[kind] = data
            raw = {'label':label,'process_exit':result.returncode,'log_sha256':sha(log),'rgba_sha256':sha(data),
                   'driver_sha256':driver_sha,'probe_sha256':probe_sha,'fault_counters_stable':True,
                   'battery_after_c':battery(),'original_probe_oracle':'raw texels; inapplicable to material transformations'}
            file = a.output/(label+'.json')
            file.write_text(json.dumps(raw,indent=2)+'\n')
            sources.append({'label':label,'record_sha256':sha(file.read_bytes()),'log_sha256':sha(log),'rgba_sha256':sha(data)})
        x,y = renders['control'],renders['compressed']
        if not x or len(x) != len(y): raise RuntimeError('Readback length differs')
        deltas = [abs(i-j) for i,j in zip(x,y)]
        row = {'format':fmt,'scene':scene,'components':len(x),'tolerance':1,
               'wrong_components':sum(d>1 for d in deltas),'max_delta':max(deltas),'sources':sources}
        records.append(row)
        print(fmt,scene,'PASS' if not row['wrong_components'] else 'FAIL',row['max_delta'],flush=True)
root = Path(__file__).resolve().parents[2]
inputs = ['quasar/tools/vk-bcn-pattern-probe.c','quasar/tools/vk-scenes.c',
          'quasar/tests/graphics/scenes/tex-material.frag','mesa/src/util/format/texcompress_bptc_tmp.h',
          'quasar/scripts/compare-bcn-materials.py']
report = {'status':'PASS' if all(not r['wrong_components'] for r in records) else 'FAIL',
          'driver_sha256':driver_sha,'probe_sha256':probe_sha,'cases':len(records),'records':records,
          'oracle':'same material shader, uncompressed RGBA8 populated by independent Mesa CPU BCn decode',
          'raw_probe_exit_is_not_material_oracle':True,'thermal_pause_battery_c':42,'gpu_temperature_pause':False,
          'test_inputs_sha256':{s:sha((root/s).read_bytes()) for s in inputs},'games_tested':False}
(a.output/'summary.json').write_text(json.dumps(report,indent=2)+'\n')
raise SystemExit(report['status'] != 'PASS')
