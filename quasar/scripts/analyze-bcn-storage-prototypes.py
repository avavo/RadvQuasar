import argparse
import array
import hashlib
import importlib.util
import json
import math
from pathlib import Path
import statistics
import struct
import subprocess

p=argparse.ArgumentParser()
p.add_argument('directory',type=Path)
p.add_argument('--arm-reference',action='store_true')
a=p.parse_args()
root=Path(__file__).resolve().parents[2]
result=json.loads((a.directory/'results.json').read_text())
spec=importlib.util.spec_from_file_location('tga_reader',root/'quasar/scripts/test-astc-pack.py')
tga=importlib.util.module_from_spec(spec);spec.loader.exec_module(tga)
oracle=root/'quasar/build-bcn-storage-prototype-20261017/arm-oracle/astcenc-sse2.exe'
summary={'status':result['status'],'integrated_driver':False,'games_tested':False,
    'driver_sha256':result['driver_sha256'],'cases':{},'fp16_equivalence':[],
    'arm_decode_checks':[],'arm_encode_reference':[],
    'fault_counters_stable':all(run['before']['faults']==run['after']['faults']==result['initial']['faults'] for run in result['runs']),
    'battery_max_c':max(max(run['before']['battery_c'],run['after']['battery_c']) for run in result['runs']),
    'gpu_max_c':max(max(run['before']['gpu_c'],run['after']['gpu_c']) for run in result['runs'])}

def floats(path):
    data=array.array('f');data.frombytes(path.read_bytes());return data

def srgb_to_linear(value):
    return value/12.92 if value<=0.04045 else ((value+0.055)/1.055)**2.4

def linear_to_srgb(value):
    return value*12.92 if value<=0.0031308 else 1.055*value**(1/2.4)-0.055

def metrics(actual,expected,channels):
    maximum=0;squared=0;absolute=0;count=0;alpha_mismatch=0
    for offset in range(0,len(expected),4):
        for c in range(channels):
            delta=abs(actual[offset+c]-expected[offset+c]);maximum=max(maximum,delta);absolute+=delta;squared+=delta*delta;count+=1
        alpha_mismatch+=(actual[offset+3]>=0.5)!=(expected[offset+3]>=0.5)
    return {'max_abs':maximum,'max_255_scale':maximum*255,'mae':absolute/count,'rmse':math.sqrt(squared/count),
        'alpha_threshold_mismatch':alpha_mismatch}

