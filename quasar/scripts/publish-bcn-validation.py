"""Verify private native records and publish compact derivatives for the own BCn decoder."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import statistics

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--private', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
p.add_argument('--source-profile', type=Path, default=Path('quasar/radv-integration/vendored-mesa-independent-bcn-20261015/source.json'))
p.add_argument('--native-prefix', default='v10-')
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
work = a.private.resolve()
a.output.mkdir(parents=True, exist_ok=False)
sha = lambda b: hashlib.sha256(b).hexdigest()
driver = sha((work/'own-bptc.so').read_bytes())
def write(name, data):
    (a.output/name).write_text(json.dumps(data,indent=2,ensure_ascii=False)+'\n',encoding='utf-8',newline='\n')
def record(path):
    raw = json.loads(path.read_bytes())
    log = path.with_suffix('.log').read_bytes()
    lines = [s for s in log.decode(errors='replace').splitlines() if
             re.match(r'^(bcn_|wave_permute_|shared_array|cache_|oit_|hdr_|nbody_bench|nbody_throughput|linear_clear|gpu_only|ahb_query|render_bench|renderpass_|draw_bench|throughput_probe|instance_extensions)',s)
             and '_sample ' not in s]
    row = {'name':path.stem,'driver_sha256':raw['driver_sha256'],'probe':raw['probe'],
           'probe_sha256':raw['probe_sha256'],'exit_code':raw['exit'],
           'fault_counters_stable':raw['gpu_before']==raw['gpu_after'],
           'concurrent_faux':raw['concurrent_faux_before'] or raw['concurrent_faux_after'],
           'temperature_before_c':float(raw['temperature_before']),'temperature_after_c':float(raw['temperature_after']),
           'battery_before_c':raw.get('battery_temperature_before'),
           'configuration':{k:v for k,v in raw['environment'].items() if k.startswith(('QUASAR_','RADV_','WRAPPER_','DISABLE_BCN_','MESA_SHADER_'))},
           'source_record_sha256':sha(path.read_bytes()),'source_log_sha256':sha(log),'results':lines}
    if not row['fault_counters_stable'] or row['concurrent_faux']: raise RuntimeError('Invalid record: '+path.stem)
    return row
native = [record(p) for p in sorted(work.glob('*.json')) if p.stem.startswith(('own-bc',a.native_prefix,'wrapped-'))
          and json.loads(p.read_bytes()).get('probe')]
if len([r for r in native if r['name'].startswith('own-bc')]) != 120 or len([r for r in native if r['name'].startswith('wrapped-')]) != 18:
    raise RuntimeError('Incomplete matrix/Wrapper validation')
if any(r['exit_code'] or r['driver_sha256'] != driver for r in native): raise RuntimeError('Invalid native validation')
inputs = ['quasar/tools/vk-bcn-pattern-probe.c','quasar/tools/vk-bcn-state.inc','quasar/tools/vk-bcn-bench.inc',
          'quasar/tools/vk-scenes.c','quasar/tools/vk-async-upload.inc','quasar/tools/vk-image-memory-probe.c',
          'quasar/tools/vk-shared-array-probe.c','quasar/tools/vk-wave-permute-probe.c',
          'quasar/tools/vk-linear-clear-probe.c','quasar/tools/vk-gpu-only-swapchain-probe.c',
          'quasar/tools/vk-nbody-throughput-bench.c','quasar/tools/vk-hdr-throughput-bench.c',
          'quasar/tools/vk-oit-resolve-bench.c','quasar/tools/vk-renderpass-throughput-bench.c',
          'quasar/tests/graphics/scenes/tex-material.frag','mesa/src/util/format/texcompress_bptc_tmp.h']
write('native-results.json',{'status':'PASS','driver_sha256':driver,'records_count':len(native),
      'bcn_matrix_cases':120,'wrapper_imagecopy_cases':18,'game_tested':False,'cts_tested':False,
      'physical_scanout_tested':False,'thermal_pause_battery_c':42,'gpu_temperature_pause':False,
      'test_inputs_sha256':{s:sha((root/s).read_bytes()) for s in inputs},'records':native})
experimental = [record(p) for p in sorted(work.glob('carrier-*-mode*.json'))]
if len(experimental) != 6 or any(r['driver_sha256'] != driver for r in experimental): raise RuntimeError('Incomplete carrier experiment')
write('compressed-carriers.json',{'default_enabled':False,'classification':'QUALITY_LOSS_WITH_STRICT_ORACLE',
      'tolerance_changed':False,'records':experimental})
perf = [record(p) for p in sorted(work.glob('perf-bc*.json'))]
if len(perf) != 18 or any(r['exit_code'] for r in perf): raise RuntimeError('Incomplete performance pairs')
baseline = {r['driver_sha256'] for r in perf if r['name'].endswith('mesa-runtime')}
if len(baseline) != 1: raise RuntimeError('Mixed baselines')
summary = []
for fmt in ['bc4','bc5','bc7']:
    values = {}
    for kind in ['mesa-runtime','own-bptc']:
        matching = [r for r in perf if r['name'].startswith('perf-'+fmt+'-') and r['name'].endswith(kind)]
        if len(matching) != 3: raise RuntimeError('Pair missing')
        if kind == 'own-bptc' and any(r['driver_sha256'] != driver for r in matching): raise RuntimeError('Wrong candidate')
        numbers = [float(re.search(r'gpu_ms_per_operation=([0-9.]+)',next(s for s in r['results'] if s.startswith('bcn_bench=PASS')))[1]) for r in matching]
        values[kind] = {'runs_ms':numbers,'median_ms':statistics.median(numbers)}
    summary.append({'format':fmt,**values,'median_gpu_time_reduction_percent':100*(1-values['own-bptc']['median_ms']/values['mesa-runtime']['median_ms'])})
write('upload-performance.json',{'driver_sha256':driver,'baseline_driver_sha256':next(iter(baseline)),
      'protocol':'512x512 synthetic textures, 64 uploads per timestamp interval, three pairs per format; second pair reverses order',
      'dvfs_controlled':False,'clocks_forced':False,'games_tested':False,'whole_frame_fps_established':False,
      'summary':summary,'records':perf})
materials = json.loads((work/'material-controls/summary.json').read_bytes())
if materials['status'] != 'PASS' or materials['cases'] != 40 or materials['driver_sha256'] != driver:
    raise RuntimeError('Material comparisons incomplete')
for row in materials['records']:
    for source in row['sources']:
        for ext,key in [('json','record_sha256'),('log','log_sha256')]:
            if sha((work/'material-controls'/(source['label']+'.'+ext)).read_bytes()) != source[key]: raise RuntimeError('Material evidence changed')
write('material-comparisons.json',materials)
host = json.loads((work/'host-validation/validation.json').read_bytes())
for path, digest in host['inputs'].items():
    if sha(Path(path).read_bytes()) != digest: raise RuntimeError('Host input changed: '+path)
write('host-decoder.json',{'status':host['status'],'result':host['result'],'gpu_tested':False,'oracle':host['oracle'],
      'bc6_alpha':host['bc6_alpha'],'source_record_sha256':sha((work/'host-validation/validation.json').read_bytes()),
      'source_log_sha256':sha((work/'host-validation/validation.log').read_bytes()),
      'inputs_sha256':{Path(k).resolve().relative_to(root).as_posix():v for k,v in host['inputs'].items()}})
build = json.loads((work/'clean-comparison.json').read_bytes())
profile = a.source_profile.resolve()
source = json.loads(profile.read_bytes())
build.update(source_profile_sha256=sha(profile.read_bytes()),pipeline_cache_abi=source['pipeline_cache_abi'])
write('build.json',build)
own = ['quasar/include/quasar_bc_decode.h','quasar/include/quasar_bc_tables.h','quasar/include/quasar_meta_bc.h',
       'quasar/src/quasar_meta_bc.c','quasar/shaders/quasar_rgtc_decode.comp','quasar/shaders/quasar_bptc_decode.comp',
       'quasar/include/quasar_bc_encode.h','quasar/shaders/quasar_bc_carrier.comp']
write('bcn-origin.json',{'default':'Quasar exact RGTC/BPTC shaders and controller',
      'source_sha256':{s:sha((root/s).read_bytes()) for s in own},'format_tables':'Mesa/Intel; original notices preserved',
      'compressed_carriers':'Quasar BC3/EAC encoders; Khronos EAC format constants; optional and lossy',
      'reference_meta_and_carrier_shaders_still_compiled':False,
      'removed_source_inputs':source.get('removed_repository_inputs', []),
      'clean_room_claim':False,'exclusive_driver_authorship_claim':False})
print(json.dumps({'native_records':len(native),'material_pairs':40,'performance':summary},indent=2))
