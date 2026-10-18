import collections
import hashlib
import json
from pathlib import Path
import statistics
import subprocess
import sys

root=Path(__file__).resolve().parents[2];work=root/'quasar/build-bcn-round3-20261017'
profile=root/'quasar/radv-integration/vendored-mesa-bcn-round3-20261017/source.json'
controls=root/'artifacts/bcn-round3-20261017/runtime-controls01/results.json'
sha=lambda data:hashlib.sha256(data).hexdigest()
subprocess.run([sys.executable,str(root/'quasar/scripts/mesa-source.py'),'--profile',str(profile)],check=True)
d=json.loads(controls.read_bytes());build=json.loads((work/'driver/quasar-radv-build-manifest.json').read_text(encoding='utf-8-sig'))
library=sha((work/'vulkan.quasar.so').read_bytes())
if not d['status'].startswith('COMPLETE') or d['drivers']['candidate']!=library:raise RuntimeError('Controls do not match candidate')
if sha(profile.read_bytes())!=build['sourceProfileSha256']:raise RuntimeError('Build profile differs')
if sha((work/'driver/src/amd/vulkan/libvulkan_radeon.so').read_bytes())!=build['artifactSha256'].lower():raise RuntimeError('Raw library differs')
stats=collections.defaultdict(list);groups={};counts=collections.Counter()
for run in d['runs']:
    if run['before']['faults']!=run['after']['faults'] or run['after']['faults']!=d['initial']['faults']:raise RuntimeError('Device fault')
    counts[(run['mode'],run['exit'])]+=1
    if run.get('classification')=='UNSUPPORTED_HARNESS_REFERENCE':continue
    if not run['mode'] and run['exit']:raise RuntimeError('Default accuracy failure')
    for q in run['results']:
        if int(q.get('guard_violations','0')):raise RuntimeError('Guard violation')
        if run['scene']=='bench':
            if 'total_ms' in q:stats[run['format']+'/'+run['driver']+'/cold_ms'].append(float(q['total_ms']))
            if 'gpu_ms_per_operation' in q:stats[run['format']+'/'+run['driver']+'/gpu_ms'].append(float(q['gpu_ms_per_operation']))
    if run['scene']!='bench':groups[(run['driver'],run['format'],run['scene'],run['mode'])]=run['results']
paired=[]
for (driver,fmt,scene,mode),values in groups.items():
    if driver=='baseline':
        other=groups.get(('candidate',fmt,scene,mode))
        if values!=other:raise RuntimeError('Output metrics changed: '+fmt+'/'+scene)
        paired.append({'format':fmt,'scene':scene,'mode':mode,'metrics_identical':True})
result={'status':'FOCUSED_RUNTIME_VALIDATED_BC4_COLUMN_DECODE','driver_sha256':library,'source_profile_sha256':sha(profile.read_bytes()),'raw_artifact_sha256':build['artifactSha256'].lower(),'build_id':json.loads(profile.read_bytes())['radv_build_id_override'],'gpu_tested':True,'games_tested':False,'full_release_regression_tested':False,'integrated_astc_encoder':False,'integrated_split_sampling':False,'new_runtime_behavior':['BC4 UNORM/SNORM column selectors with one horizontal bounds check at four lanes per block'],'inherited_runtime_specialization':['Dedicated BC4 to BC3 carrier from followup','BC6H optional lane variants from round2; default remains unchanged'],'controls_sha256':sha(controls.read_bytes()),'default_pass_processes':counts[(0,0)],'inherited_carrier_strict_fail_processes':counts[(1,1)],'unsupported_harness_attempts':counts[(0,2)],'baseline_candidate_metric_pairs':paired,'performance':{key:{'median':statistics.median(values),'samples':values} for key,values in sorted(stats.items())},'fault_counters_stable':True}
(work/'validation.json').write_text(json.dumps(result,indent=2)+'\n');print('ROUND3_RUNTIME_VALIDATED',library,result['default_pass_processes'])
