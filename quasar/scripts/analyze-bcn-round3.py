import collections
import hashlib
import json
from pathlib import Path
import re
import statistics

root=Path(__file__).resolve().parents[2];folder=root/'artifacts/bcn-round3-20261017'
sha=lambda data:hashlib.sha256(data).hexdigest()
summary={'status':'COMPLETE_WITH_DOCUMENTED_LIMITS','games_tested':False,'dvfs_controlled':False,'temperature_pause':False,'gpu_processes':0,'fault_counters_stable':True,'fault_events':[],'maximum_battery_c':0,'datasets':{},'host_datasets':{},'timings':{},'memory_peaks':{}}
def stats(values):return {'samples':len(values),'median_ms':statistics.median(values),'min_ms':min(values),'max_ms':max(values),'values_ms':values}
for path in sorted(folder.glob('*/results.json')):
    data=json.loads(path.read_bytes());name=path.parent.name
    rejected=None
    if not data.get('status','').startswith('COMPLETE'):
        classification=path.parent/'classification.json'
        if not classification.exists():raise RuntimeError('Incomplete dataset: '+name)
        rejected=json.loads(classification.read_bytes())
        if rejected['status']!='REJECTED_GPU_TIMEOUT' or rejected['results_sha256']!=sha(path.read_bytes()):raise RuntimeError('Unclassified failure: '+name)
    if 'initial' not in data:
        summary['host_datasets'][name]={'status':data['status'],'runs':len(data['runs']),'results_sha256':sha(path.read_bytes()),'gpu_tested':False}
        continue
    summary['datasets'][name]={'status':data['status'],'runs':len(data['runs']),'results_sha256':sha(path.read_bytes())}
    if rejected:summary['datasets'][name]['rejection']=rejected
    summary['gpu_processes']+=len(data['runs']);timings=collections.defaultdict(list)
    for run in data['runs']:
        stable=run['before']['faults']==run['after']['faults']==data['initial']['faults']
        summary['fault_counters_stable']&=stable
        if not stable:
            summary['fault_events'].append({'dataset':name,'run':run['name'],'before':run['before']['faults'],'after':run['after']['faults']})
            if not rejected:raise RuntimeError('Unexpected fault counter increase: '+name)
        summary['maximum_battery_c']=max(summary['maximum_battery_c'],run['before']['battery_c'],run['after']['battery_c'])
        if 'log' in run:
            records=[{'record':line.split()[0],**dict(re.findall(r'(\w+)=(\S+)',line))} for line in run['log'].splitlines()]
        else:records=run['results']
        for record in records:
            if record.get('record')=='storage_conversion' and record.get('phase')=='first' and run.get('purpose')=='performance':timings[run['case']+'/cold_pipeline'].append(float(record['pipeline_create_ms']))
            if record.get('record') in ['storage_measured_memory','bc4_memory']:
                summary['memory_peaks'].setdefault(name,[]).append({'name':run['name'],**record})
            if record.get('phase')=='warm':
                if 'gpu_ms_per_upload' in record and run.get('purpose')=='performance':timings[run.get('case',run.get('format','unknown'))+'/'+record.get('variant','single')].append(float(record['gpu_ms_per_upload']))
                if 'gpu_ms_per_chain' in record and run.get('purpose')=='performance':timings[run['codec']+'/lanes'+str(run['kernel'])+'/'+record.get('variant','single')].append(float(record['gpu_ms_per_chain']))
                if record.get('record')=='bc4_kernel' and run.get('trial'):timings[run['sign']+'/method'+record['method']].append(float(record['gpu_ms']))
            if 'bcn_bench' in record:timings[run['format']+'/'+run['driver']+'/upload'].append(float(record['gpu_ms_per_operation']))
            if 'bcn_cold_upload' in record or 'total_ms' in record and run.get('scene')=='bench':
                if 'total_ms' in record:timings[run['format']+'/'+run['driver']+'/cold'].append(float(record['total_ms']))
    summary['timings'][name]={key:stats(values) for key,values in sorted(timings.items())}
    quality=path.parent/'quality-summary.json'
    if quality.exists():
        q=json.loads(quality.read_bytes());summary['datasets'][name]['quality_summary_sha256']=sha(quality.read_bytes())
        summary['datasets'][name]['oracle_captures']=len(q['runs'])
        summary['datasets'][name]['all_model_byte_identical']=all(v['model_byte_identical'] for v in q['runs'])
table=[]
for codec,label,baseline,original,converted in [
    ('BC4','R8',24,8,16),('BC4','BC3',24,8,16),
    ('BC5','RG8',48,16,32),('BC5','ASTC 4x4',48,16,16),
    ('BC6H','RGBA16F + original',144,16,128),('BC6H','RGBA16F only',144,0,128),
    ('BC6H','RG16F + R16F + original',144,16,96),('BC6H','RGB9E5 + original',144,16,64),
    ('BC7','RGBA8',80,16,64),('BC7','ASTC 4x4',80,16,16)]:
    total=original+converted
    table.append({'codec':codec,'representation':label,'original_mib':original,'converted_mib':converted,'total_mib':total,'saved_mib':baseline-total,'saved_percent':100*(baseline-total)/baseline})
summary['texture_memory']={'size':[4096,4096],'mips':1,'is_total_game_ram':False,'is_conversion_peak':False,'payload_estimates':True,'rows':table}
if summary['fault_events']:summary['status']='COMPLETE_CHARACTERIZATION_WITH_REJECTED_GPU_TIMEOUT'
recovery=folder/'recovery-control01.json'
if recovery.exists():summary['recovery_control']=json.loads(recovery.read_bytes())
summary['compiler_diagnostics']={}
summary['diagnostic_gpu_processes']=0
for diagnostic in sorted(folder.glob('shader-stats*/statistics.json')):
    data=json.loads(diagnostic.read_bytes())
    group={'status':data['status'],'statistics_sha256':sha(diagnostic.read_bytes()),'runs':[]}
    for run in data['runs']:
        log=diagnostic.parent/(run['name']+'.log')
        if sha(log.read_bytes())!=run['log_sha256']:raise RuntimeError('Diagnostic log changed: '+str(log))
        if run['exit'] or run['before_faults']!=run['after_faults']:
            raise RuntimeError('Compiler diagnostic failed: '+str(log))
        # One stats section can contain a compute shader or a graphics stage.
        shaders=[]
        for section in log.read_text().split('*** SHADER STATS ***')[1:]:
            body=section.split('********************',1)[0]
            shaders.append({key:int(value) for key,value in re.findall(
                r'^(SGPRs|VGPRs|Spilled SGPRs|Spilled VGPRs|Code size|Scratch size|Subgroups per SIMD): (\d+)$',body,re.M)})
        group['runs'].append({'name':run['name'],'faults':run['after_faults'],'shader_stats':shaders})
    summary['diagnostic_gpu_processes']+=len(group['runs'])
    summary['compiler_diagnostics'][diagnostic.parent.name]=group
summary['oracle_captures']=sum(v.get('oracle_captures',0) for v in summary['datasets'].values())
(folder/'summary.json').write_text(json.dumps(summary,indent=2)+'\n');print('ROUND3_SUMMARY',summary['gpu_processes'],summary['fault_counters_stable'],summary['maximum_battery_c'])
for dataset,timings in summary['timings'].items():
    print(dataset,{key:round(v['median_ms'],6) for key,v in timings.items()})
