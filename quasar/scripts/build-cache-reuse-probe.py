"""Build the explicit application-cache interchange probe and record its inputs."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--compiler', type=Path, required=True)
parser.add_argument('--glslang', type=Path, required=True)
parser.add_argument('--output', type=Path, required=True)
args = parser.parse_args()
root = Path(__file__).resolve().parents[2]
out = args.output.resolve()
out.mkdir(exist_ok=False)
source = root / 'quasar/tools/vk-pipeline-cache-reuse-probe.c'
commands = [[str(args.compiler), '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
             '-I' + str(root / 'mesa/include'), str(source), '-ldl', '-lm',
             '-o', str(out / 'vk-pipeline-cache-reuse-probe')]]
raster = root / 'quasar/tests/graphics/raster'
for name, original, defines in [('raster-base.vert', 'raster.vert', ['NO_VIEWPORT']),
                                ('raster-pass.geom', 'raster.geom', ['PASS_THROUGH']),
                                ('raster-reference.geom', 'raster.geom', ['REFERENCE']),
                                ('raster-color.frag', 'raster-color.frag', [])]:
    commands.append([str(args.glslang), '-V', '--target-env', 'vulkan1.2',
                     *['-D' + d for d in defines], '-o', str(out / (name + '.spv')),
                     str(raster / original)])
for command in commands:
    subprocess.run(command, check=True)
inputs = [Path(__file__).resolve(), source, root / 'quasar/tools/vk-image-memory-probe.c',
          root / 'quasar/tools/vk-scenes.c', root / 'mesa/include/vulkan/vulkan_core.h',
          raster / 'raster.vert', raster / 'raster.geom', raster / 'raster-color.frag']
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
manifest = {'status': 'PASS', 'commands': commands,
            'inputs': {str(p.relative_to(root)).replace('\\', '/'): sha(p) for p in inputs},
            'outputs': {p.name: sha(p) for p in out.iterdir() if p.is_file()},
            'compiler_sha256': sha(args.compiler), 'glslang_sha256': sha(args.glslang)}
(out / 'build.json').write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
print('cache_reuse_build=PASS')
