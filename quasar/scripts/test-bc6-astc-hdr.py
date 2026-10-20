"""Build the HDR prototype and check its actual bitstream with Arm's independent HDR decoder."""
import argparse
from array import array
import hashlib
import importlib.util
import json
import math
from pathlib import Path
import re
import struct
import subprocess

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--zig',type=Path,required=True)
p.add_argument('--astcenc',type=Path,required=True)
p.add_argument('--glslang',type=Path,required=True)
p.add_argument('--output',type=Path,required=True)
a=p.parse_args();root=Path(__file__).resolve().parents[2]
out=a.output.resolve();out.mkdir(parents=True,exist_ok=False)
sha=lambda data:hashlib.sha256(data).hexdigest()
def run(name,command):
    result=subprocess.run([str(v) for v in command],cwd=root,capture_output=True,text=True)
    (out/(name+'.log')).write_text(result.stdout+result.stderr,encoding='utf-8',newline='\n')
    if result.returncode:raise RuntimeError(name+': '+result.stdout+result.stderr)
    return result.stdout
exe=out/'bc6-astc-hdr-host.exe'
flags=['-D'+v for v in ['HAVE___BUILTIN_FFS','HAVE___BUILTIN_FFSLL','HAVE___BUILTIN_CLZ',
    'HAVE___BUILTIN_CLZLL','HAVE___BUILTIN_CTZ','HAVE___BUILTIN_UNREACHABLE','HAVE_STRUCT_TIMESPEC']]
run('host-build',[a.zig,'c++','-std=c++17','-O2','-Wall','-Wextra','-Werror',*flags,
    '-Imesa/src','-Imesa/include','-Iquasar/include','-Imesa/src/compiler/glsl',
    'quasar/tools/bc6-astc-hdr-host.cpp','-o',exe])
log=run('host',[exe,out]);assert 'PASS hdr_host' in log
run('arm-decode',[a.astcenc,'-dh',out/'corpus.astc',out/'decoded.exr','-silent'])
run('arm-baseline-decode',[a.astcenc,'-dh',out/'baseline.astc',out/'baseline-decoded.exr','-silent'])
spec=importlib.util.spec_from_file_location('hdr_exr',root/'quasar/scripts/astc-hdr-exr.py')
exr=importlib.util.module_from_spec(spec);spec.loader.exec_module(exr)
decoded,width,height=exr.read_half_rgba(out/'decoded.exr')
baseline,baseline_width,baseline_height=exr.read_half_rgba(out/'baseline-decoded.exr')
assert (baseline_width,baseline_height)==(width,height)
model=(out/'model.rgba16').read_bytes();source=(out/'source.rgba16').read_bytes()
assert len(decoded)==len(model)==len(source)==width*height*8
assert decoded==model,'Independent Arm HDR decode differs from the bitstream model.'
assert decoded[:0x7c00*16*8]==source[:0x7c00*16*8],'Constant FP16 HDR values changed.'
(out/'decoded.rgba16').write_bytes(decoded)
src=array('H');src.frombytes(source);dst=array('H');dst.frombytes(decoded);old=array('H');old.frombytes(baseline)
half=lambda bits:struct.unpack('<e',struct.pack('<H',bits))[0]
groups=[]
for name,first,count in re.findall(r'GROUP (\S+) first=(\d+) blocks=(\d+)',log):
    start,end=int(first)*16*4,(int(first)+int(count))*16*4
    maximum=0.0;absolute=0.0;squared=0.0;baseline_squared=0.0;changed=0;peak=0.0;components=0
    for pos in range(start,end,4):
        for c in range(3):
            s,d=half(src[pos+c]),half(dst[pos+c]);assert math.isfinite(d) and d>=0
            error=abs(s-d);maximum=max(maximum,error);absolute+=error;changed+=s!=d;peak=max(peak,d)
            stops=math.log2((d+2**-24)/(s+2**-24));squared+=stops*stops;components+=1
            baseline_stops=math.log2((half(old[pos+c])+2**-24)/(s+2**-24));baseline_squared+=baseline_stops*baseline_stops
    groups.append({'name':name,'blocks':int(count),'maximum_absolute_error':maximum,
        'mean_absolute_error':absolute/components,'rms_log2_error_stops':math.sqrt(squared/components),
        'baseline_rms_log2_error_stops':math.sqrt(baseline_squared/components),
        'changed_rgb_components':changed,'decoded_peak':peak})
bench=re.search(r'BENCH blocks=(\d+) repetitions=(\d+) samples=(\d+) baseline_median_ms=([\d.]+) candidate_median_ms=([\d.]+)',log)
assert bench
modes=re.search(r'MODES base8=(\d+) single16=(\d+) dual_r=(\d+) dual_g=(\d+) dual_b=(\d+)',log)
assert modes and all(int(value)>0 for value in modes.groups())
run('shader-build',[a.glslang,'-V','-O','--spirv-val','-S','comp',
    '-Iquasar/include','-Imesa/src/compiler/glsl','-o',out/'encoder.spv',
    'quasar/shaders/quasar_bc6_astc_hdr_test.comp'])
sources=['quasar/include/quasar_astc_hdr.h','quasar/include/quasar_bc_decode.h','quasar/include/quasar_bc_tables.h',
    'mesa/src/compiler/glsl/bc_astc_pack.h','mesa/src/util/format/texcompress_bptc_tmp.h',
    'quasar/tools/bc6-astc-hdr-host.cpp','quasar/shaders/quasar_bc6_astc_hdr_test.comp',
    'quasar/scripts/test-bc6-astc-hdr.py','quasar/scripts/astc-hdr-exr.py']
result={'status':'PASS','scope':'HDR encoder prototype, not a driver sampling feature.',
    'gpu_encoder_tested':False,'gpu_hdr_sampling_tested':False,'integrated_driver':False,
    'blocks':len((out/'corpus.astc').read_bytes()[16:])//16,'exact_constant_blocks':0x7c00,
    'half_log_round_trip_cases':0x7c00,'invalid_or_negative_patterns_rejected':65536-0x7c00,
    'gpu_fixture_cases':(out/'gpu-input.bin').stat().st_size//32,
    'arm_half_output_equals_local_model':True,'spirv_validated':True,
    'quality_suitable_for_general_use':False,'quality':groups,'source_lf_sha256':{
        n:sha((root/n).read_bytes().replace(b'\r\n',b'\n')) for n in sources},
    'tools':{n:sha(path.read_bytes()) for n,path in [('zig',a.zig),('astcenc',a.astcenc),('glslang',a.glslang)]},
    'files_sha256':{path.name:sha(path.read_bytes()) for path in out.iterdir() if path.is_file()}}
result['selected_modes']=dict(zip(['base8','single16','dual_r','dual_g','dual_b'],map(int,modes.groups())))
result['endpoint_quantization_nearest_cases']=256
result['benchmark']={'scope':'Host CPU only, five synthetic corpora excluding the exhaustive constant corpus, not GPU or game timing.',
    'blocks':int(bench[1]),'repetitions':int(bench[2]),'samples':int(bench[3]),
    'baseline_median_ms':float(bench[4]),'candidate_median_ms':float(bench[5])}
(out/'results.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps({'status':'PASS','blocks':result['blocks'],'exact_constants':result['exact_constant_blocks'],
    'gpu_fixtures':result['gpu_fixture_cases'],'quality':groups}))
