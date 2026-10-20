"""Compare production ASTC encoders with pinned prior headers, host timings, Arm decode and GLSL compilation."""
import argparse
from collections import Counter
import hashlib
import importlib.util
import json
from pathlib import Path
import platform
import re
import statistics
import struct
import subprocess
import time

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--baseline-ref',required=True)
p.add_argument('--zig',type=Path,required=True)
p.add_argument('--astcenc',type=Path,required=True)
p.add_argument('--glslang',type=Path,required=True)
p.add_argument('--output',type=Path,required=True)
p.add_argument('--cpu',type=int,help='Pin the Windows host comparison process to one logical CPU.')
a=p.parse_args()
root=Path(__file__).resolve().parents[2]
out=a.output.resolve();out.mkdir(parents=True,exist_ok=False)
baseline=subprocess.check_output(['git','rev-parse',a.baseline_ref+'^{commit}'],cwd=root,text=True).strip()
sha=lambda data:hashlib.sha256(data).hexdigest()
names=['quasar/include/quasar_astc_bc5.h','quasar/include/quasar_astc_bc7_8x8.h',
    'quasar/include/quasar_astc_experiment.h','quasar/include/quasar_bc_decode.h',
    'quasar/include/quasar_bc_tables.h','mesa/src/compiler/glsl/bc_astc_pack.h',
    'quasar/shaders/quasar_bc_carrier.comp','quasar/shaders/quasar_bc7_astc8.comp']
inputs={}
for name in names:
    data=subprocess.check_output(['git','show',baseline+':'+name],cwd=root).replace(b'\r\n',b'\n')
    path=out/'baseline'/name;path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(data)
    inputs['baseline/'+name]=sha(data)
    data=(root/name).read_bytes().replace(b'\r\n',b'\n');inputs[name]=sha(data)
    path=out/'candidate-source'/name;path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(data)
wrappers=[]
for prior,label in [(True,'baseline'),(False,'candidate')]:
    source='#include <cstdint>\n#include <cstring>\nnamespace '+label+' {\n#include "quasar_astc_bc5.h"\n#include "quasar_astc_bc7_8x8.h"\n}\n'
    source+='extern "C" void '+label+'_bc5(const uint32_t *words,unsigned width,unsigned height,uint32_t *output) {\n'
    if prior:
        source+='int decoded[64];for(int i=0;i<64;i++)decoded[i]=(i&3)==3?255*35:0;\n'
        source+='baseline::quasar_bc_rgtc(words,0,false,decoded);baseline::quasar_bc_rgtc(words,1,false,decoded);\n'
        source+='uint32_t pixels[64];for(int i=0;i<64;i++){int x=(i>>2)&3,y=i>>4;\n'
        source+='if(x>0&&unsigned(x)>=width)pixels[i]=pixels[i-4];else if(y>0&&unsigned(y)>=height)pixels[i]=pixels[i-16];else pixels[i]=uint32_t((decoded[i]+17)/35);}\n'
        source+='auto block=baseline::quasar_astc_bc5_fast8(pixels);\n'
    else:source+='auto block=candidate::quasar_astc_bc5_blocks(words,width,height);\n'
    source+='std::memcpy(output,block.word,16);}\n'
    source+='extern "C" void '+label+'_bc7(const uint32_t *input,uint32_t *output) {uint32_t pixels[256];std::memcpy(pixels,input,sizeof(pixels));auto block='+label+'::quasar_astc_bc7_8x8(pixels);std::memcpy(output,block.word,16);}\n'
    path=out/(label+'.cpp');path.write_text(source,encoding='utf-8',newline='\n');wrappers.append(path)
sources=[out/'baseline',root]
objects=[]
common=['-std=c++17','-O2','-Wall','-Wextra','-Werror',*['-D'+n for n in [
    'HAVE___BUILTIN_FFS','HAVE___BUILTIN_FFSLL','HAVE___BUILTIN_CLZ','HAVE___BUILTIN_CLZLL',
    'HAVE___BUILTIN_CTZ','HAVE___BUILTIN_UNREACHABLE','HAVE_STRUCT_TIMESPEC']]]