lookup={}
for run in result['runs']:
    if run['exit']!=0 or not any(item.get('storage_prototype')=='DONE' for item in run['results']):continue
    case=run['case']
    group=summary['cases'].setdefault(case,{'conversion_samples_ms':[],'pipeline_create_samples_ms':[],
        'nearest_sampling_samples_ms':[],'linear_sampling_samples_ms':[],'quality':[]})
    lookup[(case,run['width'],run['height'],run['pattern'])]=run
    for record in run['results']:
        if record['record']=='storage_memory': group['memory']={key:int(record[key]) for key in ['steady_bytes','target_bytes','retained_original_bytes','conversion_resource_peak_bytes']}
        if record['record']=='storage_quality' and run['purpose']=='quality': group['quality'].append({'name':run['name'],**record})
        if run['purpose']=='performance':
            if record['record']=='storage_conversion' and record['phase']=='warm':
                group['conversion_samples_ms'].append(float(record['gpu_ms_per_upload']))
                group['pipeline_create_samples_ms'].append(float(record['pipeline_create_ms']))
            if record['record']=='storage_sampling': group[record['filter']+'_sampling_samples_ms'].append(float(record['gpu_ms_per_draw']))
    if case.startswith('bc6') and ('split' in case or 'only' in case) and run['purpose']=='quality':
        baseline=lookup.get((case[:4]+'-f16orig',run['width'],run['height'],run['pattern']))
        if baseline:
            for filter_name in ['nearest','linear']:
                suffix=filter_name+'.f32'
                current=a.directory/run['files'][suffix]['name'];reference=a.directory/baseline['files'][suffix]['name']
                summary['fp16_equivalence'].append({'name':run['name'],'filter':filter_name,
                    'byte_identical':current.read_bytes()==reference.read_bytes()})
    if 'astc' in case and run['purpose']=='quality' and 'astc' in run['files']:
        path=a.directory/run['files']['astc']['name']
        decoded=path.with_suffix('.arm.tga')
        subprocess.run([str(oracle),'-ds' if case.startswith('bc7s') else '-dl',str(path),str(decoded),'-silent'],check=True,capture_output=True)
        raw,width,height=tga.read_tga(decoded)
        cpu=[]
        for offset in range(0,len(raw),4):
            pixel=[value/255 for value in raw[offset:offset+4]]
            if case.startswith('bc5'): pixel=[pixel[0],pixel[3],0.0,1.0]
            if case.startswith('bc7s'): pixel=[srgb_to_linear(value) if c<3 else value for c,value in enumerate(pixel)]
            cpu.extend(pixel)
        actual=floats(a.directory/run['files']['nearest.f32']['name'])
        stats=metrics(actual,cpu,2 if case.startswith('bc5') else 4)
        original=floats(a.directory/run['files']['reference.f32']['name'])
        summary['arm_decode_checks'].append({'name':run['name'],'size':[width,height],**stats,
            'gpu_error_from_bc_source':metrics(actual,original,2 if case.startswith('bc5') else 4)})
        if a.arm_reference and width==height==128:
            reference=floats(a.directory/run['files']['reference.f32']['name'])
            pixels=[]
            for offset in range(0,len(reference),4):
                for c in range(4):
                    value=reference[offset+c]
                    if case.startswith('bc7s') and c<3:value=linear_to_srgb(value)
                    pixels.append(max(0,min(255,round(value*255))))
            input_tga=path.with_suffix('.source.tga')
            header=struct.pack('<BBBHHBHHHHBB',0,0,2,0,0,0,0,0,width,height,32,0x28)
            bgra=bytes(component for offset in range(0,len(pixels),4) for component in [pixels[offset+2],pixels[offset+1],pixels[offset],pixels[offset+3]])
            input_tga.write_bytes(header+bgra)
            for quality in ['fastest','medium']:
                encoded=path.with_suffix('.arm-'+quality+'.astc')
                command=[str(oracle),'-cs' if case.startswith('bc7s') else '-cl',str(input_tga),str(encoded),'4x4','-'+quality,'-j','2','-silent']
                if case.startswith('bc5'):command+=['-esw','rrrg']
                subprocess.run(command,check=True,capture_output=True)
                decoded=encoded.with_suffix('.tga')
                subprocess.run([str(oracle),'-ds' if case.startswith('bc7s') else '-dl',str(encoded),str(decoded),'-silent'],check=True,capture_output=True)
                raw,_,_=tga.read_tga(decoded);values=[]
                for offset in range(0,len(raw),4):
                    pixel=[value/255 for value in raw[offset:offset+4]]
                    if case.startswith('bc5'):pixel=[pixel[0],pixel[3],0.0,1.0]
                    if case.startswith('bc7s'):pixel=[srgb_to_linear(value) if c<3 else value for c,value in enumerate(pixel)]
                    values.extend(pixel)
                summary['arm_encode_reference'].append({'case':case,'pattern':run['pattern'],'quality':quality,
                    'phone_conversion_performance_measured':False,**metrics(values,reference,2 if case.startswith('bc5') else 4)})
for group in summary['cases'].values():
    for key in ['conversion','pipeline_create','nearest_sampling','linear_sampling']:
        values=group[key+'_samples_ms']
        group[key+'_median_ms']=statistics.median(values) if values else None
(a.directory/'summary.json').write_text(json.dumps(summary,indent=2)+'\n',encoding='utf-8')
print(json.dumps({'status':summary['status'],'cases':len(summary['cases']),'fp16_comparisons':len(summary['fp16_equivalence']),
    'fp16_all_identical':all(item['byte_identical'] for item in summary['fp16_equivalence']),
    'arm_decode_checks':len(summary['arm_decode_checks']),'arm_reference_encodings':len(summary['arm_encode_reference'])}))
