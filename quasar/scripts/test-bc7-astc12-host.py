"""Build the shared encoder, then decode real 12x12 blocks with Arm astcenc."""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--output', type=Path, required=True)
parser.add_argument('--zig', type=Path, required=True)
parser.add_argument('--astcenc', type=Path, required=True)
args = parser.parse_args()
root = Path(__file__).resolve().parents[2]
out = args.output.resolve()
out.mkdir(exist_ok=False)
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
executable = out / 'bc7-astc12-host.exe'
command = [str(args.zig), 'c++', '-std=c++17', '-O2', '-Wall', '-Wextra', '-Werror',
           *['-D' + n for n in ['HAVE___BUILTIN_FFS', 'HAVE___BUILTIN_FFSLL', 'HAVE___BUILTIN_CLZ',
             'HAVE___BUILTIN_CLZLL', 'HAVE___BUILTIN_CTZ', 'HAVE___BUILTIN_UNREACHABLE', 'HAVE_STRUCT_TIMESPEC']],
           *['-I' + str(root / n) for n in ['quasar/include', 'mesa/src/compiler/glsl', 'mesa/include', 'mesa/src']],
           str(root / 'quasar/tools/bc7-astc12-host.cpp'), '-o', str(executable)]
subprocess.run(command, check=True)
spec = importlib.util.spec_from_file_location('astc_tga', root / 'quasar/scripts/test-astc-pack.py')
reader = importlib.util.module_from_spec(spec)
spec.loader.exec_module(reader)
width, height = 96, 768
pixels = bytearray(width*height*4)
seed = 0x9408bc7


def byte():
    global seed
    seed ^= (seed << 13) & 0xffffffff
    seed ^= seed >> 17
    seed ^= (seed << 5) & 0xffffffff
    return seed & 255


for block in range(512):
    first = [byte(), byte(), byte(), 255]
    second = [byte(), byte(), byte(), 255]
    for y in range(12):
        for x in range(12):
            if block < 256:
                rgba = [block, (block*37) & 255, (block*73) & 255, block]
            elif block < 384:
                rgba = [(first[c]*(11-x)+second[c]*x+5)//11 for c in range(4)]
                if block & 1:
                    rgba[3] = (y*255+5)//11
            else:
                rgba = [byte(), byte(), byte(), byte() if block & 1 else 255]
            index = (((block//8)*12+y)*width+(block%8)*12+x)*4
            pixels[index:index+4] = bytes(rgba)
(out / 'corpus.rgba').write_bytes(pixels)
subprocess.run([str(executable), str(out / 'corpus.rgba'), str(out / 'corpus.astc'),
                str(width), str(height), 'rgba'], check=True)
assert (out / 'corpus.astc').stat().st_size == 16+512*16
subprocess.run([str(args.astcenc), '-dl', str(out / 'corpus.astc'), str(out / 'corpus.tga'), '-silent'],
               check=True, capture_output=True)
actual, w, h = reader.read_tga(out / 'corpus.tga')
assert (w, h, len(actual)) == (width, height, len(pixels))
(out / 'corpus.decoded.rgba').write_bytes(actual)
groups = {}
for name, lo, hi in [('solid', 0, 256), ('gradient', 256, 384), ('random', 384, 512)]:
    errors = []
    for block in range(lo, hi):
        for y in range(12):
            start = (((block//8)*12+y)*width+(block%8)*12)*4
            errors.extend(abs(a-b) for a, b in zip(actual[start:start+48], pixels[start:start+48]))
    groups[name] = {'blocks': hi-lo, 'max_error_255': max(errors), 'mean_error_255': sum(errors)/len(errors),
                    'nonzero_error_components': sum(e != 0 for e in errors)}
assert groups['solid']['max_error_255'] == 0
inputs = ['quasar/include/quasar_astc_bc7_12x12.h', 'quasar/tools/bc7-astc12-host.cpp',
          'quasar/shaders/quasar_bc7_astc12.comp', 'mesa/src/compiler/glsl/bc_astc_pack.h',
          'mesa/src/util/format/texcompress_bptc_tmp.h', 'quasar/scripts/test-astc-pack.py',
          'quasar/scripts/test-bc7-astc12-host.py']
result = {'status': 'PASS', 'scope': 'Independent bitstream decode and exact solid colours; lossy quality characterized separately.',
          'encoder_experimental': True, 'gpu_tested': False, 'games_tested': False, 'block_footprint': [12, 12],
          'groups': groups, 'compiler_command': command, 'oracle_sha256': sha(args.astcenc),
          'source_sha256': {n: sha(root / n) for n in inputs},
          'output_sha256': {p.name: sha(p) for p in out.iterdir() if p.is_file()}}
(out / 'results.json').write_text(json.dumps(result, indent=2)+'\n', encoding='utf-8')
print(json.dumps({'status': 'PASS', 'groups': groups}))