for path,source_root in zip(wrappers,sources):
    obj=path.with_suffix('.o');objects.append(obj)
    command=[str(a.zig),'c++',*common,'-I'+str(source_root/'quasar/include'),
        '-I'+str(source_root/'mesa/src/compiler/glsl'),'-c',str(path),'-o',str(obj)]
    r=subprocess.run(command,capture_output=True,text=True);(out/(path.stem+'-build.log')).write_text(r.stdout+r.stderr)
    if r.returncode:raise RuntimeError(r.stderr)
executable=out/'astc-opt-host.exe'
command=[str(a.zig),'c++',*common,'-I'+str(root/'mesa/src'),'-I'+str(root/'mesa/include'),
    str(root/'quasar/tools/astc-opt-host.cpp'),*[str(obj) for obj in objects],'-o',str(executable)]
r=subprocess.run(command,capture_output=True,text=True);(out/'host-build.log').write_text(r.stdout+r.stderr)
if r.returncode:raise RuntimeError(r.stderr)
print('Built baseline and candidate host encoders',flush=True)
with (out/'host.log').open('w') as log:
    r=subprocess.run([str(executable),str(out),*([str(a.cpu)] if a.cpu is not None else [])],
        stdout=log,stderr=subprocess.STDOUT,text=True)
text=(out/'host.log').read_text()
if r.returncode or 'PASS astc_host_optimization' not in text:raise RuntimeError(text[-4000:])
bench={}
for line in text.splitlines():
    if not line.startswith('BENCH,'):continue
    _,name,round_no,old,new,checksum=line.split(',')
    bench.setdefault(name,[]).append({'round':int(round_no),'baseline_ns_per_block':float(old),
        'candidate_ns_per_block':float(new),'checksum':int(checksum)})
timings={}
for name,rows in bench.items():
    old=statistics.median(r['baseline_ns_per_block'] for r in rows)
    new=statistics.median(r['candidate_ns_per_block'] for r in rows)
    timings[name]={'baseline_ns_per_block_median':old,'candidate_ns_per_block_median':new,
        'ratio_candidate_over_baseline':new/old,'reduction_percent':100*(1-new/old),'rounds':rows}
print('Byte parity and alternating host timings passed',flush=True)
spec=importlib.util.spec_from_file_location('astc_tga',root/'quasar/scripts/test-astc-pack.py')
reader=importlib.util.module_from_spec(spec);spec.loader.exec_module(reader)
quality={}
for codec,footprint in [('bc5',4),('bc7',8)]:
    decoded=[]
    for label in ['baseline','candidate']:
        subprocess.run([str(a.astcenc),'-dl',str(out/f'{codec}-{label}.astc'),str(out/f'{codec}-{label}.tga'),'-silent'],capture_output=True,check=True)
        rgba,width,height=reader.read_tga(out/f'{codec}-{label}.tga');decoded.append(rgba)
    assert decoded[0]==decoded[1]
    assert (out/f'{codec}-baseline.astc').read_bytes()==(out/f'{codec}-candidate.astc').read_bytes()
    expected=(out/f'{codec}.rgba').read_bytes();actual=decoded[1]
    groups=[]
    for group in range(9 if codec=='bc7' else 5):
        start=group*512*footprint*footprint*4;end=(group+1)*512*footprint*footprint*4
        errors=[]
        for i in range(start,end,4):
            if codec=='bc5':errors.extend([abs(actual[i]-expected[i]),abs(actual[i+3]-expected[i+1])])
            else:errors.extend(abs(actual[i+c]-expected[i+c]) for c in range(4))
        groups.append({'group':group,'blocks':512,'max_error_255':max(errors),
            'mean_error_255':sum(errors)/len(errors),'nonzero_components':sum(e!=0 for e in errors)})
    quality[codec]={'decoded_baseline_equals_candidate':True,'groups':groups,'input_rgba_sha256':sha(expected),
        'astc_sha256':sha((out/f'{codec}-candidate.astc').read_bytes())}
