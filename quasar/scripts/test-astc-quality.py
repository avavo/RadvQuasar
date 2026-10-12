import argparse
import json
import subprocess
from pathlib import Path
from importlib.util import spec_from_file_location, module_from_spec

parser = argparse.ArgumentParser()
parser.add_argument('--source', type=Path, required=True)
parser.add_argument('--zig', type=Path, required=True)
parser.add_argument('--astcenc', type=Path, required=True)
parser.add_argument('--output', type=Path, required=True)
args = parser.parse_args()
args.output.mkdir(parents=True, exist_ok=True)
root = Path(__file__).resolve().parents[2]
spec = spec_from_file_location('astc_pack', root / 'quasar/scripts/test-astc-pack.py')
module = module_from_spec(spec)
spec.loader.exec_module(module)
executable = args.output.resolve() / 'astc-quality-host.exe'
subprocess.run([str(args.zig), 'c++', '-std=c++17', '-O2', '-Wall', '-Wextra',
                '-Wno-unused-function', '-Wno-missing-field-initializers', '-Wno-sign-compare',
                '-DHAVE_STRUCT_TIMESPEC', '-DHAVE___BUILTIN_CLZ', '-DHAVE___BUILTIN_CLZLL',
                '-DHAVE___BUILTIN_CTZ', '-DHAVE___BUILTIN_UNREACHABLE',
                '-I', str(args.source / 'src/compiler/glsl'), '-I', str(args.source / 'include'),
                '-I', str(args.source / 'src'), str(root / 'quasar/tests/astc_quality_host.cpp'),
                '-o', str(executable)], check=True)
subprocess.run([str(executable), str(args.output.resolve())], check=True)
records = []
for reference in sorted(args.output.glob('*.rgba')):
    expected = reference.read_bytes()
    record = {'case': reference.stem, 'blocks': 512}
    for version in ('old', 'new'):
        path = args.output / f'{reference.stem}.{version}'
        subprocess.run([str(args.astcenc), '-dl', str(path.with_suffix(path.suffix + '.astc')),
                        str(path.with_suffix(path.suffix + '.tga')), '-silent'], check=True)
        actual, _, _ = module.read_tga(path.with_suffix(path.suffix + '.tga'))
        if reference.stem.startswith('bc5-'):
            actual = bytes(value for i in range(0, len(actual), 4)
                           for value in (actual[i], actual[i+3], 0, 255))
        errors = [abs(a-b) for a, b in zip(actual, expected)]
        rgb = [error for i, error in enumerate(errors) if i % 4 != 3]
        alpha = errors[3::4]
        record[version] = {'rgb_mae': sum(rgb)/len(rgb), 'rgb_max': max(rgb),
                           'alpha_mae': sum(alpha)/len(alpha), 'alpha_max': max(alpha),
                           'opaque_changed': sum(expected[i] == 255 and actual[i] != 255 for i in range(3, len(expected), 4)),
                           'transparent_changed': sum(expected[i] == 0 and actual[i] != 0 for i in range(3, len(expected), 4)),
                           'alpha_test_mismatch': sum((expected[i] >= 128) != (actual[i] >= 128) for i in range(3, len(expected), 4))}
    records.append(record)
    print(json.dumps(record))
accepted = all(r['new']['rgb_mae'] <= r['old']['rgb_mae'] and
               r['new']['alpha_test_mismatch'] <= r['old']['alpha_test_mismatch'] and
               r['new']['opaque_changed'] <= r['old']['opaque_changed'] and
               r['new']['transparent_changed'] <= r['old']['transparent_changed'] for r in records)
result = {'status': 'PASS' if accepted else 'FAIL', 'oracle': 'Arm astcenc',
          'scope': 'BC7 CPU reference and alpha coverage, not gameplay', 'records': records}
(args.output / 'results.json').write_text(json.dumps(result, indent=2) + '\n')
if not accepted:
    raise SystemExit(1)
