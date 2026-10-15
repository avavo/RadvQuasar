"""Run the exact BC resource functions with allocation failures and concurrent mode changes."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('source', type=Path)
p.add_argument('output', type=Path)
p.add_argument('--zig', type=Path, default=Path('C:/Users/usuario/tools/zigx/zig-x86_64-windows-0.15.2/zig.exe'))
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
source = a.source / 'src/amd/vulkan/meta/radv_meta_bc_decode.c'
text = source.read_text(encoding='utf-8')

def extract(signature):
    begin = text.index(signature)
    end = text.index('{', begin) + 1
    depth = 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[begin:end] + '\n'

functions = extract('static bool\nbc_hist_init(') + extract('void\nradv_device_finish_meta_xclipse_bc(')
a.output.mkdir(parents=True, exist_ok=True)
(a.output / 'tested_minimal_bcn.inc').write_text(functions, encoding='utf-8', newline='\n')
binary = a.output / 'minimal-bcn-resources.exe'
subprocess.run([str(a.zig), 'c++', '-std=c++17', '-O2', '-Wall', '-Wextra', '-Werror',
                '-I' + str(a.output), '-I' + str(a.source / 'include'),
                str(root / 'quasar/tests/minimal-bcn-resources-host.cpp'), '-o', str(binary)], check=True)
result = subprocess.run([str(binary)], capture_output=True, text=True, check=True, timeout=60)
(a.output / 'minimal-bcn-resources.log').write_text(result.stdout, encoding='utf-8')
sha = lambda data: hashlib.sha256(data).hexdigest()
record = {'status': 'PASS', 'gpu_tested': False, 'function_sha256': sha(functions.encode()),
          'source_lf_sha256': sha(source.read_bytes().replace(b'\r\n', b'\n')),
          'harness_sha256': sha((root / 'quasar/tests/minimal-bcn-resources-host.cpp').read_bytes()),
          'scope': 'Actual resource allocation/lifetime code; simulated BOs, mutex concurrency and OOM/map failures.'}
(a.output / 'minimal-bcn-resources.json').write_text(json.dumps(record, indent=2) + '\n')
print(result.stdout, end='')
