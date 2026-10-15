"""Compare the shared GPU/host decoder with the original upstream Mesa CPU routines."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('source', type=Path)
p.add_argument('output', type=Path)
p.add_argument('--zig', type=Path, required=True)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
a.output.mkdir(parents=True, exist_ok=False)
bptc = a.source / 'src/util/format/texcompress_bptc_tmp.h'
rgtc = a.source / 'src/util/texcompress_rgtc_tmp.h'
text = bptc.read_text()
text = text[:text.index('static void\nwrite_bits')]
text = '\n'.join(line for line in text.splitlines() if not line.startswith('#include')) + '\n#endif\n'
prelude = '''#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <cassert>
#define MIN2(a,b) ((a)<(b)?(a):(b))
#define MAX2(a,b) ((a)>(b)?(a):(b))
#define FP16_ONE 0x3c00
#define util_ffs __builtin_ffs
#define ffs __builtin_ffs
static int util_sign_extend(int value,int bits) { return (value ^ (1 << (bits-1))) - (1 << (bits-1)); }
static float _mesa_half_to_float(uint16_t bits) { _Float16 value; memcpy(&value,&bits,2); return float(value); }
'''
rgtc_text = rgtc.read_text()
fetch = rgtc_text[:rgtc_text.index('static void TAG(write_rgtc_encoded_channel)')]
for label, kind, low, high in [('unsigned', 'uint8_t', 0, 255), ('signed', 'int8_t', -127, 127)]:
    text += f'\n#define TYPE {kind}\n#define T_MIN ({low})\n#define T_MAX {high}\n#define TAG(name) ref_{label}_##name\n'
    text += fetch + '\n#undef TYPE\n#undef T_MIN\n#undef T_MAX\n#undef TAG\n'
reference = a.output / 'bc-reference.h'
reference.write_text(prelude + text)
binary = a.output / 'bc-decode-host.exe'
inputs = [bptc, rgtc, root / 'quasar/include/quasar_bc_decode.h', root / 'quasar/include/quasar_bc_tables.h',
          root / 'quasar/tests/bc-decode-host.cpp']
command = [str(a.zig), 'c++', '-std=c++17', '-O2', '-UNDEBUG', '-Wall', '-Wextra', '-Werror',
           '-Wno-unused-function', '-Wno-missing-field-initializers', '-Wno-sign-compare',
           '-I' + str(root / 'quasar/include'), '-I' + str(a.output.resolve()), str(inputs[-1]), '-o', str(binary)]
r = subprocess.run(command, capture_output=True, text=True)
(a.output / 'build.log').write_text(r.stdout + r.stderr)
if r.returncode:
    raise RuntimeError(r.stderr)
r = subprocess.run([str(binary)], capture_output=True, text=True)
(a.output / 'validation.log').write_text(r.stdout + r.stderr)
if r.returncode:
    raise RuntimeError(r.stdout + r.stderr)
result = {'status': 'PASS', 'command': command, 'gpu_tested': False, 'result': r.stdout.strip(),
          'inputs': {str(f): hashlib.sha256(f.read_bytes()).hexdigest() for f in inputs},
          'oracle': 'Unmodified Mesa decode routines with host-only utility adapters; includes original MIT notices',
          'rgtc': 'All endpoint pairs; compare integer truncation to Mesa; -128 SNORM endpoints normalized to -127',
          'bc6_alpha': 'Check FP16_ONE directly; upstream reserved-mode alpha writes integer 1 rather than FP16_ONE'}
(a.output / 'validation.json').write_text(json.dumps(result, indent=2) + '\n')
print(r.stdout.strip())
