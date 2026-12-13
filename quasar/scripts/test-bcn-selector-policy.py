"""Verify that explicit Quasar BCn profiles select the driver that implements them."""
import argparse
from pathlib import Path
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--zig', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
out = a.output.resolve()
out.mkdir(parents=True, exist_ok=False)
source = r'''
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "quasar_bcn_selector_policy.h"
static const char *enabled;
static int is_one(const char *name) {
   return enabled && strcmp(enabled, name) == 0;
}
int main(void) {
   static const char *const flags[] = {
      "QUASAR_BCN", "QUASAR_RAM", "QUASAR_BCN_FIDELITY",
      "QUASAR_BCN_LOW_MEMORY", "QUASAR_BCN_EXTREME_MEMORY",
   };
   assert(!quasar_bcn_selector_use_legacy(is_one));
   for (unsigned i = 0; i < sizeof(flags) / sizeof(flags[0]); ++i) {
      enabled = flags[i];
      assert(quasar_bcn_selector_use_legacy(is_one));
   }
   enabled = "QUASAR_BCN_LOW_MEMORY=1";
   assert(!quasar_bcn_selector_use_legacy(is_one));
   enabled = NULL;
   assert(!quasar_bcn_selector_use_legacy(is_one));
   puts("bcn_selector_policy=PASS default=bcnshim explicit_profiles=legacy");
   return 0;
}
'''
generated, binary = out / 'selector-policy.c', out / 'selector-policy.exe'
generated.write_text(source, encoding='utf-8', newline='\n')
subprocess.run([str(a.zig), 'cc', '-std=c11', '-O2', '-UNDEBUG', '-Wall', '-Wextra', '-Werror',
                '-I' + str(root / 'quasar/include'), str(generated), '-o', str(binary)], check=True)
run = subprocess.run([str(binary)], capture_output=True, text=True, check=True)
print(run.stdout.strip())
