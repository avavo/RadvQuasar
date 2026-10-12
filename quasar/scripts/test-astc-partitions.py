import argparse
import importlib.util
import json
from pathlib import Path
import subprocess

parser = argparse.ArgumentParser()
parser.add_argument('--source', type=Path, required=True)
parser.add_argument('--zig', type=Path, required=True)
parser.add_argument('--astcenc', type=Path, required=True)
parser.add_argument('--output', type=Path, required=True)
args = parser.parse_args()
args.output.mkdir(parents=True, exist_ok=False)
root = Path(__file__).resolve().parents[2]
exe = args.output / 'partition-host.exe'
subprocess.run([str(args.zig), 'c++', '-std=c++17', '-O2', '-I',
    str(args.source / 'src/compiler/glsl'), str(root / 'quasar/tests/astc_partition_host.cpp'),
    '-o', str(exe.resolve())], check=True)
encoded, reference, decoded = [args.output / name for name in ['partitions.astc', 'expected.rgba', 'oracle.tga']]
subprocess.run([str(exe.resolve()), str(encoded.resolve()), str(reference.resolve())], check=True)
subprocess.run([str(args.astcenc), '-dl', str(encoded), str(decoded), '-silent'], check=True)
spec = importlib.util.spec_from_file_location('pack', Path(__file__).with_name('test-astc-pack.py'))
pack = importlib.util.module_from_spec(spec)
spec.loader.exec_module(pack)
pixels, w, h = pack.read_tga(decoded)
assert (w, h) == (64, 32)
assert pixels == reference.read_bytes(), 'Independent ASTC decoder disagrees with partition masks or RGBA packing'
result = dict(status='PASS', partitions=128, texels=2048, rgba_exact=True, oracle='Arm astcenc')
(args.output / 'results.json').write_text(json.dumps(result, indent=2) + '\n')
print(json.dumps(result))
