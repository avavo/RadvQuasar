import argparse
import hashlib
import json
from pathlib import Path
import re
import statistics
import struct

p=argparse.ArgumentParser();p.add_argument('directory',type=Path);a=p.parse_args()
result=json.loads((a.directory/'results.json').read_text())
summary={'status':result['status'],'real_decoder_source':True,'transparent_driver_integration':False,'games_tested':False,
         'gpu_runs':len(result['runs']),'comparisons':[],'memory':[],'performance':{}}
lookup={}

def captures(data):
    items={};offset=0
    while offset<len(data):
        if len(data)-offset<32:raise RuntimeError('Truncated capture header')
        header=struct.unpack_from('<8I',data,offset);offset+=32
        key=tuple(header[:7]);length=header[7]
        if length!=header[5]*header[6]*16 or len(data)-offset<length or key in items:raise RuntimeError('Invalid capture')
        items[key]=data[offset:offset+length];offset+=length
    return items

for run in result['runs']:
    if run['exit']:continue
    name=run['name'];key=(*run['size'],run['sign'])
    if run['purpose']=='quality':
        if 'capture' not in run:continue
        data=(a.directory/run['capture']['name']).read_bytes()
        if hashlib.sha256(data).hexdigest()!=run['capture']['sha256']:raise RuntimeError('Capture digest differs')
        lookup[(run['layout'],*key)]=captures(data)
    for line in run['log'].splitlines():
        if line.startswith(('split_memory ','split_measured_memory ')):
            summary['memory'].append({'name':name,'kind':line.split()[0],**dict(re.findall(r'(\w+)=(\S+)',line))})
        if run['purpose']=='performance' and line.startswith(('split_conversion ','split_sampling ')):
            fields=dict(re.findall(r'(\w+)=(\S+)',line))
            if line.startswith('split_conversion ') and fields['phase']!='warm':continue
            metric=(f"{run['layout']}-{run['sign']}-conversion" if 'phase' in fields else
                    f"{run['layout']}-{run['sign']}-op{fields['operation']}-c{fields['component']}-f{fields['filter']}")
            value=float(fields['gpu_ms_per_chain' if 'phase' in fields else 'gpu_ms_per_draw'])
            summary['performance'].setdefault(metric,{'samples_ms':[]})['samples_ms'].append(value)
for (layout,w,h,sign),candidate in lookup.items():
    if layout!='split':continue
    baseline=lookup.get(('f16',w,h,sign))
    if baseline is None:continue
    if candidate.keys()!=baseline.keys():raise RuntimeError('Capture coverage differs')
    mismatches=[list(key) for key in candidate if candidate[key]!=baseline[key]]
    summary['comparisons'].append({'size':[w,h],'sign':sign,'captures':len(candidate),'byte_identical':not mismatches,'mismatches':mismatches})
for group in summary['performance'].values():group['median_ms']=statistics.median(group['samples_ms'])
summary['fault_counters_stable']=bool(result['runs']) and all(r['before']['faults']==r['after']['faults']==result['initial']['faults'] for r in result['runs'])
(a.directory/'summary.json').write_text(json.dumps(summary,indent=2)+'\n')
print(json.dumps({k:v for k,v in summary.items() if k not in ['memory','performance']},indent=2))
