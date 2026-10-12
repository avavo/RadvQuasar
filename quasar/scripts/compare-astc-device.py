import argparse
import json
import math
import subprocess
from pathlib import Path
from importlib.util import spec_from_file_location, module_from_spec

parser = argparse.ArgumentParser()
parser.add_argument('--source', type=Path, required=True)
parser.add_argument('--zig', type=Path, required=True)
parser.add_argument('--astcenc', type=Path, required=True)
parser.add_argument('--device', type=Path, required=True)
parser.add_argument('--output', type=Path, required=True)
parser.add_argument('--exclude', action='append', default=[])
args = parser.parse_args()
args.output.mkdir(parents=True, exist_ok=True)
root = Path(__file__).resolve().parents[2]
spec = spec_from_file_location('astc_pack', root / 'quasar/scripts/test-astc-pack.py')
module = module_from_spec(spec)
spec.loader.exec_module(module)
probe = (root / 'quasar/tools/vk-bcn-pattern-probe.c').read_text()
helpers = probe[probe.index('static uint32_t pattern_rand'):probe.index('static void pattern_case')]
helpers = helpers.replace('((8 - i) * src[0] + (i - 1) * src[1]) / 7',
                          '((8 - i) * src[0] + (i - 1) * src[1] + 3) / 7')
helpers = helpers.replace('((6 - i) * src[0] + (i - 1) * src[1]) / 5',
                          '((6 - i) * src[0] + (i - 1) * src[1] + 2) / 5')
(args.output / 'pattern_functions.h').write_text(helpers)
executable = args.output.resolve() / 'astc-pattern-host.exe'
subprocess.run([str(args.zig), 'c++', '-std=c++17', '-O2', '-Wno-unused-function',
                '-Wno-missing-field-initializers', '-Wno-sign-compare',
                '-DHAVE_STRUCT_TIMESPEC', '-DHAVE___BUILTIN_CLZ', '-DHAVE___BUILTIN_CLZLL',
                '-DHAVE___BUILTIN_CTZ', '-DHAVE___BUILTIN_UNREACHABLE',
                '-I', str(args.source / 'src/compiler/glsl'), '-I', str(args.source / 'include'),
                '-I', str(args.source / 'src'), '-I', str(args.output.resolve()),
                str(root / 'quasar/tests/astc_pattern_host.cpp'), '-o', str(executable)], check=True)
records = []
for gpu in sorted(args.device.glob('astc-*/bc*.rgba')):
    if gpu.parent.name in args.exclude:
        continue
    name, variant = gpu.stem.split('-', 1)
    if name not in ('bc5', 'bc7', 'bc7s'):
        continue
    output = args.output / gpu.parent.name
    output.mkdir(exist_ok=True)
    astc = output / (gpu.stem + '.astc')
    tga = astc.with_suffix('.tga')
    subprocess.run([str(executable), name, variant, str(astc)], check=True)
    srgb = (name == 'bc7s') != (variant == 'viewalias')
    if name == 'bc5': srgb = False
    subprocess.run([str(args.astcenc), '-ds' if srgb else '-dl', str(astc), str(tga), '-silent'], check=True)
    expected, w, h = module.read_tga(tga)
    if name == 'bc5':
        expected = bytes(c for i in range(0, len(expected), 4) for c in (expected[i], expected[i+3], 0, 255))
    if srgb:
        expected = bytes(round(255*(c/255/12.92 if c/255 <= 0.04045 else ((c/255+0.055)/1.055)**2.4))
                         if i%4 != 3 else c for i, c in enumerate(expected))
    if variant == 'swizzle':
        expected = bytes(c for i in range(0, len(expected), 4) for c in (expected[i+3], expected[i], expected[i+1], expected[i+2]))
    actual = gpu.read_bytes()
    if len(actual) != len(expected):
        raise ValueError(f'Size mismatch: {gpu}')
    errors = [abs(a-b) for a, b in zip(actual, expected)]
    record = {'case': gpu.parent.name, 'format': name, 'variant': variant, 'size': [w,h],
              'max_error': max(errors), 'wrong_over_2': sum(e>2 for e in errors),
              'mean_absolute_error': sum(errors)/len(errors)}
    records.append(record)
    print(json.dumps(record))
accepted = bool(records) and all(r['wrong_over_2'] == 0 for r in records)
result = {'status': 'PASS' if accepted else 'FAIL', 'oracle': 'Independent Arm ASTC decoder applied to actual encoder output',
          'gpu_tested': True, 'game_tested': False, 'excluded_cases': args.exclude, 'records': records}
(args.output / 'results.json').write_text(json.dumps(result, indent=2)+'\n')
if not accepted:
    raise SystemExit(1)
