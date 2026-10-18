import hashlib
import json
from pathlib import Path
import subprocess
import argparse

root=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser();p.add_argument('--output',type=Path);a=p.parse_args()
output=a.output.resolve() if a.output else root/'quasar/build-bcn-followup-20261017/probe'
output.mkdir(parents=True,exist_ok=True)
compiler=Path('C:/Users/usuario/android-ndk-r29/toolchains/llvm/prebuilt/windows-x86_64/bin/aarch64-linux-android34-clang.cmd')
glslang=Path('C:/Users/usuario/tools/glslang-16.6.0/bin/glslangValidator.exe')
flags=['-std=c11','-O2','-Wall','-Wextra','-Werror','-DHAVE_PTHREAD','-DHAVE_STRUCT_TIMESPEC','-DHAVE_ENDIAN_H',
       '-DHAVE___BUILTIN_CLZ','-DHAVE___BUILTIN_CLZLL','-DHAVE___BUILTIN_CTZ','-DHAVE___BUILTIN_UNREACHABLE',
       '-I'+str(root/'mesa/include'),'-I'+str(root/'mesa/src')]
subprocess.run([str(compiler),*flags,str(root/'quasar/tools/vk-bcn-split-mips.c'),'-ldl','-lm','-o',str(output/'vk-bcn-split-mips')],check=True)
subprocess.run([str(compiler),*flags,str(root/'quasar/tools/vk-bcn-storage-prototype.c'),'-ldl','-lm','-o',str(output/'vk-bcn-storage-prototype')],check=True)

def shader(source,name,defines=()):
    subprocess.run([str(glslang),'--target-env','vulkan1.1','-V',
                    '-I'+str(root/'quasar/include'),'-I'+str(root/'mesa/src/compiler/glsl'),
                    '-I'+str(root/'quasar/tests/graphics/scenes'),
                    *['-D'+define for define in defines],str(root/source),'-o',str(output/name)],check=True)

for dim in [2,3]:
    for split in [False,True]:
        name='direct-'+('split' if split else 'f16')+('' if dim==2 else '-3d')+'.comp.spv'
        shader('quasar/shaders/quasar_bptc_decode.comp',name,
               ['QBPTC_F16',f'QBPTC_{dim}D']+(['QBPTC_SPLIT'] if split else []))
for lanes in [1,4,8,16]:
    for split in [False,True]:
        shader('quasar/shaders/quasar_bptc_decode.comp',f'direct-{"split" if split else "f16"}-lanes{lanes}.comp.spv',
               ['QBPTC_F16',f'QBPTC_LANES={lanes}']+(['QBPTC_SPLIT'] if split else []))
    for codec in ['bc4','bc4sn','bc5','bc5sn']:
        shader('quasar/shaders/quasar_rgtc_decode.comp',f'direct-{codec}-lanes{lanes}.comp.spv',
               [f'QRGTC_CHANNELS={1 if codec.startswith("bc4") else 2}',f'QRGTC_SIGNED={int(codec.endswith("sn"))}',f'QRGTC_LANES={lanes}'])
for carrier in ['BC4','BC3']:
    for dim in [2,3]:
        for buffer in [False,True]:
            shader('quasar/shaders/quasar_bc_carrier.comp',f'carrier-{carrier.lower()}-{dim}d-'+('buffer' if buffer else 'image')+'.spv',
                   [f'QCARRIER_{carrier}',f'QCARRIER_{dim}D']+(['QCARRIER_BUFFER'] if buffer else []))
for name in ['fstri.vert','bcn-split-mips.frag']:
    shader('quasar/tests/graphics/scenes/'+name,name+'.spv')
for source in [5,7]:
    for candidate in [False,True]:
        shader('quasar/shaders/bcn-storage-prototype.comp',f'proto-bc{source}-astc'+('-candidate' if candidate else '')+'.comp.spv',
               [f'PROTO_SOURCE={source}','PROTO_ASTC=1','PROTO_SIGNED=0','PROTO_DEST=0']+(['PROTO_ASTC_CANDIDATE'] if candidate else []))
shader('quasar/tests/graphics/scenes/bcn-storage-sample.frag','bcn-storage-sample.frag.spv')
for name in ['cooperative','multipart']:
    shader(f'quasar/tests/graphics/scenes/bc7-astc-{name}.comp',f'proto-bc7-astc-{name}.comp.spv')
    shader(f'quasar/tests/graphics/scenes/bc7-astc-{name}.comp',f'proto-bc7-astc-{"round2" if name=="cooperative" else "multipart-round2"}.comp.spv',['QASTC_ROUND2'])
shader('quasar/tests/graphics/scenes/bc5-astc-cooperative.comp','proto-bc5-astc-cooperative.comp.spv')
shader('quasar/tests/graphics/scenes/bc5-astc-palette.comp','proto-bc5-astc-palette.comp.spv')
shader('quasar/shaders/bcn-storage-prototype.comp','proto-bc5-astc-fast8.comp.spv',
       ['PROTO_SOURCE=5','PROTO_ASTC=1','PROTO_SIGNED=0','PROTO_DEST=0','PROTO_ASTC_FAST8'])
sources=[Path(__file__),root/'quasar/tools/vk-bcn-split-mips.c',root/'quasar/tools/vk-bcn-storage-prototype.c',
         root/'quasar/tools/vk-bcn-pattern-probe.c',root/'quasar/tools/vk-image-memory-probe.c',root/'quasar/tools/vk-scenes.c',
         root/'quasar/shaders/quasar_bptc_decode.comp',root/'quasar/shaders/quasar_bc_carrier.comp',
         root/'quasar/include/quasar_bc_decode.h',root/'quasar/include/quasar_bc_encode.h',root/'quasar/include/quasar_bc_tables.h',
         root/'quasar/tests/graphics/scenes/bcn-split-mips.frag',root/'quasar/tests/graphics/scenes/fstri.vert']
sources += [root/'quasar/include/quasar_astc_experiment.h',root/'mesa/src/compiler/glsl/bc_astc_pack.h',
            root/'quasar/shaders/bcn-storage-prototype.comp',root/'quasar/tests/graphics/scenes/bcn-storage-sample.frag']
sources += [root/'quasar/tests/graphics/scenes'/name for name in ['bc7-astc-structure.h','bc7-astc-partitions3.inc',
                                                              'bc7-astc-cooperative.comp','bc7-astc-multipart.comp']]
sources += [root/'quasar/tools/vk-bcn-memory-watch.inc']
sources += [root/'quasar/shaders/quasar_rgtc_decode.comp']
sources += [root/'quasar/tests/graphics/scenes/bc5-astc-cooperative.comp']
sources += [root/'quasar/tests/graphics/scenes/bc5-astc-palette.comp',root/'quasar/include/quasar_astc_bc5.h']
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
manifest={'compiler':str(compiler),'flags':flags,'real_driver_decoder':True,'transparent_driver_integration':False,
          'sources_sha256':{str(p.relative_to(root)):sha(p) for p in sources},
          'outputs':{p.name:{'sha256':sha(p),'bytes':p.stat().st_size} for p in output.iterdir() if p.is_file() and p.suffix!='.json'}}
manifest['output_sha256']={k:v['sha256'] for k,v in manifest['outputs'].items()}
(output/'build-manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
print('BCN_FOLLOWUP_BUILD_COMPLETE',flush=True)
