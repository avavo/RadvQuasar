/* SPDX-License-Identifier: MIT */
#include "quasar_radv_platform.h"
#include "ac_gpu_info.h"
#include "ac_pm4.h"
#include "amdgfxregs.h"
#include "sid.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int context_request = -1, cache_request, depth_request = -1, stage_request;
static unsigned writes, previous, cvc_writes, power_writes;

int quasar_cached_integer(const char *name, const char *property, int base, int fallback);
int
quasar_cached_integer(const char *name, const char *property, int base, int fallback)
{
   (void)property; (void)base; (void)fallback;
   if (!strcmp(name, "RADV_XCLIPSE_CTXINIT")) return context_request;
   if (!strcmp(name, "RADV_XCLIPSE_CBGL2")) return cache_request;
   if (!strcmp(name, "RADV_XCLIPSE_NGGREUSE")) return depth_request;
   if (!strcmp(name, "RADV_XCLIPSE_STAGES_AT")) return stage_request;
   assert(0); return 0;
}

void
ac_pm4_set_reg(struct ac_pm4_state *state, unsigned reg, uint32_t value)
{
   (void)state;
   if (reg == R_036020_CP_PERFMON_CNTL) {
      assert(value == S_036020_PERFMON_STATE(V_036020_CP_PERFMON_STATE_STOP_COUNTING));
      ++power_writes; return;
   }
   assert(reg >= SI_CONTEXT_REG_OFFSET && reg < SI_CONTEXT_REG_END && !(reg & 3));
   assert(!writes || reg > previous); previous = reg; ++writes;
   cvc_writes += reg == 0x02835c || (reg >= 0x028374 && reg <= 0x02838c);
}

int main(void)
{
   const int requests[] = {-9, -1, 0, 1, 2, 10};
   unsigned configurations = 0;
   for (unsigned chip = 0; chip < 2; ++chip)
   for (unsigned cvc = 0; cvc < 2; ++cvc)
   for (unsigned core = 0; core < 2; ++core)
   for (unsigned setting = 0; setting < 6; ++setting)
   for (unsigned cache = 0; cache < 2; ++cache) {
      struct radeon_info info = {0};
      info.xclipse_model = chip ? AC_XCLIPSE_940 : AC_XCLIPSE_UNKNOWN;
      info.xclipse_cvc_init = cvc; info.gfx11_shader_core = core;
      context_request = requests[setting]; cache_request = cache;
      struct quasar_queue_policy policy = quasar_queue_policy(&info);
      bool enabled = chip && (context_request < 0 || context_request == 1);
      assert(policy.restore_context == enabled && policy.cache_gl2 == !!cache);
      writes = previous = cvc_writes = power_writes = 0;
      quasar_queue_restore_context(NULL, &policy);
      quasar_queue_restore_power(NULL, &policy);
      assert(writes == policy.context_registers && power_writes == core);
      assert(cvc_writes == (enabled && cvc ? 8u : 0u));
      assert(!enabled || writes > 600);
      ++configurations;
   }
   const enum quasar_soc models[] = {QUASAR_SOC_OTHER, QUASAR_SOC_530, QUASAR_SOC_540, QUASAR_SOC_920, QUASAR_SOC_940};
   for (unsigned i = 0; i < sizeof(models) / sizeof(models[0]); ++i)
      for (unsigned j = 0; j < sizeof(requests) / sizeof(requests[0]); ++j) {
         struct radeon_info info = {0};
         info.xclipse_model = models[i];
         context_request = requests[j];
         struct quasar_queue_policy policy = quasar_queue_policy(&info);
         assert(policy.disable_clear_state == (models[i] == QUASAR_SOC_530 && context_request != 0));
         if (models[i] == QUASAR_SOC_530)
            assert(policy.restore_context_540 == (context_request < 0 || context_request == 1));
      }
   struct quasar_context_write write;
   const int depths[] = {-1, 0, 1, 255, 256, 2147483647};
   for (unsigned i = 0; i < sizeof(depths) / sizeof(depths[0]); ++i) {
      depth_request = depths[i];
      assert(quasar_context_overrides(QUASAR_SOC_OTHER, QUASAR_CONTEXT_NGG, 0, &write) == 0);
      unsigned count = quasar_context_overrides(QUASAR_SOC_940, QUASAR_CONTEXT_NGG, 0, &write);
      assert(count == (depth_request >= 0));
      if (count) assert(write.address == R_028838_PA_CL_NGG_CNTL &&
                        write.value == S_028838_VERTEX_REUSE_DEPTH(depth_request > 255 ? 255 : depth_request));
   }
   const int offsets[] = {-1, 0, 1, 0x2a6, 8191, 8192, 32767};
   for (unsigned i = 0; i < sizeof(offsets) / sizeof(offsets[0]); ++i) {
      stage_request = offsets[i];
      unsigned count = quasar_context_overrides(QUASAR_SOC_940, QUASAR_CONTEXT_STAGES, 0x12345678, &write);
      assert(count == (stage_request > 0 && stage_request < 8192));
      if (count) assert(write.address == SI_CONTEXT_REG_OFFSET + 4u * stage_request && write.value == 0x12345678);
   }
   assert(quasar_draw_needs_vgt_barrier(QUASAR_SOC_940, true));
   assert(quasar_draw_needs_vgt_barrier(QUASAR_SOC_540, true));
   assert(!quasar_draw_needs_vgt_barrier(QUASAR_SOC_940, false));
   assert(!quasar_draw_needs_vgt_barrier(QUASAR_SOC_SGPU_UNKNOWN, true));
   printf("PASS radv_platform configurations=%u ordered_registers=PASS cvc_entries=8 power_guard=PASS invalid_offsets=rejected\n", configurations);
   return 0;
}
