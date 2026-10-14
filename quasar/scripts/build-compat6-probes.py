import argparse
import hashlib
import json
from pathlib import Path
import subprocess

p=argparse.ArgumentParser();p.add_argument('source',type=Path);a=p.parse_args()
repo=Path(__file__).resolve().parents[2];out=repo/'quasar/build-compat6-20261013';out.mkdir(parents=True,exist_ok=True)
clang='C:/Users/usuario/android-ndk-r29/toolchains/llvm/prebuilt/windows-x86_64/bin/aarch64-linux-android34-clang.cmd'
glslang='C:/Users/usuario/tools/glslang-16.6.0/bin/glslangValidator.exe'
targets={'mesh-task-probe':'vk-mesh-task-probe.c','pvrtc1-probe':'vk-pvrtc1-probe.c','rgb-family-probe':'vk-rgb8-family-probe.c',
    'occlusion-probe':'vk-occlusion-probe.c','compatibility-audit':'vk-compatibility-audit-probe.c',
    'astc-ktx-probe':'vk-astc-ktx-probe.c','android-release-probe':'vk-android-release-probe.c',
    'shared-surface-probe':'vk-shared-surface-probe.c','cache-identity-probe':'vk-cache-identity-probe.c'}
def run(command):
    result=subprocess.run(command,capture_output=True,text=True)
    if result.returncode:raise RuntimeError(result.stdout+result.stderr)
for name,src in targets.items():
    run([clang,'-std=c11','-O2','-Wall','-Wextra','-Werror','-I'+str(a.source/'include'),
        '-I'+str(a.source/'include/android_stub'),str(repo/'quasar/tools'/src),'-ldl','-lm','-landroid','-lmediandk','-o',str(out/name)])
scenes=repo/'quasar/tests/graphics/scenes'
for name in ['compat6.task','compat6.mesh','compat6-mesh.frag','fstri.vert','rgb8-sample.frag','astc-filter.frag']:
    run([glslang,'-V','--target-env','vulkan1.3','--spirv-val',str(scenes/name),'-o',str(out/(name+'.spv'))])
run([glslang,'-V','--target-env','vulkan1.3','--spirv-val','-DFROM_TASK',str(scenes/'compat6.mesh'),'-o',str(out/'compat6-task.mesh.spv')])
for kind,define in [('float',None),('uint','UNSIGNED_RGB8'),('sint','SIGNED_RGB8')]:
    run([glslang,'-V','--target-env','vulkan1.3','--spirv-val',*(['-D'+define] if define else []),
        str(scenes/'rgb8-family.frag'),'-o',str(out/f'rgb8-family-{kind}.frag.spv')])
run([glslang,'-V','--spirv-val',str(a.source/'src/amd/vulkan/meta/pvrtc1_decoder.comp'),'-o',str(out/'pvrtc1_decoder.spv')])
artifacts=[out/name for name in targets]+list(out.glob('*.spv'))+list(out.glob('pvrtc1-fixture-*.bin'))
manifest={'status':'COMPILED_SPIRV_VALIDATED','native_probes':len(targets),'gpu_execution_evidence_is_separate':True,
    'artifacts_sha256':{f.name:hashlib.sha256(f.read_bytes()).hexdigest() for f in sorted(artifacts)},
    'probe_sources_sha256':{src:hashlib.sha256((repo/'quasar/tools'/src).read_bytes()).hexdigest() for src in targets.values()}}
(out/'prepared-probes.json').write_text(json.dumps(manifest,indent=2)+'\n')
print(f"compat6_probe_build=PASS native_probes={len(targets)} gpu_executed=0")
