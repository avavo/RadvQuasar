"""Exercise actual draw/dispatch/ray drain call sites without diagnostic flags."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--output', type=Path, required=True)
p.add_argument('--zig', type=Path, required=True)
p.add_argument('--baseline-ref', default='fd7045a01')
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
out = a.output.resolve()
out.mkdir(parents=True, exist_ok=False)
name = 'mesa/src/amd/vulkan/radv_cmd_buffer.c'
current = (root / name).read_text(encoding='utf-8')
baseline = subprocess.check_output(['git', 'rev-parse', a.baseline_ref], cwd=root, text=True).strip()
prior = subprocess.check_output(['git', 'show', baseline + ':' + name], cwd=root).decode('utf-8')


def function(text, signature):
    begin = re.search(r'^' + re.escape(signature), text, re.M).start()
    end, depth = text.index('{', begin) + 1, 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[begin:end]


source = r'''
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#define AC_XCLIPSE_940 940
#define RADV_XCLIPSE_HANG_WA_DRAW 1
#define RADV_XCLIPSE_HANG_WA_TS 2
#define AC_BARRIER_SYNC_VS 1
#define AC_BARRIER_SYNC_PS 2
#define AC_BARRIER_SYNC_CS 4
struct radv_physical_device { struct { unsigned xclipse_model; } info; };
struct radv_device { bool debug_after_draw; };
struct radv_cmd_buffer { unsigned seen; };
static void radv_cmd_buffer_debug_after_draw(struct radv_cmd_buffer *c, unsigned mask) { c->seen = mask; }
'''
source += 'static unsigned\n' + function(current, 'radv_xclipse_hang_wa(') + '\n'
callbacks = ['draw', 'dispatch', 'trace_rays']
for label, text in [('prior', prior), ('current', current)]:
    for callback in callbacks:
        body = function(text, 'radv_after_' + callback + '(')
        match = re.search(r'if \(([^;]+?)\)\s*\n\s*radv_cmd_buffer_debug_after_draw\(cmd_buffer, ([^;]+)\);', body)
        assert match, callback
        source += ('static void ' + label + '_' + callback + '(struct radv_cmd_buffer *cmd_buffer, '
                   'const struct radv_device *device, const struct radv_physical_device *pdev) {\n'
                   '(void)pdev;\n' + match[0] + '\n}\n')
source += r'''
int main(void) {
   const char *value = getenv("RADV_XCLIPSE_HANG_WA");
   int mode = value && *value ? atoi(value) : 2;
   if (mode < 0 || mode > 3) mode = 2;
   unsigned cases = 0, restored = 0;
   for (unsigned gpu = 0; gpu < 2; ++gpu)
   for (unsigned debug = 0; debug < 2; ++debug) {
      struct radv_physical_device physical = { .info.xclipse_model = gpu ? 940 : 0 };
      struct radv_device dev = { .debug_after_draw = debug };
      struct radv_cmd_buffer cb = {0};
      unsigned masks[] = {3, 4, 4};
      void (*old[])(struct radv_cmd_buffer *, const struct radv_device *, const struct radv_physical_device *) = {
         prior_draw, prior_dispatch, prior_trace_rays};
      void (*now[])(struct radv_cmd_buffer *, const struct radv_device *, const struct radv_physical_device *) = {
         current_draw, current_dispatch, current_trace_rays};
      for (unsigned i = 0; i < 3; ++i) {
         old[i](&cb, &dev, &physical);
         assert(cb.seen == (debug ? masks[i] : 0));
         unsigned previous = cb.seen;
         cb.seen = 0;
         now[i](&cb, &dev, &physical);
         assert(cb.seen == ((debug || (gpu && (mode & 1))) ? masks[i] : 0));
         restored += cb.seen != previous;
         cb.seen = 0;
         cases++;
      }
   }
   printf("draw_drain=PASS mode=%d cases=%u restored=%u\n", mode, cases, restored);
}
'''
generated, binary = out / 'draw-drain.c', out / 'draw-drain.exe'
generated.write_text(source, encoding='utf-8', newline='\n')
subprocess.run([str(a.zig), 'cc', '-std=c11', '-O2', '-UNDEBUG', '-Wall', '-Wextra', '-Werror',
                str(generated), '-o', str(binary)], check=True)
import os
records = []
for mode in ['', '0', '1', '2', '3', '9']:
    env = dict(os.environ, RADV_XCLIPSE_HANG_WA=mode)
    run = subprocess.run([str(binary)], env=env, text=True, capture_output=True, check=True)
    records.append(dict(environment=mode, output=run.stdout.strip()))
    print(run.stdout.strip())
result = dict(status='PASS', cases=72, baseline_commit=baseline, records=records, gpu_tested=False,
              scope='Actual option parser and drain call-site predicates; stub callback records VS/PS/CS masks. Does not validate GPU execution or diagnose ERR_GFX_D3D_DEFERRED_MEM.',
              source_lf_sha256={n: hashlib.sha256((root / n).read_bytes().replace(b'\r\n', b'\n')).hexdigest()
                                for n in [name, 'quasar/scripts/test-xclipse-draw-drain.py']})
(out / 'results.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8', newline='\n')
