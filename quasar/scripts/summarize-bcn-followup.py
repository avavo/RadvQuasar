import hashlib
import json
from pathlib import Path
import statistics

root=Path(__file__).resolve().parents[2]
folder=root/'artifacts/bcn-followup-20261017'
names=['bc7-device01','bc7-baseline01','bc7-mode6-legacy','bc7-mode6-cooperative',
       'split-device01','runtime-controls01','bc5-device-legacy','bc5-device-candidate']
reports={name:json.loads((folder/name/'results.json').read_text()) for name in names}
records=[run for report in reports.values() for run in report['runs']]
initial=reports[names[0]]['initial']['faults']
if not all(report['status'].startswith('COMPLETE') for report in reports.values()):raise RuntimeError('Incomplete run')
if not all(run['before']['faults']==run['after']['faults']==initial for run in records):raise RuntimeError('GPU fault changed')
sha=lambda path:hashlib.sha256(path.read_bytes()).hexdigest()

def conversion(name,case):
    values=[float(row['gpu_ms_per_upload']) for run in reports[name]['runs'] if run['case']==case and run['purpose']=='performance'
            for row in run['results'] if row['record']=='storage_conversion' and row['phase']=='warm']
    return {'samples_ms':values,'median_ms':statistics.median(values)}

summary={'status':'COMPLETE_WITH_DOCUMENTED_QUALITY_LIMITS','gpu_processes':len(records),'fault_counters':initial,
         'fault_counters_stable':True,'games_tested':False,'general_bc7_astc_path_accepted':False,
         'split_transparent_driver_integration':False,'battery_max_c':max(run['after']['battery_c'] for run in records),
         'temperature_pause_current_policy':False,'source_results_sha256':{name:sha(folder/name/'results.json') for name in names},
         'bc7':{},'bc7_mode6':{},'bc5':{}}
for case in ['bc7-astc','bc7s-astc']:
    for key,old,new in [('bc7','bc7-baseline01','bc7-device01'),('bc7_mode6','bc7-mode6-legacy','bc7-mode6-cooperative')]:
        baseline=conversion(old,case);candidate=conversion(new,case)
        summary[key][case]={'baseline':baseline,'candidate':candidate,'median_speedup':baseline['median_ms']/candidate['median_ms']}
summary['bc5']={'baseline':conversion('bc5-device-legacy','bc5-astc'),'candidate':conversion('bc5-device-candidate','bc5-astc')}
split=json.loads((folder/'split-device01/summary.json').read_text())
if len(split['comparisons'])!=4 or not all(row['byte_identical'] for row in split['comparisons']):raise RuntimeError('Split parity failure')
summary['split']={'byte_identical_captures':sum(row['captures'] for row in split['comparisons']),
                  'memory':[row for row in split['memory'] if row['name'].startswith('memory-')],
                  'conversion':{key:value for key,value in split['performance'].items() if key.endswith('-conversion')}}
control=reports['runtime-controls01']
summary['bc4']={'accuracy_against_previous':[],'cold':{}}
for scene in ['tight','mip','array','volume','imagecopy','blockcopy']:
    pairs=[run for run in control['runs'] if run['format']=='bc4' and run['scene']==scene]
    same=pairs[0]['results']==pairs[1]['results']
    if not same:raise RuntimeError('BC4 carrier changed: '+scene)
    summary['bc4']['accuracy_against_previous'].append({'scene':scene,'same_metrics':same})
for driver in ['baseline','candidate']:
    runs=[run for run in control['runs'] if run['driver']==driver and run['scene']=='bench']
    summary['bc4']['cold'][driver]={'median_total_ms':statistics.median(float(run['results'][0]['total_ms']) for run in runs),
                                  'median_warm_ms':statistics.median(float(run['results'][1]['gpu_ms_per_operation']) for run in runs)}
summary['bc4']['inherited_maximum_error_255']=2
summary['bc4']['strict_cpu_accuracy_pass']=False
summary['bc6_default_regression_cases']=sum(run['format'] in ['bc6u','bc6s'] and run['exit']==0 for run in control['runs'])
summary['bc7_gpu_host_parity']=json.loads((folder/'bc7-gpu-host-parity.json').read_text())
if not all(row['encoded_bitstream_identical'] for row in summary['bc7_gpu_host_parity']):raise RuntimeError('BC7 GPU/host mismatch')
summary['driver_sha256']=control['drivers']['candidate']
summary['release_045_sha256']=control['drivers']['baseline']
(folder/'summary.json').write_text(json.dumps(summary,indent=2)+'\n')
print(json.dumps({key:summary[key] for key in ['status','gpu_processes','fault_counters_stable','split','bc7','bc4']},indent=2))
