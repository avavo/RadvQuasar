"""Build the native raster pixel oracle and its shader variants."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('source',type=Path)
p.add_argument('output',type=Path)
p.add_argument('--ndk',type=Path,default=Path.home()/'android-ndk-r29')
p.add_argument('--glslang',type=Path,default=Path.home()/'tools/glslang-16.6.0/bin/glslangValidator.exe')
a=p.parse_args()
root=Path(__file__).resolve().parents[2]
a.output.mkdir(parents=True,exist_ok=False)
shader=root/'quasar/tests/graphics/raster'
commands=[]
def run(command):
    commands.append([str(x) for x in command])
    r=subprocess.run(commands[-1],capture_output=True,text=True)
    with (a.output/'build.log').open('a',encoding='utf-8') as log:log.write(r.stdout+r.stderr)
    if r.returncode:raise RuntimeError(r.stdout+r.stderr)
variants=[('raster-index.vert','raster.vert',[]),('raster-mask.vert','raster.vert',['MASK']),
          ('raster-base.vert','raster.vert',['NO_VIEWPORT']),('raster-reference.vert','raster.vert',['REFERENCE']),
          ('raster-pass.geom','raster.geom',['PASS_THROUGH']),('raster-pass-mask.geom','raster.geom',['PASS_THROUGH','MASK']),
          ('raster-mask.geom','raster.geom',['MASK']),('raster-reference.geom','raster.geom',['REFERENCE']),
          ('raster-color.frag','raster-color.frag',[])]
outputs=[]
for name,src,defines in variants:
    target=a.output/(name+'.spv')
    run([a.glslang,'-V','--target-env','vulkan1.2',*['-D'+d for d in defines],'-o',target,shader/src])
    outputs.append(target)
binary=a.output/'vk-owned-raster-probe'
run([a.ndk/'toolchains/llvm/prebuilt/windows-x86_64/bin/clang.exe','--target=aarch64-linux-android34',
     '-std=c11','-D_GNU_SOURCE','-O2','-I'+str(a.source.resolve()/'include'),
     root/'quasar/tools/vk-owned-raster-probe.c','-ldl','-lm','-o',binary])
outputs.append(binary)
inputs=[root/'quasar/tools'/name for name in ['vk-owned-raster-probe.c','vk-image-memory-probe.c','vk-scenes.c']]
inputs+=sorted(shader.glob('*'))
sha=lambda f:hashlib.sha256(f.read_bytes()).hexdigest()
result={'status':'PASS','commands':commands,'inputs':[{'path':str(f.resolve()),'sha256':sha(f)} for f in inputs],
        'outputs':[{'name':f.name,'sha256':sha(f)} for f in outputs]}
(a.output/'build.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
print('raster_probe_build=PASS outputs='+str(len(outputs)))
