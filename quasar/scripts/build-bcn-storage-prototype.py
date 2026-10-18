import hashlib
import json
from pathlib import Path
import subprocess

root=Path(__file__).resolve().parents[2]
output=root/'quasar/build-bcn-storage-prototype-20261017/probe'
output.mkdir(parents=True,exist_ok=True)
ndk=Path('C:/Users/usuario/android-ndk-r29/toolchains/llvm/prebuilt/windows-x86_64/bin')
compiler=ndk/'aarch64-linux-android34-clang.cmd'
glslang=Path('C:/Users/usuario/tools/glslang-16.6.0/bin/glslangValidator.exe')
flags=['-std=c11','-O2','-Wall','-Wextra','-Werror','-DHAVE_PTHREAD','-DHAVE_STRUCT_TIMESPEC','-DHAVE_ENDIAN_H',
    '-DHAVE___BUILTIN_CLZ','-DHAVE___BUILTIN_CLZLL','-DHAVE___BUILTIN_CTZ','-DHAVE___BUILTIN_UNREACHABLE',
    '-I'+str(root/'mesa/include'),'-I'+str(root/'mesa/src')]
subprocess.run([str(compiler),*flags,str(root/'quasar/tools/vk-bcn-storage-prototype.c'),'-ldl','-lm','-o',str(output/'vk-bcn-storage-prototype')],check=True)
profiles={
    'bc5-raw':(5,0,0,0),'bc5-astc':(5,1,0,0),
    'bc7-raw':(7,0,0,0),'bc7-astc':(7,1,0,0),
    'bc6u-f16':(6,0,0,0),'bc6u-rgb9':(6,0,0,1),'bc6u-split':(6,0,0,2),
    'bc6s-f16':(6,0,1,0),'bc6s-rgb9':(6,0,1,1),'bc6s-split':(6,0,1,2),
}
for name,(source,astc,signed,dest) in profiles.items():
    subprocess.run([str(glslang),'--target-env','vulkan1.1','-V',
        '-I'+str(root/'quasar/include'),'-I'+str(root/'mesa/src/compiler/glsl'),
        f'-DPROTO_SOURCE={source}',f'-DPROTO_ASTC={astc}',f'-DPROTO_SIGNED={signed}',f'-DPROTO_DEST={dest}',
        str(root/'quasar/shaders/bcn-storage-prototype.comp'),'-o',str(output/f'proto-{name}.comp.spv')],check=True)
for name in ['fstri.vert','bcn-storage-sample.frag']:
    subprocess.run([str(glslang),'--target-env','vulkan1.1','-V',str(root/'quasar/tests/graphics/scenes'/name),'-o',str(output/(name+'.spv'))],check=True)
sources=[Path(__file__),root/'quasar/tools/vk-bcn-storage-prototype.c',root/'quasar/tools/vk-bcn-pattern-probe.c',
    root/'quasar/tools/vk-image-memory-probe.c',root/'quasar/tools/vk-scenes.c',
    root/'quasar/include/quasar_bc_decode.h',root/'quasar/include/quasar_bc_tables.h',
    root/'mesa/src/compiler/glsl/bc_astc_pack.h',root/'quasar/shaders/bcn-storage-prototype.comp',
    root/'quasar/tests/graphics/scenes/bcn-storage-sample.frag',root/'mesa/src/util/format/texcompress_bptc_tmp.h',
    root/'mesa/src/util/format_rgb9e5.h']
digest=lambda path:hashlib.sha256(path.read_bytes()).hexdigest()
manifest={'profiles':profiles,'compiler':str(compiler),'flags':flags,
    'source_sha256':{str(path.relative_to(root)):digest(path) for path in sources},
    'output_sha256':{path.name:digest(path) for path in output.iterdir() if path.is_file()}}
(output/'build-manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
print('STORAGE_PROTOTYPE_BUILD_COMPLETE',flush=True)
