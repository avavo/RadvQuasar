"""Exercise the actual color-format and upload-reset adapters after the Mesa 27 import."""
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
inputs = {}

def read(name, prior=False):
    data = (subprocess.check_output(['git', 'show', a.baseline_ref + ':' + name], cwd=root)
            if prior else (root / name).read_bytes()).replace(b'\r\n', b'\n')
    inputs[('baseline/' if prior else '') + name] = hashlib.sha256(data).hexdigest()
    return data.decode()

def function(text, signature):
    start = text.index(signature)
    end = text.index('{', start) + 1
    depth = 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[start:end]

graphics = 'mesa/src/amd/vulkan/radv_pipeline_graphics.c'
prior = function(read(graphics, True), 'static unsigned\nradv_choose_spi_color_format(')
current = function(read(graphics), 'static unsigned\nradv_xclipse_spi_color_format(')
reset = function(read('mesa/src/amd/vulkan/radv_cmd_buffer.c'), 'static void\nradv_reset_cmd_buffer(')
start = reset.index('   radv_xclipse_copy_epoch_reset(cmd_buffer);')
end = reset.index('   for (unsigned i = 0; i < MAX_BIND_POINTS;', start)
reset = reset[start:end]
source = r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define V_028714_SPI_SHADER_FP16_ABGR 1
#define V_028714_SPI_SHADER_UNORM16_ABGR 2
#define V_028714_SPI_SHADER_SNORM16_ABGR 3
#define V_028714_SPI_SHADER_UINT16_ABGR 4
#define V_028714_SPI_SHADER_SINT16_ABGR 5
#define V_028714_SPI_SHADER_32_ABGR 6
typedef unsigned VkFormat;
struct radv_compiler_info { struct { bool xclipse940; } hw; };
static unsigned selected_cf;
static int selected_mode;
static int radv_xclipse_color32_mode(void) { return selected_mode; }
static unsigned radv_choose_spi_color_format_upstream(const struct radv_compiler_info *c,
   VkFormat f, bool blend, bool alpha) { (void)c;(void)f;(void)blend;(void)alpha;return selected_cf; }
'''
source += prior + '\n' + current + r'''
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define RADV_SUBALLOCATOR_CPU_UPLOAD 1
#define VK_COMMAND_BUFFER_RESET_RELEASE_RESOURCES_BIT 1
#define AC_XCLIPSE_940 940
struct bo { unsigned id; };
struct radv_linear_suballoc_buffer {
   void *cpu_map; unsigned offset; uint64_t size; struct bo *bo;
};
struct command { struct radv_linear_suballoc_buffer linear_suballocators[2]; struct { int base; } vk; };
struct physical { struct { unsigned xclipse_model; } info; };
struct device { int ws; };
struct stream { int b; };
static struct physical physical;
static unsigned destroyed, added, epoch;
static bool pressure;
static const struct physical *radv_device_physical(struct device *d) { (void)d;return &physical; }
static bool quasar_memory_snapshot(void) { return pressure; }
static bool quasar_memory_release_upload(bool p, uint64_t size, bool active) {
   assert(size > (1u << 20));assert(!active);return p;
}
static void radv_xclipse_copy_epoch_reset(struct command *c) { (void)c;epoch++; }
static void radv_rmv_log_command_buffer_bo_destroy(struct device *d, struct bo *b) { (void)d;assert(b); }
static void radv_bo_destroy(struct device *d, int *base, struct bo *b) { (void)d;(void)base;destroyed |= 1u << b->id; }
static void radv_cs_add_buffer(int ws, int cs, struct bo *b) { (void)ws;(void)cs;added |= 1u << b->id; }
static void reset_uploads(struct command *cmd_buffer, struct device *device, struct stream *cs, unsigned flags) {
'''
source += reset + r'''
}
int main(void) {
   unsigned color_cases = 0, reset_cases = 0;
   for (unsigned x = 0; x < 2; x++)
   for (selected_mode = 0; selected_mode < 4; selected_mode++)
   for (selected_cf = 0; selected_cf < 32; selected_cf++)
   for (unsigned blend = 0; blend < 2; blend++)
   for (unsigned alpha = 0; alpha < 2; alpha++) {
      struct radv_compiler_info c = { .hw.xclipse940 = x };
      unsigned old = radv_choose_spi_color_format(&c, 0, blend, alpha);
      unsigned now = x && selected_mode ? radv_xclipse_spi_color_format(selected_cf, selected_mode) : selected_cf;
      assert(old == now);color_cases++;
   }
   const uint64_t sizes[] = {0, 1u << 20, (1u << 20) + 4, 8u << 20};
   for (unsigned x = 0; x < 2; x++)
   for (unsigned flags = 0; flags < 2; flags++)
   for (unsigned present = 0; present < 4; present++)
   for (unsigned p = 0; p < 2; p++)
   for (unsigned s = 0; s < ARRAY_SIZE(sizes); s++) {
      struct bo bos[2] = {{0},{1}};
      struct command c = {0};struct device d = {0};struct stream cs = {0};
      pressure = p;physical.info.xclipse_model = x ? AC_XCLIPSE_940 : 0;
      destroyed = added = epoch = 0;
      for (unsigned i = 0; i < 2; i++)
         c.linear_suballocators[i] = (struct radv_linear_suballoc_buffer){ &c, 100, sizes[s], present & (1u << i) ? &bos[i] : NULL };
      bool release = (present & 2) && (flags || (x && sizes[s] > (1u << 20) && p));
      reset_uploads(&c, &d, &cs, flags);
      assert(epoch == 1);assert(destroyed == (release ? 2u : 0u));
      assert(added == (present & ~(release ? 2u : 0u)));
      assert(c.linear_suballocators[0].bo == ((present & 1) ? &bos[0] : NULL));
      for (unsigned i = 0; i < 2; i++) assert(c.linear_suballocators[i].offset == 0);
      if (release) {
         assert(!c.linear_suballocators[1].bo);assert(!c.linear_suballocators[1].cpu_map);
         assert(c.linear_suballocators[1].size == 0);
      }
      reset_cases++;
   }
   printf("PASS color_pairs=%u upload_reset_cases=%u\n", color_cases, reset_cases);
}
'''
unit = a.output / 'mesa-refresh.c'
unit.write_text(source, encoding='utf-8')
binary = a.output / 'mesa-refresh.exe'
command = [str(a.zig), 'cc', '-std=c11', '-O2', '-UNDEBUG', '-Wall', '-Wextra', '-Werror', str(unit), '-o', str(binary)]
build = subprocess.run(command, capture_output=True, text=True)
(a.output / 'build.log').write_text(build.stdout + build.stderr)
build.check_returncode()
run = subprocess.run([str(binary)], capture_output=True, text=True)
(a.output / 'validation.log').write_text(run.stdout + run.stderr)
run.check_returncode()
result = dict(status='PASS', baseline=a.baseline_ref, inputs_sha256=inputs,
              result=run.stdout.strip(), scope='Actual adapter bodies with mocked allocation callbacks; not GPU validation')
(a.output / 'validation.json').write_text(json.dumps(result, indent=2) + '\n')
print(run.stdout.strip())
