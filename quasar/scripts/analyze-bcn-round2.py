import argparse
import array
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import statistics
import struct
import subprocess

p=argparse.ArgumentParser();p.add_argument('--astc',type=Path);p.add_argument('--host-directory',type=Path);a=p.parse_args()
root=Path(__file__).resolve().parents[2];folder=root/'artifacts/bcn-round2-20261017'
sha=lambda data:hashlib.sha256(data).hexdigest()
def read(path):return json.loads(path.read_text())
def captures(data):
    result={};offset=0
    while offset<len(data):
        header=struct.unpack_from('<8I',data,offset);offset+=32
        key=header[:7];size=header[7]
        if key in result or size!=header[5]*header[6]*16 or offset+size>len(data):raise ValueError('Bad capture')
        result[key]=data[offset:offset+size];offset+=size
    return result
def astc(directory):
    r=read(directory/'results.json');executable=(a.host_directory or folder/'bc7-final-host03')/'astc-followup-host.exe'
    oracle=root/'quasar/build-bcn-storage-prototype-20261017/arm-oracle/astcenc-sse2.exe'
    spec=importlib.util.spec_from_file_location('tga',root/'quasar/scripts/test-astc-pack.py');tga=importlib.util.module_from_spec(spec);spec.loader.exec_module(tga)
    output={'runs':[],'oracle_sha256':sha(oracle.read_bytes()),'host_sha256':sha(executable.read_bytes()),'games_tested':False,'general_driver_path_accepted':False}
    for run in r['runs']:
        if run['purpose']!='quality' or run['exit']:continue
        case=run['case'];encoder='fast8' if case.startswith('bc5') and r['encoder'] in ['fast8','paired-fast8'] else 'palette' if case.startswith('bc5') and r['encoder'] in ['palette','paired'] else 'candidate' if case.startswith('bc5') else 'cooperative'
        base=directory/(run['name']+'.host');host=base.with_suffix('.host.astc');decoded=base.with_suffix('.arm.tga')
        subprocess.run([str(executable),str(directory/run['files']['source.bcn']['name']),str(host),str(run['width']),str(run['height']),'bc5' if case.startswith('bc5') else 'bc7',encoder],check=True,capture_output=True)
        gpu=directory/run['files']['astc']['name']
        if sha(gpu.read_bytes())!=run['files']['astc']['sha256']:raise ValueError('ASTC digest differs')
        equal=gpu.read_bytes()==host.read_bytes()
        if not equal:raise ValueError('GPU differs from CPU encoder model: '+run['name'])
        subprocess.run([str(oracle),'-ds' if case.startswith('bc7s') else '-dl',str(gpu),str(decoded),'-silent'],check=True,capture_output=True)
        pixels,w,h=tga.read_tga(decoded);ref=array.array('f');ref.frombytes((directory/run['files']['reference.f32']['name']).read_bytes())
        actual=array.array('f');actual.frombytes((directory/run['files']['nearest.f32']['name']).read_bytes())
        maxima=[0.0]*4;absolute=[0.0]*4;squared=[0.0]*4;thresholds={str(v):0 for v in [1/255,0.1,0.25,0.5,0.75,0.9,254/255]};alpha_lost=0;oracle_gpu=0
        srgb=lambda v:v/12.92 if v<=0.04045 else ((v+0.055)/1.055)**2.4
        for i in range(w*h):
            values=[v/255 for v in pixels[4*i:4*i+4]]
            if case.startswith('bc5'):values=[values[0],values[3],0.0,1.0]
            if case.startswith('bc7s'):values=[srgb(v) if c<3 else v for c,v in enumerate(values)]
            for c in range(4):
                delta=abs(values[c]-ref[4*i+c])*255;maxima[c]=max(maxima[c],delta);absolute[c]+=delta;squared[c]+=delta*delta
                oracle_gpu=max(oracle_gpu,abs(values[c]-actual[4*i+c])*255)
            for threshold in thresholds:thresholds[threshold]+=(values[3]>=float(threshold))!=(ref[4*i+3]>=float(threshold))
            alpha_lost+=ref[4*i+3] in [0.0,1.0] and values[3]!=ref[4*i+3]
        output['runs'].append({'name':run['name'],'case':case,'pattern':run['pattern'],'size':[w,h],'model_byte_identical':equal,'astc_sha256':sha(gpu.read_bytes()),'max_255':maxima,'mae_255':[v/(w*h) for v in absolute],'rmse_255':[(v/(w*h))**0.5 for v in squared],'alpha_threshold_mismatches':thresholds,'endpoint_alpha_lost':alpha_lost,'oracle_gpu_max_255':oracle_gpu})
    (directory/'quality-summary.json').write_text(json.dumps(output,indent=2)+'\n');print('ASTC_PARITY_AND_ORACLE',directory,len(output['runs']))
