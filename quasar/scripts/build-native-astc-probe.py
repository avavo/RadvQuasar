"""Build native ASTC upload, copy, mip, layer and filtering checks."""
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
args.output.mkdir(parents=True, exist_ok=True)
compiler = args.host_zig if args.host_zig else args.ndk / 'toolchains/llvm/prebuilt/windows-x86_64/bin/aarch64-linux-android34-clang.cmd'
source = root / 'quasar/tools/vk-native-astc-probe.c'
binary = args.output / ('vk-native-astc-probe.exe' if args.host_zig else 'vk-native-astc-probe')
command = [str(compiler), 'cc', '-I' + str(root / 'quasar/tests/windows-vulkan')] if args.host_zig else [str(compiler)]
flags = ['-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-I' + str(root / 'mesa/include')]
subprocess.run([*command, *flags, str(source), *([] if args.host_zig else ['-ldl', '-lm']),
                '-o', str(binary)], check=True)
spv = args.output / 'spv'
spv.mkdir(exist_ok=True)
inputs = [Path(__file__), source, root / 'quasar/tools/vk-scenes.c',
          root / 'quasar/tools/vk-image-memory-probe.c']
for shader in ['fstri.vert', 'astc-native.frag']:
    path = root / 'quasar/tests/graphics/scenes' / shader
    inputs.append(path)
    subprocess.run([str(args.glslang), '-V', '--target-env', 'vulkan1.1', str(path),
                    '-o', str(spv / (shader + '.spv'))], check=True)
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
manifest = {'target': 'windows-host' if args.host_zig else 'aarch64-linux-android34',
            'build': 'PASS', 'gpu_tested': False, 'flags': flags,
            'inputs': [{'path': str(p), 'sha256': sha(p)} for p in inputs],
            'outputs': [{'path': str(p.relative_to(args.output)), 'sha256': sha(p)}
                        for p in [binary, *sorted(spv.glob('*.spv'))]]}
(args.output / 'build.json').write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
print('native_astc_probe_build=PASS gpu_tested=false')
