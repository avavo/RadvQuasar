import hashlib
import json
from pathlib import Path
import subprocess
import shutil
import argparse

p=argparse.ArgumentParser();p.add_argument('--output',type=Path);p.add_argument('--keep-extra-loop',action='store_true');a=p.parse_args()
root=Path(__file__).resolve().parents[2];out=a.output.resolve() if a.output else root/'quasar/build-bcn-round3-20261017/probe';out.mkdir(parents=True,exist_ok=True)
compiler=Path('C:/Users/usuario/android-ndk-r29/toolchains/llvm/prebuilt/windows-x86_64/bin/aarch64-linux-android34-clang.cmd')
glslang=Path('C:/Users/usuario/tools/glslang-16.6.0/bin/glslangValidator.exe')
flags=['-std=c11','-O2','-Wall','-Wextra','-Werror','-DHAVE_PTHREAD','-DHAVE_STRUCT_TIMESPEC','-DHAVE_ENDIAN_H','-DHAVE___BUILTIN_CLZ','-DHAVE___BUILTIN_CLZLL','-DHAVE___BUILTIN_CTZ','-DHAVE___BUILTIN_UNREACHABLE','-I'+str(root/'mesa/include'),'-I'+str(root/'mesa/src')]
for name in ['vk-bc4-round3','vk-bcn-storage-prototype','vk-bcn-pattern-probe']:
    subprocess.run([str(compiler),*flags,str(root/'quasar/tools'/(name+'.c')),'-ldl','-lm','-o',str(out/name)],check=True)
def shader(source,name,defines=()):
    if a.keep_extra_loop and Path(source).name in ['bc7-astc-multipart.comp','bc7-astc-deferred.comp']:defines=[*defines,'QASTC_KEEP_EXTRA_LOOP']
    subprocess.run([str(glslang),'--target-env','vulkan1.1','-V','-I'+str(root/'quasar/include'),'-I'+str(root/'mesa/src/compiler/glsl'),'-I'+str(root/'quasar/tests/graphics/scenes'),*['-D'+v for v in defines],str(root/source),'-o',str(out/(name+'.spv'))],check=True)
for signed in [False,True]:
    for method in [0,1,2,3,4,5]:
        for dimension in [2,3]:
            shader('quasar/shaders/quasar_rgtc_decode.comp',f'bc4-{"signed" if signed else "unsigned"}-method{method}'+('' if dimension==2 else '-3d')+'.comp',
                   ['QRGTC_CHANNELS=1',f'QRGTC_SIGNED={int(signed)}',f'QRGTC_METHOD={method}',f'QRGTC_{dimension}D'])
for name in ['fstri.vert','bcn-storage-sample.frag']:
    shader('quasar/tests/graphics/scenes/'+name,name)
for name in ['cooperative','multipart']:
    shader(f'quasar/tests/graphics/scenes/bc7-astc-{name}.comp',f'proto-bc7-astc-{name}.comp')
    shader(f'quasar/tests/graphics/scenes/bc7-astc-{name}.comp',f'proto-bc7-astc-{"round2" if name=="cooperative" else "multipart-round2"}.comp',['QASTC_ROUND2'])
for codec in [5,7]:
    shader('quasar/shaders/bcn-storage-prototype.comp',f'proto-bc{codec}-raw.comp',[f'PROTO_SOURCE={codec}','PROTO_ASTC=0','PROTO_SIGNED=0','PROTO_DEST=0'])
shader('quasar/shaders/bcn-storage-prototype.comp','proto-bc5-astc-fast8.comp',['PROTO_SOURCE=5','PROTO_ASTC=1','PROTO_SIGNED=0','PROTO_DEST=0','PROTO_ASTC_FAST8'])
shader('quasar/tests/graphics/scenes/bc7-astc-part-parallel.comp','proto-bc7-astc-part-parallel.comp')
shader('quasar/tests/graphics/scenes/bc7-astc-part-parallel.comp','proto-bc7-astc-part-linear.comp',['QASTC_LINEAR_FAST'])
shader('quasar/tests/graphics/scenes/bc7-astc-part-parallel.comp','proto-bc7-astc-part-quality.comp',['QASTC_ROUND2'])
shader('quasar/tests/graphics/scenes/bc7-astc-multipart.comp','proto-bc7-astc-weight-direct.comp',['QASTC_ROUND2','QASTC_WEIGHT_DIRECT'])
for extra in ['2','6','selected']:
    shader('quasar/tests/graphics/scenes/bc7-astc-multipart.comp',f'proto-bc7-astc-extra-{extra}.comp',['QASTC_ROUND2','QASTC_WEIGHT_DIRECT','QASTC_EXTRA_PARTITIONS='+('2' if extra=='selected' else extra),*(['QASTC_EXTRA_SELECT'] if extra=='selected' else [])])
