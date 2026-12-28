#!/usr/bin/env python3
"""Test the Xclipse 940 BC5 comparison build's default and overrides."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--zig', default=os.environ.get('ZIG') or shutil.which('zig'))
parser.add_argument('--cc', default=os.environ.get('CC') or shutil.which('cc') or shutil.which('clang'))
args = parser.parse_args()
compiler = [args.zig, 'cc'] if args.zig else [args.cc]
if not compiler[0]:
    parser.error('Install a C compiler or pass --zig')
root = Path(__file__).resolve().parents[2]
source = (root / 'mesa/src/amd/vulkan/radv_physical_device.c').read_text(encoding='utf-8')
start = source.index('#ifndef QUASAR_940_BC5_ASTC_DEFAULT')
end = source.index('#endif', start) + len('#endif')
definition = source[start:end]
start = source.index('pdev->xclipse_bc_astc = quasar_cached_integer(')
end = source.index(';', start) + 1
assignment = source[start:end]
harness = '''
#include <assert.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
''' + definition + '''
static bool ram;
static int option;
static bool quasar_ram_enabled(void) { return ram; }
static int quasar_cached_integer(const char *env, const char *prop, int base, int fallback)
{
   assert(!strcmp(env, "QUASAR_BC5_ASTC"));
   (void)prop; (void)base;
   return option < 0 ? fallback : option;
}
static bool select_bc5(void)
{
   struct { bool xclipse_bc_astc; } storage, *pdev = &storage;
   ''' + assignment + '''
   return pdev->xclipse_bc_astc;
}
int main(void)
{
   for (int r = 0; r < 2; ++r) {
      ram = r;
      option = -1;
      assert(select_bc5() == (ram || QUASAR_940_BC5_ASTC_DEFAULT));
      option = 0;
      assert(!select_bc5());
      option = 1;
      assert(select_bc5());
   }
   return 0;
}
'''
with tempfile.TemporaryDirectory(prefix='quasar-bc5-default-') as tmp:
    out = Path(tmp)
    c = out / 'policy.c'
    c.write_text(harness, encoding='utf-8')
    for compact in (0, 1):
        binary = out / (f'policy-{compact}.exe' if os.name == 'nt' else f'policy-{compact}')
        subprocess.run(compiler + ['-std=c11', '-Wall', '-Wextra', '-Werror',
                                   f'-DQUASAR_940_BC5_ASTC_DEFAULT={compact}', str(c), '-o', str(binary)], check=True)
        subprocess.run([str(binary)], check=True)
print('bc5_compact_default=PASS')
