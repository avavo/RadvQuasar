"""Validate the exact final binary against the parity lab's recorded results."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--lab',type=Path,required=True)
p.add_argument('--bc123',type=Path,required=True)
p.add_argument('--evidence',type=Path,required=True)
a=p.parse_args()
root=Path(__file__).resolve().parents[2]
profile=root/'quasar/radv-integration/magellan-quasar4-parity/profile.json'
sha=lambda path:hashlib.sha256(path.read_bytes()).hexdigest()
build=json.loads((a.lab/'driver-build.json').read_text())
driver_sha=sha(a.lab/'vulkan.quasar.so')
if driver_sha!=build['driver_sha256'] or sha(profile)!=build['source_profile_sha256']:
    raise ValueError('Driver/profile changed after build')
source=Path(build['source']); manifest=json.loads(profile.read_text())
for name,digest in manifest['files_lf_sha256'].items():
    path=source/name
    actual=hashlib.sha256(path.read_bytes().replace(b'\r\n',b'\n')).hexdigest() if path.exists() else None
    if actual!=digest: raise ValueError('Built source changed: '+name)
for name,digest in manifest['patch_sha256'].items():
    if sha(profile.parent/name)!=digest: raise ValueError('Patch changed: '+name)
names=['native-audit','normal-queues','secure-heap-cpu-denial','secure-allocation-budget',
       'protected-queues','protected-pipeline','matrix32','matrix64','gpa-reuse','unified-layouts']
names += ['native-'+mode for mode in ['wait1','wait2','compression','maintenance','latest','timing']]
names += ['bcn-'+fmt+'-tight' for fmt in ['bc4','bc4sn','bc5','bc5sn','bc6u','bc6s','bc7','bc7s']]
names += ['bcn-'+fmt+'-'+mode+'-v2' for fmt,mode in
          [('bc4sn','float'),('bc5sn','float'),('bc6u','float'),('bc6s','float'),
           ('bc4','linear'),('bc5','mip'),('bc6u','imagecopy'),('bc7','state'),('bc7s','mipbatch')]]
records=[]; baseline=None
for name in names:
    path=a.evidence/(name+'.json'); record=json.loads(path.read_text())
    if record['exit_code'] or not record['counters_stable'] or record['driver_sha256']!=driver_sha:
        raise ValueError('Invalid final execution: '+name)
    if record['source_profile_sha256'] not in {build['source_profile_sha256'],build.get('test_source_profile_sha256')}:
        raise ValueError('Test profile mismatch: '+name)
    if baseline is None: baseline=record['counters_before']
    if record['counters_before']!=baseline or record['counters_after']!=baseline:
        raise ValueError('Fault counters changed: '+name)
    log=(a.evidence/(name+'.log')).read_text()
    if re.search(r'\b(?:FAIL|NaN)\b',log): raise ValueError('Failed result in log: '+name)
    if name.startswith('bcn-') and not re.search(r'bcn_(?:pattern|state)=PASS .*wrong=0 .*guard_violations=0',log):
        raise ValueError('BCn readback not validated: '+name)
    records.append({'name':name,'record_sha256':sha(path),'log_sha256':sha(a.evidence/(name+'.log')),
                    'probe_sha256':record['probe_sha256'],'result':'PASS'})
audit=(a.evidence/'native-audit.log').read_text()
extensions=['VK_EXT_cooperative_matrix_maintenance1','VK_EXT_image_compression_control_swapchain',
 'VK_EXT_pipeline_protected_access','VK_EXT_present_timing','VK_KHR_cooperative_matrix',
 'VK_KHR_present_id','VK_KHR_present_id2','VK_KHR_present_wait','VK_KHR_present_wait2',
 'VK_KHR_swapchain_maintenance1','VK_KHR_unified_image_layouts','VK_AMD_gpa_interface',
 'VK_EXT_present_mode_fifo_latest_ready']
if any('extension='+name+' supported=1' not in audit for name in extensions):
    raise ValueError('Missing requested extension')
for item in ['flags=31 type=1','protectedMemory=1','pipelineProtectedAccess=1',
             'unifiedImageLayouts=1','heap=1 size=67108864','queue_family=0 count=4 flags=31']:
    if item not in audit: raise ValueError('Missing capability: '+item)
formats=sorted(map(int,re.findall(r'bcn_format=(\d+) optimal=0x[1-9a-f]',audit)))
if formats!=list(range(131,147)): raise ValueError('BCn format coverage incomplete')
for name,token in [('normal-queues','queue=3 mode=queues submission=PASS readback=PASS'),
 ('protected-queues','queue=3 mode=protected submission=PASS'),
 ('protected-pipeline','mode=protected-matrix submission=PASS'),
 ('secure-heap-cpu-denial','cpu_mapping_denied=1'),
 ('secure-allocation-budget','secure_heap_usage=8388608 budget=67108864'),
 ('gpa-reuse','gpa_recorded_command_reuse=PASS'),('unified-layouts','unified_layouts=PASS cases=7')]:
    if token not in (a.evidence/(name+'.log')).read_text(): raise ValueError('Result missing: '+name)
for name in ['native-wait1','native-wait2','native-compression','native-maintenance','native-latest','native-timing']:
    log=(a.evidence/(name+'.log')).read_text()
    if len(re.findall(r'native_present frame=\d+ pixels=PASS',log)) != (7 if name=='native-maintenance' else 8):
        raise ValueError('Incomplete presentation: '+name)
skipped=[]
for name in ['bcn-bc4-min-v2','bcn-bc7-max-v2']:
    record=json.loads((a.evidence/(name+'.json')).read_text())
    if record['exit_code']!=3 or not record['counters_stable'] or 'unsupported_minmax=1' not in (a.evidence/(name+'.log')).read_text():
        raise ValueError('Invalid skip: '+name)
    skipped.append({'name':name,'result':'SKIP','reason':'format min/max reduction not advertised'})
native=json.loads((a.bc123/'review.json').read_text())
if native['result']!='PASS' or native['pairs']!=8 or native['artifacts_sha256']['vulkan.quasar.so']!=driver_sha:
    raise ValueError('Native BC1-3 comparison incomplete')
if native['counters_before']!=native['counters_after']: raise ValueError('Native BCn counters changed')
for item in native['details']:
    case=item['relative']; name=item['format']+'-'+item['variant']+'.rgba'
    stock=(a.bc123/'stock'/case/name).read_bytes(); quasar=(a.bc123/'quasar'/case/name).read_bytes()
    if stock!=quasar: raise ValueError('Native BCn pixels differ: '+case)
shutil.copy2(a.bc123/'review.json',a.evidence/'bc123-review.json')
preserved=[]
for side in ['stock','quasar']:
    for path in (a.bc123/side).rglob('*'):
        if path.is_file():
            dest=a.evidence/'bc123'/side/path.relative_to(a.bc123/side)
            dest.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(path,dest)
            preserved.append({'path':str(dest.relative_to(a.evidence)).replace('\\','/'),'sha256':sha(dest)})
result={'status':'PASS','device':'SM-S926B / Xclipse 940','driver_sha256':driver_sha,
 'test_source_profile_sha256':build.get('test_source_profile_sha256',build['source_profile_sha256']),
 'release_source_profile_sha256':build['source_profile_sha256'],'source_replay':'PASS',
 'metadata_only_profile_update':build.get('metadata_only_profile_update',False),
 'gpu_tested':True,'game_tested':False,'cts_tested':False,'requested_extensions':extensions,
 'requested_extensions_present':len(extensions),'bcn_format_ids':formats,
 'device_type':1,'queue_families':[{'flags':31,'count':4}],
 'protectedMemory':True,'pipelineProtectedAccess':True,'secure_heap_bytes':67108864,
 'native_bc4_silicon':'INCONCLUSIVE; user invalidated equal-endpoint external proof',
 'bcn_implementation':{'BC1-BC3':'native','BC4-BC7':'GPU compute decode'},
 'native_bc123_exact_pairs':8,'passed_records':records,'skipped_records':skipped,
 'native_readbacks':preserved,'counters':baseline,'counters_stable':True,
 'present_timing_physical_scanout_tested':False,'present_timing_stage_timestamps_available':False,
 'superseded_oracle_results':[
  {'log':'bcn-bc1s-tight.log','reason':'CPU approximation replaced by exact stock comparison; tolerance not enlarged'},
  {'log':'bcn-bc4-linear.log','reason':'Unfiltered CPU texels were the wrong oracle; corrected bilinear reference passes'}]}
(a.evidence/'validation.json').write_text(json.dumps(result,indent=2)+'\n')
print(f"parity_validation=PASS records={len(records)} exact_native_pairs=8 skips=2 driver={driver_sha[:12]}")