shader('quasar/tests/graphics/scenes/bc7-astc-single5.comp','proto-bc7-astc-single5.comp',['QASTC_ROUND2','QASTC_WEIGHT_DIRECT','QASTC_SINGLE5','QASTC_SINGLE5_CONSERVATIVE'])
for limit in [32768,65536,131072]:
    shader('quasar/tests/graphics/scenes/bc7-astc-multipart.comp',f'proto-bc7-astc-late{limit//1024}.comp',['QASTC_ROUND2','QASTC_WEIGHT_DIRECT','QASTC_EXTRA_PARTITIONS=2','QASTC_EXTRA_SELECT','QASTC_EXTRA_LATE',f'QASTC_EXTRA_THRESHOLD={limit}u'])
shader('quasar/tests/graphics/scenes/bc7-astc-multipart.comp','proto-bc7-astc-score.comp',['QASTC_ROUND2','QASTC_WEIGHT_DIRECT','QASTC_RECORD_SCORE'])
shader('quasar/tests/graphics/scenes/bc7-astc-deferred.comp','proto-bc7-astc-deferred.comp',['QASTC_ROUND2','QASTC_WEIGHT_DIRECT','QASTC_EXTRA_PARTITIONS=2','QASTC_EXTRA_SELECT'])
sources_extra=['quasar/shaders/bcn-storage-prototype.comp','quasar/include/quasar_astc_experiment.h','quasar/include/quasar_astc_bc5.h']
sources=[Path(__file__),*[root/'quasar/tools'/(n+'.c') for n in ['vk-bc4-round3','vk-bcn-storage-prototype','vk-bcn-pattern-probe','vk-image-memory-probe','vk-scenes']],root/'quasar/tools/vk-bcn-memory-watch.inc',root/'quasar/shaders/quasar_rgtc_decode.comp',root/'quasar/include/quasar_bc_decode.h',root/'quasar/include/quasar_bc_tables.h',root/'mesa/src/compiler/glsl/bc_astc_pack.h']
sources.extend(root/'quasar/tests/graphics/scenes'/n for n in ['bc7-astc-cooperative.comp','bc7-astc-multipart.comp','bc7-astc-structure.h','bc7-astc-partitions3.inc','fstri.vert','bcn-storage-sample.frag'])
sources.extend(root/n for n in sources_extra)
sources.append(root/'quasar/tests/graphics/scenes/bc7-astc-part-parallel.comp')
sources.append(root/'quasar/tests/graphics/scenes/bc7-astc-partitions-extra.inc')
sources.append(root/'quasar/tools/vk-bcn-bench.inc')
sources.append(root/'quasar/tests/graphics/scenes/bc7-astc-single5.comp')
sources.append(root/'quasar/tests/graphics/scenes/bc7-astc-deferred.comp')
samplers={}
for name in ['bcn-array.frag.spv','bcn-volume.frag.spv','bcn-state.comp.spv','tex-material.frag.spv','tex.frag.spv']:
    source=root/'quasar/build-bcn-options-20261017/probe'/name
    shutil.copyfile(source,out/name);samplers[name]=hashlib.sha256(source.read_bytes()).hexdigest()
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
m={'scope':['bc4','bc7'],'flags':flags,'sources_sha256':{p.relative_to(root).as_posix():sha(p) for p in sources},'outputs':{p.name:{'sha256':sha(p),'bytes':p.stat().st_size} for p in out.iterdir() if p.is_file() and p.suffix!='.json'}}
m['copied_samplers_sha256']=samplers
m['maximum_extent']=4096
m['bounded_submissions']=True
m['target_submission_gpu_ms']=250
m['keep_extra_loop']=a.keep_extra_loop
m['output_sha256']={n:v['sha256'] for n,v in m['outputs'].items()};(out/'build-manifest.json').write_text(json.dumps(m,indent=2)+'\n');print('ROUND3_BUILD_COMPLETE')
