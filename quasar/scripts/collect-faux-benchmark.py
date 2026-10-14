"""Collect benchmark rows from Faux's own app-specific native log."""
import os
import argparse
import hashlib
import json
from pathlib import Path
import re
import statistics
import subprocess

p=argparse.ArgumentParser()
p.add_argument('tag')
p.add_argument('log_names',nargs='+')
p.add_argument('--expect-driver',required=True)
a=p.parse_args()
if not re.fullmatch(r'[a-z0-9-]+',a.tag) or any(not re.fullmatch(r'[0-9_-]+log[.]txt',name) for name in a.log_names):
    raise SystemExit('Invalid local result name')
adb=['C:/Users/usuario/Downloads/platform-tools/adb.exe','-s',os.environ['QUASAR_ADB_SERIAL']]
def call(*args):return subprocess.check_output(adb+list(args),timeout=20)
folder=Path(__file__).resolve().parents[2]/'data/devices/SM-S926B/2026-10-13-artifacts-perf8'
blobs=[call('exec-out','cat','/sdcard/Android/data/com.faux.vktest/files/output/logs/'+name) for name in a.log_names]
blob=b'\n'.join(blobs)
(folder/(a.tag+'.log')).write_bytes(blob)
rows=[]
pattern=r'DRIVERBENCH_RESULT sample=(.*?) driver=(.*?) frames=(\d+) mean_ms=([\d.]+) median_ms=([\d.]+) p95_ms=([\d.]+) best_ms=([\d.]+) fps=([\d.]+) id=(\S+)'
for sample,driver,frames,mean,median,p95,best,fps,scene in re.findall(pattern,blob.decode(errors='replace')):
    if driver!=a.expect_driver:raise SystemExit('Unexpected driver in benchmark log')
    rows.append({'scene':scene,'sample':sample,'frames':int(frames),'mean_ms':float(mean),
                 'median_ms':float(median),'p95_ms':float(p95),'best_ms':float(best),'fps':float(fps)})
summary={}
for scene in dict.fromkeys(r['scene'] for r in rows):
    values=[r for r in rows if r['scene']==scene]
    summary[scene]={'rounds':len(values),'best_round_mean_ms':min(r['mean_ms'] for r in values),
                    'median_round_mean_ms':statistics.median(r['mean_ms'] for r in values),
                    'p95_ms_by_round':[r['p95_ms'] for r in values]}
native=subprocess.run(adb+['shell','pidof','com.faux.vktest:run'],capture_output=True,text=True).stdout.strip()
record={'status':'RUNNING' if native else 'COLLECTED_NOT_CAP_CLASSIFIED','driver':a.expect_driver,
        'native_log_names':a.log_names,'log_sha256':hashlib.sha256(blob).hexdigest(),'native_pid':native,
        'rows':rows,'summary':summary,'adpf_property_at_collection':call('shell','getprop','debug.radv_xclipse_adpf').decode().strip(),
        'fault_counters_at_collection':call('shell','cat','/sys/kernel/gpu/gpu_info').decode().strip(),
        'gpu_temperature_at_collection':call('shell','cat','/sys/kernel/gpu/gpu_tmu').decode().strip(),
        'note':'Raw means and percentiles from the app. Capped scenes must be classified before making a speed comparison; best round is not a guaranteed steady rate.'}
(folder/(a.tag+'.json')).write_text(json.dumps(record,indent=2)+'\n')
print(json.dumps({'status':record['status'],'rows':len(rows),'summary':summary}))
