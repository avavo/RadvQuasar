"""Build offscreen MSAA draw, resolve and per-sample readback scenes."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('source', type=Path)
p.add_argument('output', type=Path)
p.add_argument('--ndk', type=Path, default=Path.home() / 'android-ndk-r29')
p.add_argument('--glslang', type=Path, default=Path.home() / 'tools/glslang-16.6.0/bin/glslangValidator.exe')
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
a.output.mkdir(parents=True, exist_ok=True)
compiler = a.ndk / 'toolchains/llvm/prebuilt/windows-x86_64/bin/aarch64-linux-android34-clang.cmd'
source = root / 'quasar/tools/vk-scenes.c'
command = [str(compiler), '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
           '-Wno-missing-field-initializers', '-Wno-unused-but-set-variable',
           '-I' + str(a.source / 'include'), str(source), '-ldl', '-lm', '-o', str(a.output / 'vkscenes')]
commands = [command]
inputs = [Path(__file__), source, a.source / 'include/vulkan/vulkan_core.h', compiler.parent / 'clang.exe', a.glslang]
result = subprocess.run(command, capture_output=True, text=True)
(a.output / 'build.log').write_text(result.stdout + result.stderr, encoding='utf-8')
if result.returncode:
    raise RuntimeError(result.stderr)
for name in ['vcol.vert', 'vf.frag', 'fstri.vert', 'sampleid.frag', 'pcol.frag', 'a2c.frag', 'msfetch.frag', 'src.frag']:
    path = root / 'quasar/tests/graphics/scenes' / name
    command = [str(a.glslang), '-V', '--spirv-val', str(path), '-o', str(a.output / (name + '.spv'))]
    result = subprocess.run(command, capture_output=True, text=True)
    if result.returncode:
        raise RuntimeError(result.stderr)
    commands.append(command)
    inputs.append(path)
sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
manifest = {'status': 'PASS', 'commands': commands, 'inputs': {str(path): sha(path) for path in inputs},
            'outputs': {path.name: sha(path) for path in a.output.iterdir() if path.name == 'vkscenes' or path.suffix == '.spv'}}
(a.output / 'build.json').write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
print('msaa_probes=BUILT_AND_SPIRV_VALIDATED')
