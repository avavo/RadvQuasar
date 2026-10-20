"""Compare identical HDR corpora and alternating CPU timings against the pinned r2 header."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import statistics
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--zig', type=Path, required=True)
p.add_argument('--session', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
out = a.output.resolve()
out.mkdir(parents=True, exist_ok=False)
sha = lambda b: hashlib.sha256(b).hexdigest()
baseline = '68581f0b2'
header = 'quasar/include/quasar_astc_hdr.h'
old = subprocess.check_output(['git', 'show', baseline + ':' + header], cwd=root)
include = out / 'include'
include.mkdir()
(include / 'quasar_astc_hdr.h').write_bytes(old)
flags = ['-D' + v for v in ['HAVE___BUILTIN_FFS', 'HAVE___BUILTIN_FFSLL', 'HAVE___BUILTIN_CLZ',
    'HAVE___BUILTIN_CLZLL', 'HAVE___BUILTIN_CTZ', 'HAVE___BUILTIN_UNREACHABLE', 'HAVE_STRUCT_TIMESPEC']]
exe = out / 'baseline.exe'
subprocess.run([str(a.zig), 'c++', '-std=c++17', '-O2', '-Wall', '-Wextra', '-Werror', *flags,
    '-I' + str(include), '-Imesa/src', '-Imesa/include', '-Iquasar/include',
    '-Imesa/src/compiler/glsl', 'quasar/tools/bc6-astc-hdr-host.cpp', '-o', str(exe)], cwd=root, check=True)
files = ['corpus.astc', 'baseline.astc', 'model.rgba16', 'source.rgba16', 'gpu-input.bin', 'gpu-expected.bin']
expected = {n: sha((a.session / n).read_bytes()) for n in files}
records = []
for pair in range(3):
    for name in (['r2', 'r3'] if pair % 2 == 0 else ['r3', 'r2']):
        folder = out / (str(pair) + '-' + name)
        folder.mkdir()
        binary = exe if name == 'r2' else a.session / 'bc6-astc-hdr-host.exe'
        run = subprocess.run([str(binary.resolve()), str(folder)], capture_output=True, text=True, check=True)
        assert 'PASS hdr_host' in run.stdout
        (folder / 'result.txt').write_text(run.stdout, encoding='utf-8')
        actual = {n: sha((folder / n).read_bytes()) for n in files}
        assert actual == expected, name
        ms = float(re.search(r'candidate_median_ms=([\d.]+)', run.stdout)[1])
        records.append({'pair': pair, 'variant': name, 'median_cpu_ms': ms, 'output_sha256': actual})
medians = {n: statistics.median(r['median_cpu_ms'] for r in records if r['variant'] == n) for n in ['r2', 'r3']}
result = {'status': 'PASS', 'baseline_commit': baseline, 'baseline_header_sha256': sha(old),
          'candidate_header_lf_sha256': sha((root / header).read_bytes().replace(b'\r\n', b'\n')),
          'corpus_blocks': 34304, 'gpu_fixture_cases': 3585, 'output_byte_identical': True,
          'gpu_timing': False, 'cpu_ms': medians, 'cpu_speedup': medians['r2'] / medians['r3'],
          'scope': 'Three alternating process pairs; each reports the median of five CPU samples of 10240 block encodes. No game or GPU speed claim.',
          'records': records}
(out / 'comparison.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
print(json.dumps({k: result[k] for k in ['status', 'output_byte_identical', 'cpu_ms', 'cpu_speedup']}))
