import argparse
import array
import hashlib
import importlib.util
import json
import math
from pathlib import Path
import subprocess

p=argparse.ArgumentParser()
p.add_argument('--output',type=Path,required=True)
p.add_argument('--structure',action='store_true')
p.add_argument('--cooperative',action='store_true')
p.add_argument('--round2',action='store_true')
p.add_argument('--input-directory',type=Path)
p.add_argument('--palette',action='store_true')
p.add_argument('--fast8',action='store_true')
p.add_argument('--define',action='append',default=[])
a=p.parse_args()
root=Path(__file__).resolve().parents[2]
a.output.mkdir(parents=True,exist_ok=False)
zig=Path('C:/Users/usuario/tools/zigx/zig-x86_64-windows-0.15.2/zig.exe')
oracle=root/'quasar/build-bcn-storage-prototype-20261017/arm-oracle/astcenc-sse2.exe'
executable=a.output.resolve()/'astc-followup-host.exe'
subprocess.run([str(zig),'c++','-std=c++17','-O2','-Wall','-Wextra','-Werror',
                *(['-DQASTC_ROUND2_BUILD'] if a.round2 else []),
                *['-D'+value for value in a.define],
                '-I'+str(root/'quasar/include'),'-I'+str(root/'mesa/src/compiler/glsl'),
                '-I'+str(root/'quasar/tests/graphics/scenes'),
                str(root/'quasar/tools/astc-followup-host.cpp'),'-o',str(executable)],check=True)
spec=importlib.util.spec_from_file_location('tga',root/'quasar/scripts/test-astc-pack.py')
tga=importlib.util.module_from_spec(spec);spec.loader.exec_module(tga)
data=a.input_directory or root/'artifacts/bcn-storage-prototypes-20261017/run02'
prior=json.loads((data/'results.json').read_text())
summary={'gpu_tested':False,'phone_timing_measured':False,'games_tested':False,'decoder':'Official Arm astcenc 5.7.0',
         'encoder_is_experimental':True,'round2':a.round2,'input_directory':str(data),'runs':[]}
summary['defines']=a.define
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
summary['source_sha256']={str(path.relative_to(root)):sha(path) for path in [Path(__file__),root/'quasar/tools/astc-followup-host.cpp',
    root/'quasar/include/quasar_astc_experiment.h',root/'quasar/include/quasar_bc_decode.h',root/'mesa/src/compiler/glsl/bc_astc_pack.h']}
summary['source_sha256'].update({str(path.relative_to(root)):sha(path) for path in [
    root/'quasar/tests/graphics/scenes/bc7-astc-structure.h',root/'quasar/tests/graphics/scenes/bc7-astc-partitions3.inc',
    root/'quasar/include/quasar_astc_bc5.h']})
summary['oracle_sha256']=sha(oracle)
summary['executable_sha256']=sha(executable)

def srgb(value):
    return value/12.92 if value<=0.04045 else ((value+0.055)/1.055)**2.4

for run in prior['runs']:
    case=run['case']
    if run['exit'] or run['purpose']!='quality' or 'astc' not in case:continue
    if (a.structure or a.cooperative) and case.startswith('bc5'):continue
    if (a.palette or a.fast8) and not case.startswith('bc5'):continue
    source=data/run['files']['source.bcn']['name'];ref=array.array('f')
    original_blocks=source.read_bytes()
    ref.frombytes((data/run['files']['reference.f32']['name']).read_bytes())
    for encoder in (['candidate','fast8'] if a.fast8 else ['candidate','palette'] if a.palette else ['legacy','cooperative'] if a.cooperative else ['legacy','structure'] if a.structure else ['legacy','candidate']):
        base=a.output/(run['name']+'-'+encoder);compressed=base.with_suffix('.astc')
        command=[str(executable),str(source),str(compressed),str(run['width']),str(run['height']),
                 'bc5' if case.startswith('bc5') else 'bc7',encoder]
        host=subprocess.check_output(command,text=True).strip()
        decoded=base.with_suffix('.tga')
        subprocess.run([str(oracle),'-ds' if case.startswith('bc7s') else '-dl',str(compressed),str(decoded),'-silent'],check=True,capture_output=True)
        raw,w,h=tga.read_tga(decoded)
        if (w,h)!=(run['width'],run['height']):raise RuntimeError('Unexpected dimensions')
        maxima=[0.0]*4;squared=[0.0]*4;absolute=[0.0]*4;crossings=0;endpoint_alpha_lost=0;by_mode={}
        alpha_thresholds={str(threshold):0 for threshold in [1/255,0.1,0.25,0.5,0.75,0.9,254/255]}
        for pixel in range(w*h):
            values=[v/255 for v in raw[pixel*4:pixel*4+4]]
            if case.startswith('bc5'):values=[values[0],values[3],0.0,1.0]
            if case.startswith('bc7s'):values=[srgb(v) if c<3 else v for c,v in enumerate(values)]
            group=None
            if case.startswith('bc7'):
                x,y=pixel%w,pixel//w;block=(y//4*((w+3)//4)+x//4)*16
                mode_byte=original_blocks[block];mode=(mode_byte&-mode_byte).bit_length()-1
                group=by_mode.setdefault(str(mode),{'rgb_max_255':0.0,'rgb_absolute_sum_255':0.0,'rgb_components':0,'alpha_crossings':0})
            for c in range(4):
                delta=abs(values[c]-ref[pixel*4+c]);maxima[c]=max(maxima[c],delta)
                squared[c]+=delta*delta;absolute[c]+=delta
                if group is not None and c<3:
                    group['rgb_max_255']=max(group['rgb_max_255'],delta*255)
                    group['rgb_absolute_sum_255']+=delta*255;group['rgb_components']+=1
            crossings+=(values[3]>=0.5)!=(ref[pixel*4+3]>=0.5)
            for threshold in alpha_thresholds:
                alpha_thresholds[threshold]+=(values[3]>=float(threshold))!=(ref[pixel*4+3]>=float(threshold))
            if group is not None:group['alpha_crossings']+=(values[3]>=0.5)!=(ref[pixel*4+3]>=0.5)
            endpoint_alpha_lost+=ref[pixel*4+3] in [0.0,1.0] and values[3]!=ref[pixel*4+3]
        entry={'name':run['name'],'case':case,'pattern':run['pattern'],'size':[w,h],'encoder':encoder,
               'max_255':[v*255 for v in maxima],'mae_255':[v*255/(w*h) for v in absolute],
               'rmse_255':[math.sqrt(v/(w*h))*255 for v in squared],
               'alpha_threshold_mismatch':crossings,'endpoint_alpha_lost':endpoint_alpha_lost,
               'alpha_threshold_mismatches':alpha_thresholds,
               'source_sha256':sha(source),'astc_sha256':sha(compressed),'host_timing':host,
               'astc_matches_legacy_gpu':encoder=='legacy' and compressed.read_bytes()==(data/run['files']['astc']['name']).read_bytes()}
        for group in by_mode.values():group['rgb_mae_255']=group.pop('rgb_absolute_sum_255')/group['rgb_components']
        entry['bc7_modes']=by_mode
        summary['runs'].append(entry);print(json.dumps(entry),flush=True)
        (a.output/'results.json').write_text(json.dumps(summary,indent=2)+'\n')
summary['status']='COMPLETE_QUALITY_CHARACTERIZATION'
summary['general_driver_path_accepted']=False
summary['remaining_limits']=['Random-pattern colour outliers remain','New encoder has not run on the phone','Application shaders and games not tested']
(a.output/'results.json').write_text(json.dumps(summary,indent=2)+'\n')
