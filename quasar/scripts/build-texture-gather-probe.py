"""Build texture gather checks with a CPU reference and demote controls."""
import argparse
import hashlib
import itertools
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
args.output.mkdir(parents=True, exist_ok=True)
compiler = args.host_zig if args.host_zig else args.ndk / 'toolchains/llvm/prebuilt/windows-x86_64/bin/aarch64-linux-android34-clang.cmd'
source = root / 'quasar/tools/vk-texture-gather-probe.c'
binary = args.output / ('vk-texture-gather-probe.exe' if args.host_zig else 'vk-texture-gather-probe')
command = [str(compiler), 'cc', '-I' + str(root / 'quasar/tests/windows-vulkan')] if args.host_zig else [str(compiler)]
flags = ['-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-I' + str(root / 'mesa/include')]
subprocess.run([*command, *flags, str(source), *([] if args.host_zig else ['-ldl', '-lm']),
                '-o', str(binary)], check=True)
spv = args.output / 'spv'
spv.mkdir(exist_ok=True)
vertex = root / 'quasar/tests/graphics/scenes/fstri.vert'
fragment = root / 'quasar/tests/graphics/scenes/texture-gather.frag'
subprocess.run([str(args.glslang), '-V', '--target-env', 'vulkan1.3', str(vertex),
                '-o', str(spv / 'fstri.vert.spv')], check=True)
for kind in range(5):
    for component, offset, demote in itertools.product(range(1 if kind == 4 else 4), range(2), range(2)):
        output = spv / f'gather-{kind}-{component}-{offset}-{demote}.frag.spv'
        subprocess.run([str(args.glslang), '-V', '--target-env', 'vulkan1.3',
                        f'-DKIND={kind}', f'-DCOMPONENT={component}', f'-DOFFSET={offset}', f'-DDEMOTE={demote}',
                        str(fragment), '-o', str(output)], check=True, capture_output=True)
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
inputs = [Path(__file__), source, root / 'quasar/tools/vk-scenes.c',
          root / 'quasar/tools/vk-image-memory-probe.c', vertex, fragment]
manifest = {'target': 'windows-host' if args.host_zig else 'aarch64-linux-android34',
            'build': 'PASS', 'gpu_tested': False, 'flags': flags,
            'reference': 'https://docs.vulkan.org/glsl/latest/chapters/builtinfunctions.html#texture-gather-functions',
            'inputs': [{'path': str(p), 'sha256': sha(p)} for p in inputs],
            'outputs': [{'path': str(p.relative_to(args.output)), 'sha256': sha(p)}
                        for p in [binary, *sorted(spv.glob('*.spv'))]]}
(args.output / 'build.json').write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
print('texture_gather_probe_build=PASS gpu_tested=false')
