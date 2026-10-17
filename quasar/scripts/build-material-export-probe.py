"""Build the mixed-lane discard, depth, MRT and alpha-blend controls for Android."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
toolchain = parser.add_mutually_exclusive_group(required=True)
toolchain.add_argument('--ndk', type=Path)
toolchain.add_argument('--host-zig', type=Path)
parser.add_argument('--glslang', type=Path, required=True)
parser.add_argument('--output', type=Path, required=True)
args = parser.parse_args()
root = Path(__file__).resolve().parents[2]
compiler = args.host_zig if args.host_zig else args.ndk / 'toolchains/llvm/prebuilt/windows-x86_64/bin/aarch64-linux-android34-clang.cmd'
args.output.mkdir(parents=True, exist_ok=True)
source = root / 'quasar/tools/vk-material-export-probe.c'
flags = ['-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
         '-I' + str(root / 'mesa/include'), '-I' + str(root / 'mesa/src')]
binary = args.output / ('vk-material-export-probe.exe' if args.host_zig else 'vk-material-export-probe')
command = [str(compiler), 'cc', '-I' + str(root / 'quasar/tests/windows-vulkan')] if args.host_zig else [str(compiler)]
subprocess.run([*command, *flags, str(source), *([] if args.host_zig else ['-ldl', '-lm']),
                '-o', str(binary)], check=True)
shaders = args.output / 'spv'
shaders.mkdir(exist_ok=True)
vertex = root / 'quasar/tests/graphics/scenes/fstri.vert'
subprocess.run([str(args.glslang), '-V', '--target-env', 'vulkan1.3', str(vertex),
                '-o', str(shaders / 'fstri.vert.spv')], check=True)
fragment = root / 'quasar/tests/graphics/scenes/material-export.frag'
for mode in ['plain', 'kill', 'demote']:
    for targets in [1, 2]:
        for depth in [0, 1]:
            destination = shaders / f'material-{mode}-{targets}-{depth}.frag.spv'
            subprocess.run([str(args.glslang), '-V', '--target-env', 'vulkan1.3',
                            '-DCUTOUT=' + str(int(mode != 'plain')),
                            '-DDEMOTE=' + str(int(mode == 'demote')),
                            f'-DTARGETS={targets}', f'-DWRITE_DEPTH={depth}',
                            str(fragment), '-o', str(destination)], check=True)
inputs = [Path(__file__), source, source.with_name('vk-scenes.c'), vertex, fragment,
          compiler if args.host_zig else compiler.parent / 'clang.exe', args.glslang,
          root / 'mesa/include/vulkan/vulkan_core.h']
if args.host_zig:
    inputs.append(root / 'quasar/tests/windows-vulkan/dlfcn.h')
sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
manifest = {'build': 'PASS', 'gpu_tested': False,
            'target': 'windows-host' if args.host_zig else 'aarch64-linux-android34',
            'flags': flags,
            'inputs': [{'path': str(path.resolve()), 'sha256': sha(path)} for path in inputs],
            'outputs': [{'path': str(path.relative_to(args.output)), 'sha256': sha(path)}
                        for path in [binary, *sorted(shaders.glob('*.spv'))]]}
(args.output / 'build.json').write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
print('material_export_probe_build=PASS gpu_tested=false')