if a.astc:astc(a.astc);raise SystemExit(0)
summary={'status':'COMPLETE_WITH_DOCUMENTED_LIMITS','games_tested':False,'temperature_pause':False,'dvfs_controlled':False,'gpu_processes':0,'fault_counters_stable':True,'maximum_battery_c':0,'datasets':{},'direct_performance':{},'astc_performance':{},'bc6_parity':[]}
for path in sorted(folder.glob('*/results.json')):
    r=read(path)
    if 'initial' not in r or 'runs' not in r:continue
    summary['datasets'][path.parent.name]={'status':r['status'],'runs':len(r['runs']),'results_sha256':sha(path.read_bytes())}
    summary['gpu_processes']+=len(r['runs'])
    for run in r['runs']:
        stable=run['before']['faults']==run['after']['faults']==r['initial']['faults']
        summary['fault_counters_stable']&=stable
        summary['maximum_battery_c']=max(summary['maximum_battery_c'],run['before']['battery_c'],run['after']['battery_c'])
        if not stable:raise RuntimeError('Device fault: '+str(path))
        if run.get('purpose')!='performance':continue
        if 'codec' in run:
            for line in run['log'].splitlines():
                if not line.startswith('split_conversion ') or 'phase=warm' not in line:continue
                variant=re.search(r'variant=(\S+)',line)
                key=path.parent.name+'/'+run['codec']+'/lanes'+str(run['kernel'])+'/'+(variant[1] if variant else 'single');value=float(re.search(r'gpu_ms_per_chain=(\S+)',line)[1])
                summary['direct_performance'].setdefault(key,{'samples_ms':[]})['samples_ms'].append(value)
        elif 'case' in run:
            for fields in run['results']:
                if fields.get('record')=='storage_conversion' and fields.get('phase')=='warm':
                    key=path.parent.name+'/'+run['case']+'/'+fields.get('variant','single');group=summary['astc_performance'].setdefault(key,{'samples_ms':[],'gpu_peak_bytes':[],'compile_ms':[]})
                    group['samples_ms'].append(float(fields['gpu_ms_per_upload']));group['compile_ms'].append(float(fields['pipeline_create_ms']))
                if fields.get('record')=='storage_measured_memory':group['gpu_peak_bytes'].append(int(fields['sampled_gpu_peak_bytes']))
for groups in [summary['direct_performance'],summary['astc_performance']]:
    for group in groups.values():group['median_ms']=statistics.median(group['samples_ms'])
validation=folder/'bc6-split-validate01';r=read(validation/'results.json')
for run in r['runs']:
    if run['kernel']!=4:continue
    baseline=next(x for x in r['runs'] if x['kernel']==1 and x['codec']==run['codec'] and x['size']==run['size'])
    streams=[]
    for record in [baseline,run]:
        data=(validation/record['capture']['name']).read_bytes()
        if sha(data)!=record['capture']['sha256']:raise ValueError('Capture hash differs')
        streams.append(captures(data))
    if streams[0].keys()!=streams[1].keys():raise ValueError('Capture coverage differs')
    mismatches=[list(k) for k in streams[0] if streams[0][k]!=streams[1][k]]
    summary['bc6_parity'].append({'codec':run['codec'],'size':run['size'],'captures':len(streams[0]),'byte_identical':not mismatches,'mismatches':mismatches})
if not all(r['byte_identical'] for r in summary['bc6_parity']):raise RuntimeError('BC6 regression')
controls=read(folder/'runtime-controls01/results.json');pairs=[]
valid=[r for r in controls['runs'] if r['exit'] in [0,1] and r['results']]
for run in valid:
    if run['driver']!='candidate' or run['format']!='bc4' or run['scene']=='bench':continue
    baseline=next(x for x in valid if x['driver']=='baseline' and x['format']=='bc4' and x['scene']==run['scene'])
    pairs.append({'scene':run['scene'],'metrics_identical':run['results']==baseline['results']})
summary['bc4_controls']=pairs;summary['bc4_bench']={}
for driver in ['baseline','candidate']:
    bench=[r for r in valid if r['driver']==driver and r['scene']=='bench'];summary['bc4_bench'][driver]={'fields':[r['results'] for r in bench]}
if not all(r['metrics_identical'] for r in pairs):raise RuntimeError('BC4 changed output metrics')
summary['default_decoders_pass']=all(r['exit']==0 for r in valid if r['format']!='bc4')
summary['bc4_strict_accuracy_pass']=False
summary['bc7_general_path_accepted']=False;summary['bc6_split_transparent_integration']=False
(folder/'summary.json').write_text(json.dumps(summary,indent=2)+'\n')
print(json.dumps({k:summary[k] for k in ['status','gpu_processes','fault_counters_stable','maximum_battery_c','bc6_parity','bc4_controls','default_decoders_pass']},indent=2))
