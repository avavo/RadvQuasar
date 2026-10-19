"""Compare actual identity, IP normalization and compiler-layout contracts."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--baseline', type=Path, required=True)
p.add_argument('--zig', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
a.output.mkdir(parents=True, exist_ok=False)
inputs = {}
def read(name, old=False):
    data = ((a.baseline if old else root) / name).read_bytes().replace(b'\r\n', b'\n')
    inputs[('baseline/' if old else '') + name] = hashlib.sha256(data).hexdigest()
    return data.decode()
def block(text, signature):
    start = text.index(signature)
    opening = text.index('{', start)
    end, depth = opening + 1, 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[start:end]

prior = read('quasar/include/quasar_device_contract.h', True)
enum = prior[prior.index('enum quasar_soc {'):prior.index('};') + 2]
identify = block(prior, 'static inline enum quasar_soc\nquasar_soc_identify(')
functions = [(enum + '\n' + identify).replace('quasar_soc', 'prior_soc').replace('QUASAR_SOC_', 'PRIOR_SOC_')]
for old, label in [(True, 'prior'), (False, 'current')]:
    gpu = read('mesa/src/amd/common/ac_gpu_info.c', old)
    begin = gpu.index('      if (ip_type == AMD_IP_GFX) {\n', gpu.index('/* Gfx6-8 don'))
    code = block(gpu[begin:], 'if (ip_type == AMD_IP_GFX)')
    functions.append('static void ' + label + '_ip(unsigned ip_type, struct kernel *device_info, struct gpu *info) {\n' + code + '\n}')
    header = read('mesa/src/amd/common/ac_gpu_info.h', old)
    functions.append(block(header, 'struct ac_compiler_info {').replace('ac_compiler_info', label + '_compiler_info', 1) + ';')
    family = read('mesa/src/amd/common/amd_family.c', old)
    functions.append(block(family, 'const char *ac_get_llvm_processor_name(').replace('ac_get_llvm_processor_name(', label + '_processor(', 1))
physical = read('mesa/src/amd/vulkan/radv_physical_device.c', True)
functions.append(block(physical, 'static int\nradv_xclipse_is_wrapper('))
functions.append(block(read('quasar/src/quasar_cache_policy.c'), 'bool\nquasar_module_name_matches('))
read('quasar/include/quasar_device_contract.h')
source = r'''
#include "quasar_device_contract.h"
#include "amd_family.h"
#include "amdgpu_asic_addr.h"
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#define STATIC_ASSERT _Static_assert
#define unreachable(...) abort()
#define FAMILY_MGFX QUASAR_DRM_FAMILY_SGPU
struct kernel { unsigned family, external_rev; };
struct gpu { struct { unsigned ver_minor; } ip[AMD_NUM_IP_TYPES]; };
struct dl_phdr_info { const char *dlpi_name; };
@FUNCTIONS@
int main(void) {
   _Static_assert(sizeof(struct prior_compiler_info) == 64, "prior cache bytes");
   _Static_assert(sizeof(struct current_compiler_info) == 64, "current cache bytes");
   _Static_assert(offsetof(struct prior_compiler_info, desc_gfx_level) == offsetof(struct current_compiler_info, desc_gfx_level), "descriptor ABI");
   _Static_assert(sizeof(enum quasar_soc) == 4 && AC_XCLIPSE_940 == 3 && AC_XCLIPSE_UNKNOWN == 8 && AC_XCLIPSE_NONE == 0, "device model ABI");
   const char *soc[] = {NULL, "", "s5e9945", "s5e9935", "S5E9945", "unknown", "s5e9945x", "s5e8845"};
   unsigned identities = 0, ips = 0, paths = 0;
   const unsigned models[] = {0, 8, 3};
   for (unsigned device = 0; device < 2; ++device)
   for (unsigned revision = 0; revision < 65536; ++revision)
   for (unsigned text = 0; text < sizeof(soc)/sizeof(soc[0]); ++text) {
      unsigned id = device ? 0x73a0 : 0x744c;
      unsigned rev = (revision << 16) | (revision ^ 0x0200);
      assert(models[prior_soc_identify(id, rev, soc[text])] == (unsigned)quasar_soc_identify(id, rev, soc[text]));
      ++identities;
   }
   for (unsigned family = 0; family < 256; ++family)
   for (unsigned revision = 0; revision < 256; ++revision)
   for (unsigned engine = 0; engine < 2; ++engine) {
      struct kernel k = {family, revision}; struct gpu left = {0}, right = {0};
      for (unsigned i = 0; i < AMD_NUM_IP_TYPES; ++i) left.ip[i].ver_minor = right.ip[i].ver_minor = revision + i;
      prior_ip(engine ? AMD_IP_GFX : AMD_IP_COMPUTE, &k, &left);
      current_ip(engine ? AMD_IP_GFX : AMD_IP_COMPUTE, &k, &right);
      assert(!memcmp(&left, &right, sizeof(left))); ++ips;
   }
   const char *prefixes[] = {"", "/", "/data/app/", "x", "prefix/", "prefix//", "./", "../"};
   const char *names[] = {"libvulkan_wrapper.so", "libvulkan_wrapper.so.1", "libvulkan_wrapper.sox", "xlibvulkan_wrapper.so", "wrapper.so", "", "libvulkan_wrapper.so/", "other/libvulkan_wrapper.so"};
   for (unsigned p = 0; p < sizeof(prefixes)/sizeof(prefixes[0]); ++p)
   for (unsigned n = 0; n < sizeof(names)/sizeof(names[0]); ++n) {
      char path[256]; snprintf(path, sizeof(path), "%s%s", prefixes[p], names[n]);
      struct dl_phdr_info module = {path};
      assert((bool)radv_xclipse_is_wrapper(&module, sizeof(module), NULL) == quasar_module_name_matches(path, "libvulkan_wrapper.so")); ++paths;
   }
   assert(!quasar_module_name_matches(NULL, "libvulkan_wrapper.so"));
   assert(!quasar_module_name_matches("x", NULL) && !quasar_module_name_matches("x", ""));
   const enum radeon_family families[] = {CHIP_MAGELLAN, CHIP_NAVI31, CHIP_NAVI21, CHIP_NAVI10};
   for (unsigned i = 0; i < sizeof(families)/sizeof(families[0]); ++i)
      assert(!strcmp(prior_processor(families[i]), current_processor(families[i])));
   printf("identity=PASS soc_decisions=%u ip_states=%u module_paths=%u cache_struct_bytes=64 model_abi=0,3,8 processor_targets=4\n", identities, ips, paths);
   return 0;
}
'''.replace('@FUNCTIONS@', '\n\n'.join(functions))
generated = a.output / 'identity.c'
generated.write_text(source, encoding='utf-8')
binary = a.output / 'identity.exe'
cmd = [str(a.zig), 'cc', '-std=c11', '-O2', '-UNDEBUG', '-Wall', '-Wextra', '-Werror',
       '-I' + str(root / 'quasar/include'), '-I' + str(root / 'mesa/src/amd/common'),
       '-I' + str(root / 'mesa/src/amd/addrlib/src'), str(generated), '-o', str(binary)]
build = subprocess.run(cmd, capture_output=True, text=True)
(a.output / 'build.log').write_text(build.stdout + build.stderr)
if build.returncode: raise RuntimeError(build.stderr)
run = subprocess.run([str(binary)], capture_output=True, text=True)
(a.output / 'run.log').write_text(run.stdout + run.stderr)
if run.returncode: raise RuntimeError(run.stdout + run.stderr)
(a.output / 'summary.json').write_text(json.dumps({'status': 'PASS', 'gpu_work_submitted': False,
    'result': run.stdout.strip(), 'inputs_sha256': inputs,
    'binary_sha256': hashlib.sha256(binary.read_bytes()).hexdigest()}, indent=2) + '\n')
print(run.stdout.strip())
