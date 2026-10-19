"""Compare actual compute-ID and NGG option assignments before/after the residual rewrite."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--baseline-ref', required=True)
p.add_argument('--zig', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
a.output.mkdir(parents=True, exist_ok=False)
baseline = subprocess.check_output(['git', 'rev-parse', a.baseline_ref + '^{commit}'], text=True, cwd=root).strip()
inputs = {}

def assignment(name, marker, prior):
    data = (subprocess.check_output(['git', 'show', baseline + ':' + name], cwd=root)
            if prior else (root / name).read_bytes()).replace(b'\r\n', b'\n')
    inputs[('baseline/' if prior else '') + name] = hashlib.sha256(data).hexdigest()
    text = data.decode()
    start = text.index(marker)
    return text[start:text.index(';', start) + 1]

source = r'''
#include <assert.h>
#include <stdio.h>
#include "amd_family.h"
#include "quasar_device_contract.h"
#include "quasar_gpu_policy.h"
struct gpu { unsigned gfx_level, family; bool gfx11_shader_core, has_graphics; };
struct result { bool local_invocation_ids_packed; };
struct compiler { struct gpu *ac; struct { bool gfx11_ge; } hw; };
struct options { bool disable_streamout; };
'''
for prior, label in [(True, 'prior'), (False, 'current')]:
    packed = assignment('mesa/src/amd/common/ac_gpu_info.c', 'out->local_invocation_ids_packed =', prior)
    stream = assignment('mesa/src/amd/vulkan/radv_shader.c', 'options.disable_streamout =', prior)
    source += f'bool {label}_packed(struct gpu *info) {{ struct result result, *out=&result; {packed} return result.local_invocation_ids_packed; }}\n'
    source += f'bool {label}_stream(struct compiler *compiler_info) {{ struct options options; {stream} return options.disable_streamout; }}\n'
source += r'''
int main(void) {
   unsigned packed_cases=0, stream_cases=0;
   for (unsigned level=0; level<=GFX12_1+1; ++level)
      for (unsigned family=0; family<=CHIP_LAST; ++family)
         for (unsigned flags=0; flags<8; ++flags) {
            struct gpu info={level,family,(flags&1)!=0,(flags&2)!=0};
            struct compiler compiler={&info,{(flags&4)!=0}};
            assert(prior_packed(&info)==current_packed(&info)); ++packed_cases;
            assert(prior_stream(&compiler)==current_stream(&compiler)); ++stream_cases;
         }
   printf("PASS packed_local_ids=%u streamout=%u\n",packed_cases,stream_cases);
   return 0;
}
'''
generated = a.output / 'residuals.c'
generated.write_text(source, encoding='utf-8', newline='\n')
binary = a.output.resolve() / 'residuals.exe'
command = [str(a.zig), 'cc', '-std=c11', '-O2', '-UNDEBUG', '-Wall', '-Wextra', '-Werror',
           '-I' + str(root / 'quasar/include'), '-I' + str(root / 'mesa/src/amd/common'),
           str(generated), '-o', str(binary)]
built = subprocess.run(command, capture_output=True, text=True)
(a.output / 'build.log').write_text(built.stdout + built.stderr, encoding='utf-8')
if built.returncode:
    raise RuntimeError(built.stderr)
run = subprocess.run([str(binary)], capture_output=True, text=True)
(a.output / 'run.log').write_text(run.stdout + run.stderr, encoding='utf-8')
if run.returncode or not run.stdout.startswith('PASS '):
    raise RuntimeError(run.stdout + run.stderr)
for name in ['quasar/include/quasar_device_contract.h', 'quasar/include/quasar_gpu_policy.h',
             'mesa/src/amd/common/amd_family.h', 'quasar/scripts/test-port-residuals.py']:
    inputs[name] = hashlib.sha256((root/name).read_bytes().replace(b'\r\n', b'\n')).hexdigest()
result = {'status':'PASS', 'baseline_commit':baseline, 'result':run.stdout.strip(),
          'method':'Real source assignments, full AMD enum ranges plus boundary sentinels, graphics/core/geometry combinations; dependencies stubbed.',
          'gpu_tested':False, 'input_lf_sha256':inputs,
          'generated_source_sha256':hashlib.sha256(generated.read_bytes()).hexdigest(),
          'executable_sha256':hashlib.sha256(binary.read_bytes()).hexdigest()}
(a.output/'summary.json').write_text(json.dumps(result, indent=2)+'\n', encoding='utf-8', newline='\n')
print(run.stdout.strip())