print('Independent Arm decoder matched both streams',flush=True)
ops={int(value):name for name,value in re.findall(r'SpvOp(\w+)\s*=\s*(\d+)',(root/'mesa/src/compiler/spirv/spirv.h').read_text())}
shaders=[]
for prior,label in [(True,'baseline'),(False,'candidate')]:
    source_root=out/'baseline' if prior else root
    for codec in ['bc5','bc7']:
        for dim in [2,3]:
            name=f'{label}-{codec}-{dim}d';target=out/(name+'.spv')
            flags=['-DQCARRIER_ASTC5',f'-DQCARRIER_{dim}D','-DQCARRIER_IMAGE'] if codec=='bc5' else [f'-DQASTC8_{dim}D']
            source=source_root/'quasar/shaders'/('quasar_bc_carrier.comp' if codec=='bc5' else 'quasar_bc7_astc8.comp')
            command=[str(a.glslang),'-V','-O','--spirv-val','-S','comp','-I'+str(source_root/'quasar/include'),
                '-I'+str(source_root/'mesa/src/compiler/glsl'),*flags,'-o',str(target),str(source)]
            start=time.perf_counter();r=subprocess.run(command,capture_output=True,text=True);elapsed=time.perf_counter()-start
            (out/(name+'-build.log')).write_text(r.stdout+r.stderr)
            if r.returncode:raise RuntimeError(r.stdout+r.stderr)
            data=target.read_bytes();words=struct.unpack('<'+'I'*(len(data)//4),data);counts=Counter();pos=5
            while pos<len(words):
                length,op=words[pos]>>16,words[pos]&65535
                assert length>0;counts[ops.get(op,str(op))]+=1;pos+=length
            assert pos==len(words)
            shaders.append({'name':name,'status':'PASS','spirv_validation':True,'bytes':len(data),
                'instructions':sum(counts.values()),'opcodes':dict(counts),'glslang_wall_seconds':elapsed,
                'sha256':sha(data),'compile_command':command})
            print(name,'SPIR-V validated:',len(data),'bytes',flush=True)
for name in ['quasar/tools/astc-opt-host.cpp','quasar/scripts/test-astc-optimization.py','mesa/src/util/format/texcompress_bptc_tmp.h']:
    data=(root/name).read_bytes().replace(b'\r\n',b'\n');inputs[name]=sha(data)
    path=out/'candidate-source'/name;path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(data)
parity=re.search(r'PARITY bc5=(\d+) bc7=(\d+) bit_exact=1',text)
result={'status':'PASS','baseline_commit':baseline,'gpu_tested':False,'adb_used':False,
    'parity_blocks':{'bc5':int(parity[1]),'bc7':int(parity[2])},'host_timings':timings,
    'timing_method':'Same executable, separate baseline/candidate translation units, no LTO, encode-only timings, warmup and seven alternating-order rounds; CPU only.',
    'quality':quality,'shaders':shaders,'source_lf_sha256':inputs,
    'oracle_sha256':sha(a.astcenc.read_bytes()),'executable_sha256':sha(executable.read_bytes())}
result['host']={'system':platform.system(),'release':platform.release(),'machine':platform.machine(),
    'processor':platform.processor(),'python':platform.python_version(),'logical_cpu':a.cpu}
result['tools']={name:{'sha256':sha(path.read_bytes()),'version':subprocess.check_output([str(path),flag],text=True).strip()}
    for name,path,flag in [('zig',a.zig,'version'),('glslang',a.glslang,'--version'),('astcenc',a.astcenc,'-version')]}
(out/'results.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps({'status':'PASS','parity_blocks':result['parity_blocks'],'reduction_percent':{k:round(v['reduction_percent'],2) for k,v in timings.items()}}))
