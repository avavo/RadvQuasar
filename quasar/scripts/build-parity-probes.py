"""Build Android parity probes and pin every compiler, source and output."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--mesa', type=Path, required=True)
p.add_argument('--ndk', type=Path, required=True)
p.add_argument('--glslang', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
compiler = a.ndk/'toolchains/llvm/prebuilt/windows-x86_64/bin/aarch64-linux-android34-clang.cmd'
a.output.mkdir(parents=True, exist_ok=True)
flags = ['-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-DHAVE_PTHREAD',
         '-DHAVE_STRUCT_TIMESPEC', '-DHAVE_ENDIAN_H', '-DHAVE___BUILTIN_CLZ',
         '-DHAVE___BUILTIN_CLZLL', '-DHAVE___BUILTIN_CTZ', '-DHAVE___BUILTIN_UNREACHABLE',
         '-I'+str(a.mesa/'include'), '-I'+str(a.mesa/'include/android_stub'),
         '-I'+str(a.mesa/'src')]
inputs = [Path(__file__), compiler.parent/'clang.exe', a.glslang,
          a.mesa/'include/vulkan/vulkan_core.h', a.mesa/'include/android_stub/hardware/hwvulkan.h']
outputs = []
for name, libs in [('vk-parity-probe', ['-ldl','-lm']),
                   ('vk-present-parity-probe', ['-landroid','-lmediandk','-ldl','-lm']),
                   ('vk-unified-layouts-probe', ['-landroid','-ldl','-lm']),
                   ('sgpu-secure-heap-probe', [])]:
    source = root/'quasar/tools'/f'{name}.c'
    target = a.output/name
    subprocess.run([str(compiler), *flags, str(source), *libs, '-o', str(target)], check=True)
    inputs.append(source); outputs.append(target)
inputs.extend(root/'quasar/tools'/name for name in
              ['vk-scenes.c', 'vk-image-memory-probe.c', 'vk-async-upload.inc'])
shader = root/'quasar/tests/graphics/scenes/parity-cooperative-matrix.comp'
inputs.append(shader)
for size in [32, 64]:
    target = a.output/f'parity-cooperative-matrix{64 if size == 64 else ""}.comp.spv'
    subprocess.run([str(a.glslang), '--target-env', 'vulkan1.3', '-V',
                    f'-DLOCAL_SIZE={size}', str(shader), '-o', str(target)], check=True)
    outputs.append(target)
sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
manifest = {'status':'PASS', 'target':'aarch64-linux-android34', 'flags':flags,
            'inputs':[{'path':str(path.resolve()),'sha256':sha(path)} for path in inputs],
            'outputs':[{'name':path.name,'sha256':sha(path)} for path in outputs]}
(a.output/'parity-probes-build.json').write_text(json.dumps(manifest,indent=2)+'\n')
print(f'parity_probes_build=PASS outputs={len(outputs)}')
