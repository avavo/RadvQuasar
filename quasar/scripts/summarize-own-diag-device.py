"""Validate the exact final binary against the own diagnostics lab's recorded results."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import runpy
import shutil

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--lab',type=Path,required=True)
p.add_argument('--bc123',type=Path,required=True)
p.add_argument('--evidence',type=Path,required=True)
a=p.parse_args()
root=Path(__file__).resolve().parents[2]
profile=root/'quasar/radv-integration/magellan-quasar4-own-diag/profile.json'
sha=lambda path:hashlib.sha256(path.read_bytes()).hexdigest()
build=json.loads((a.lab/'driver-build.json').read_text(encoding='utf-8'))
driver_sha=sha(a.lab/'vulkan.quasar.so')
if driver_sha!=build['driver_sha256'] or sha(profile)!=build['source_profile_sha256']:
    raise ValueError('Driver/profile changed after build')
source=Path(build['source']); manifest=json.loads(profile.read_text(encoding='utf-8'))
for name,digest in manifest['files_lf_sha256'].items():
    path=source/name
    actual=hashlib.sha256(path.read_bytes().replace(b'\r\n',b'\n')).hexdigest() if path.exists() else None
    if actual!=digest: raise ValueError('Built source changed: '+name)
for name,digest in manifest['patch_sha256'].items():
    if sha(profile.parent/name)!=digest: raise ValueError('Patch changed: '+name)
probe_hashes={}
for manifest_path in [a.lab/'parity-probes-build.json',root/'quasar/build-parity-final-bcn-filter-20261014/build-manifest.json',a.lab/'clock-probe-build.json']:
    probe_manifest=json.loads(manifest_path.read_text(encoding='utf-8-sig'))
    for item in probe_manifest['inputs']:
        if sha(Path(item['path']))!=item['sha256']: raise ValueError('Probe source changed')
    for item in probe_manifest['outputs']:
        if sha(manifest_path.parent/item['name'])!=item['sha256']: raise ValueError('Probe binary changed')
        probe_hashes[item['name']]=item['sha256']
names=['native-audit','normal-queues','secure-heap-cpu-denial','secure-allocation-budget',
       'protected-queues','protected-pipeline','matrix32','matrix64','gpa-reuse','unified-layouts']
names += ['native-'+mode for mode in ['wait1','wait2','compression','maintenance','latest','timing']]
names += ['bcn-'+fmt+'-tight' for fmt in ['bc4','bc4sn','bc5','bc5sn','bc6u','bc6s','bc7','bc7s']]
names += ['bcn-'+fmt+'-'+mode+'-v2' for fmt,mode in
          [('bc4sn','float'),('bc5sn','float'),('bc6u','float'),('bc6s','float'),
           ('bc4','linear'),('bc5','mip'),('bc6u','imagecopy'),('bc7','state'),('bc7s','mipbatch')]]
names += ['diagnostic-'+fmt+'-tight' for fmt in ['bc4','bc4sn','bc5','bc5sn','bc6u','bc6s','bc7','bc7s']]
names += ['array-'+fmt+'-'+level for level in ['0','1'] for fmt in ['bc4','bc5sn','bc6u','bc7s']]
names += ['own-quiet-bc7','own-profile-bc7','own-profile-queues','own-profile-present']
records=[]; baseline=None
for name in names:
    path=a.evidence/(name+'.json'); record=json.loads(path.read_text(encoding='utf-8'))
    if record['exit_code'] or not record['counters_stable'] or record['driver_sha256']!=driver_sha:
        raise ValueError('Invalid final execution: '+name)
    if record['source_profile_sha256'] not in {build['source_profile_sha256'],build.get('test_source_profile_sha256')}:
        raise ValueError('Test profile mismatch: '+name)
    if record['probe_sha256']!=probe_hashes[record['command'][0].removeprefix('./')]:
        raise ValueError('Test probe mismatch: '+name)
    if baseline is None: baseline=record['counters_before']
    if record['counters_before']!=baseline or record['counters_after']!=baseline:
        raise ValueError('Fault counters changed: '+name)
    log=(a.evidence/(name+'.log')).read_text(encoding='utf-8')
    if re.search(r'\b(?:FAIL|NaN)\b',log): raise ValueError('Failed result in log: '+name)
    if name.startswith(('bcn-','diagnostic-','array-')) and not re.search(r'bcn_(?:pattern|state)=PASS .*wrong=0 .*guard_violations=0',log):
        raise ValueError('BCn readback not validated: '+name)
    expected_level='1' if name.startswith('diagnostic-') or name.startswith('array-') and name.endswith('-1') else '0'
    if name.startswith(('bcn-','diagnostic-','array-')) and record['environment'].get('RADV_XCLIPSE_LOG') != expected_level:
        raise ValueError('Diagnostic mode mismatch: '+name)
    if sha(a.evidence/(name+'.android.log'))!=record['android_log_sha256']:
        raise ValueError('Android log changed: '+name)
    if name in ['own-quiet-bc7','own-profile-bc7'] and not re.search(r'bcn_pattern=PASS .*wrong=0 .*guard_violations=0',log):
        raise ValueError('Own controls changed BC pixels')
    records.append({'name':name,'record_sha256':sha(path),'log_sha256':sha(a.evidence/(name+'.log')),
                    'probe_sha256':record['probe_sha256'],'android_log_sha256':record['android_log_sha256'],'result':'PASS'})
audit=(a.evidence/'native-audit.log').read_text(encoding='utf-8')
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
 ('matrix32','queue=0 mode=matrix submission=PASS readback=PASS'),
 ('matrix64','queue=0 mode=matrix submission=PASS readback=PASS'),
 ('secure-heap-cpu-denial','cpu_mapping_denied=1'),
 ('secure-allocation-budget','secure_heap_usage=8388608 budget=67108864'),
 ('gpa-reuse','gpa_recorded_command_reuse=PASS'),('unified-layouts','unified_layouts=PASS cases=7')]:
    if token not in (a.evidence/(name+'.log')).read_text(encoding='utf-8'): raise ValueError('Result missing: '+name)
for name in ['native-wait1','native-wait2','native-compression','native-maintenance','native-latest','native-timing','own-profile-present']:
    log=(a.evidence/(name+'.log')).read_text(encoding='utf-8')
    if len(re.findall(r'native_present frame=\d+ pixels=PASS',log)) != (7 if name=='native-maintenance' else 8):
        raise ValueError('Incomplete presentation: '+name)
skipped=[]
for name in ['bcn-bc4-min-v2','bcn-bc7-max-v2']:
    record=json.loads((a.evidence/(name+'.json')).read_text(encoding='utf-8'))
    if record['exit_code']!=3 or not record['counters_stable'] or record['driver_sha256']!=driver_sha or record['counters_before']!=baseline or record['counters_after']!=baseline or 'unsupported_minmax=1' not in (a.evidence/(name+'.log')).read_text(encoding='utf-8'):
        raise ValueError('Invalid skip: '+name)
    skipped.append({'name':name,'result':'SKIP','reason':'format min/max reduction not advertised'})
native=json.loads((a.bc123/'review.json').read_text(encoding='utf-8'))
if native['result']!='PASS' or native['pairs']!=8 or native['artifacts_sha256']['vulkan.quasar.so']!=driver_sha:
    raise ValueError('Native BC1-3 comparison incomplete')
if native['counters_before']!=native['counters_after']: raise ValueError('Native BCn counters changed')
baseline_counters={key:int(value) for key,value in re.findall(r'"(GHG_S|GPF_S|GTO_S|GCF_S|GRH_S|GRF_S)":"(\d+)"',baseline)}
if baseline_counters!=native['counters_before']: raise ValueError('Fault counters changed between native runs')
inspect_result=runpy.run_path(str(root/'quasar/scripts/review-bc123-device.py'))['inspect_result']
if len(native['details'])!=8: raise ValueError('Native result count differs')
for item in native['details']:
    case=item['relative']; name=item['format']+'-'+item['variant']+'.rgba'
    stock=(a.bc123/'stock'/case/name).read_bytes(); quasar=(a.bc123/'quasar'/case/name).read_bytes()
    if stock!=quasar: raise ValueError('Native BCn pixels differ: '+case)
    if item['variant']!='tight' or item['api']!='core' or not item['exact']:
        raise ValueError('Unexpected native comparison case')
    for side,pixels in [('stock',stock),('quasar',quasar)]:
        info=inspect_result((a.bc123/side/case/'probe.log').read_text(encoding='utf-8'),pixels,item['format'],item['variant'],side=='stock')
        if info!=item[side]: raise ValueError('Native comparison evidence changed')
native.pop('serial',None)
(a.evidence/'bc123-review.json').write_text(json.dumps(native,indent=2)+'\n')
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
 'diagnostic_bc4_bc7_records':8,'array_records':8,
 'astc_option_exact_pairs':8,'astc_shader_exact_pairs':6,'astc_bc4_control_pairs':2,
 'astc_cpu_oracle':'Lossy ASTC transcoding is compared with the unchanged parent driver, not the uncompressed CPU texels; BC4 remains UNORM8 with this option',
 'setup_attempts_superseded':[]}
astc=json.loads((a.evidence/'astc-review.json').read_text(encoding='utf-8'))
if astc['status']!='PASS' or len(astc['pairs'])!=8 or astc['driver_sha256']!=driver_sha:
    raise ValueError('ASTC A/B comparison incomplete')
astc_files=[]
for pair in astc['pairs']:
    name=pair['name']; tag=json.loads((a.evidence/(name+'.json')).read_text(encoding='utf-8'))
    if tag!=pair or tag['status']!='PASS' or tag['counters']!=baseline:
        raise ValueError('Invalid ASTC pair: '+name)
    pixels=[]
    for side,expected_sha,expected_profile in [
        ('parent',astc['parent_driver_sha256'],manifest['parent_profile_sha256']),
        ('minimal',driver_sha,result['test_source_profile_sha256'])]:
        directory=a.evidence/'astc'/name/side
        record=json.loads((directory/'execution.json').read_text(encoding='utf-8'))
        if record['driver_sha256']!=expected_sha or record['source_profile_sha256']!=expected_profile or record['exit_code'] not in (0,1):
            raise ValueError('ASTC driver/profile mismatch')
        if record['probe_sha256']!=probe_hashes['vk-bcn-pattern-probe']:
            raise ValueError('ASTC probe mismatch')
        if not record['counters_stable'] or record['counters_before']!=baseline or record['counters_after']!=baseline:
            raise ValueError('ASTC fault counters changed')
        if record['environment']['RADV_XCLIPSE_BC_TRANSCODE_ASTC']!='1' or record['environment']['RADV_XCLIPSE_BC7_ASTC']!='1':
            raise ValueError('ASTC mode mismatch')
        log=(directory/'probe.log').read_text(encoding='utf-8')
        match=re.search(r'bcn_pattern=(PASS|FAIL) format=(\S+) variant=tight size=(\d+)x(\d+) wrong=(\d+) .*guard_violations=(\d+)',log)
        if not match or int(match[6]) or 'bcn_queries=PASS' not in log:
            raise ValueError('Invalid ASTC readback')
        readback=directory/(match[2]+'-tight.rgba')
        data=readback.read_bytes()
        if len(data)!=int(match[3])*int(match[4])*4:
            raise ValueError('Invalid ASTC byte count')
        selected_variant='unorm8' if match[2]=='bc4' else 'astc'
        if record['environment']['RADV_XCLIPSE_LOG']=='1' and '[BCCOMPILE] variant='+selected_variant not in (directory/'android.log').read_text(encoding='utf-8'):
            raise ValueError('Selected shader not observed')
        expected=next(item for item in pair['executions'] if item['side']==side)
        if expected['rgba_sha256']!=sha(readback) or expected['driver_sha256']!=expected_sha or expected['cpu_oracle_status']!=match[1] or expected['cpu_wrong_pixels']!=int(match[5]):
            raise ValueError('ASTC readback changed')
        pixels.append(data)
        for file in directory.iterdir():
            if file.is_file(): astc_files.append({'path':file.relative_to(a.evidence).as_posix(),'sha256':sha(file)})
    if pixels[0]!=pixels[1]: raise ValueError('ASTC parent pixels differ: '+name)
    astc_files.append({'path':name+'.json','sha256':sha(a.evidence/(name+'.json'))})
astc_files.append({'path':'astc-review.json','sha256':sha(a.evidence/'astc-review.json')})
result['astc_artifacts']=astc_files
result['bc123_review_sha256']=sha(a.evidence/'bc123-review.json')
result['skipped_artifacts']=[{'path':name+'.'+suffix,'sha256':sha(a.evidence/(name+'.'+suffix))}
    for name in ['bcn-bc4-min-v2','bcn-bc7-max-v2'] for suffix in ['json','log']]
quiet=(a.evidence/'own-quiet-bc7.android.log').read_text(encoding='utf-8')
if '[BCCOMPILE]' in quiet or '[QPROFILE]' in quiet: raise ValueError('Own disabled controls emitted instrumentation')
profile_log=(a.evidence/'own-profile-bc7.android.log').read_text(encoding='utf-8')
if '[BCCOMPILE] variant=unorm8' not in profile_log or '[QPROFILE]' not in profile_log:
    raise ValueError('Own enabled controls did not activate instrumentation')
for field in ['cpu_decode_ns','cpu_pipeline_ns','cpu_compile_ns']:
    if not any(int(value)>0 for value in re.findall(field+r'=(\d+)',profile_log)):
        raise ValueError('CPU accounting missing: '+field)
for name in ['own-profile-queues','own-profile-present']:
    if '[QPROFILE]' not in (a.evidence/(name+'.android.log')).read_text(encoding='utf-8'):
        raise ValueError('Runtime profiler hook missing: '+name)
clock_record=json.loads((a.evidence/'clock-platform.json').read_text(encoding='utf-8'))
clock_log=(a.evidence/'clock-platform.log').read_text(encoding='utf-8')
clock_android=(a.evidence/'clock-platform.android.log').read_text(encoding='utf-8')
if clock_record['exit_code'] or not clock_record['counters_stable'] or clock_record['counters_before']!=baseline or clock_record['counters_after']!=baseline:
    raise ValueError('Native CPU platform probe failed')
if clock_record['driver_sha256']!=driver_sha or clock_record['source_profile_sha256']!=result['test_source_profile_sha256'] or clock_record['probe_sha256']!=probe_hashes['quasar-diagnostics-probe']:
    raise ValueError('Native CPU platform probe identity differs')
if sha(a.evidence/'clock-platform.android.log')!=clock_record['android_log_sha256']:
    raise ValueError('Native CPU platform log changed')
if 'quasar_clock_probe=PASS' not in clock_log or 'threads=64' not in clock_log:
    raise ValueError('CPU/platform clock separation not proven')
reports=[line for line in clock_android.splitlines() if '[QPROFILE]' in line]
if len(reports)!=64: raise ValueError('Native thread reports incomplete')
seen=set()
for line in reports:
    match=re.search(r'submit_ns=(\d+) submits=1 ',line)
    if not match: raise ValueError('Native thread accounting changed')
    seen.add(int(match[1]))
if seen!=set(range(1,65)): raise ValueError('Native per-thread state leaked')
result['own_controls_passed']=4
result['native_platform_clock_probe']={'status':'PASS','threads':64,'separate_cpu_and_wall_clocks':True}
result['platform_probe_artifacts']=[{'path':'clock-platform.'+suffix,'sha256':sha(a.evidence/('clock-platform.'+suffix))}
    for suffix in ['json','log','android.log']]
(a.evidence/'validation.json').write_text(json.dumps(result,indent=2)+'\n')
print(f"own_diag_gpu_validation=PASS records={len(records)} exact_native_pairs=8 exact_astc_pairs=8 skips=2 driver={driver_sha[:12]}")
