/* SPDX-License-Identifier: MIT */
#include "quasar_radv_platform.h"
#include "quasar_options.h"
#include "ac_gpu_info.h"
#include "ac_pm4.h"
#include "amdgfxregs.h"
#include "sid.h"
#include "radv_xclipse_ctxinit_940.h"
#include "radv_xclipse_ctxinit_540.h"

static bool
quasar_context_entry_enabled(uint32_t reg, bool cvc)
{
   return cvc || (reg != 0x02835c && (reg < 0x028374 || reg > 0x02838c));
}

struct quasar_queue_policy
quasar_queue_policy(const struct radeon_info *info)
{
   const int context = quasar_cached_integer("RADV_XCLIPSE_CTXINIT", "debug.radv_xclipse_ctxinit", 10, -1);
   struct quasar_queue_policy policy = {
      .restore_context = info->xclipse_model == AC_XCLIPSE_940 && (context < 0 || context == 1),
      .restore_context_540 = (info->xclipse_model == AC_XCLIPSE_540 ||
                              info->xclipse_model == AC_XCLIPSE_530) && (context < 0 || context == 1),
      /* TITAN's context restore replaces CLEAR_STATE. Mode 2 disables both;
       * only mode 0 explicitly allows the kernel clear-state buffer. */
      .disable_clear_state = info->xclipse_model == AC_XCLIPSE_530 && context != 0,
      .restore_cvc = info->xclipse_cvc_init,
      .cache_gl2 = quasar_cached_integer("RADV_XCLIPSE_CBGL2", "debug.radv_xclipse_cbgl2", 10, 0) != 0,
      .keep_perfmon = info->gfx11_shader_core,
   };
   if (policy.restore_context)
      for (unsigned i = 0; i < sizeof(radv_xclipse_ctx_init_940) / sizeof(radv_xclipse_ctx_init_940[0]); ++i)
         policy.context_registers += quasar_context_entry_enabled(radv_xclipse_ctx_init_940[i].reg, policy.restore_cvc);
   if (policy.restore_context_540)
      policy.context_registers += sizeof(radv_xclipse_ctx_init_540) / sizeof(radv_xclipse_ctx_init_540[0]);
   return policy;
}

void
quasar_queue_restore_context(struct ac_pm4_state *pm4, const struct quasar_queue_policy *policy)
{
   if (policy->restore_context)
      for (unsigned i = 0; i < sizeof(radv_xclipse_ctx_init_940) / sizeof(radv_xclipse_ctx_init_940[0]); ++i) {
         const uint32_t address = radv_xclipse_ctx_init_940[i].reg;
         if (quasar_context_entry_enabled(address, policy->restore_cvc))
            ac_pm4_set_reg(pm4, address, radv_xclipse_ctx_init_940[i].val);
      }
   if (policy->restore_context_540)
      for (unsigned i = 0; i < sizeof(radv_xclipse_ctx_init_540) / sizeof(radv_xclipse_ctx_init_540[0]); ++i)
         ac_pm4_set_reg(pm4, radv_xclipse_ctx_init_540[i].reg, radv_xclipse_ctx_init_540[i].val);
}

void
quasar_queue_restore_power(struct ac_pm4_state *pm4, const struct quasar_queue_policy *policy)
{
   const struct quasar_context_write writes[] = {
      {R_036020_CP_PERFMON_CNTL, S_036020_PERFMON_STATE(V_036020_CP_PERFMON_STATE_STOP_COUNTING)},
   };
   if (policy->keep_perfmon)
      for (unsigned i = 0; i < sizeof(writes) / sizeof(writes[0]); ++i)
         ac_pm4_set_reg(pm4, writes[i].address, writes[i].value);
}

unsigned
quasar_context_overrides(enum quasar_soc model, enum quasar_context_event event, uint32_t value,
                         struct quasar_context_write *write)
{
   /* These debug register overrides belong to the original 940 tuning profile. */
   if (model != QUASAR_SOC_940) return 0;
   switch (event) {
   case QUASAR_CONTEXT_NGG: {
      int depth = quasar_cached_integer("RADV_XCLIPSE_NGGREUSE", "debug.radv_xclipse_nggreuse", 10, -1);
      if (depth < 0) return 0;
      if (depth > 255) depth = 255;
      *write = (struct quasar_context_write){R_028838_PA_CL_NGG_CNTL, S_028838_VERTEX_REUSE_DEPTH(depth)};
      return 1;
   }
   case QUASAR_CONTEXT_STAGES: {
      int offset = quasar_cached_integer("RADV_XCLIPSE_STAGES_AT", "debug.radv_xclipse_stages_at", 0, 0);
      if (offset < 1 || (unsigned)offset >= (SI_CONTEXT_REG_END - SI_CONTEXT_REG_OFFSET) / 4) return 0;
      *write = (struct quasar_context_write){R_028000_DB_RENDER_CONTROL + 4u * (unsigned)offset, value};
      return 1;
   }
   }
   return 0;
}

bool
quasar_draw_needs_vgt_barrier(enum quasar_soc model, bool previous_culling)
{
   switch (model) {
   case QUASAR_SOC_940:
   case QUASAR_SOC_540:
   case QUASAR_SOC_920:
   case QUASAR_SOC_530:
      return previous_culling;
   default:
      return false;
   }
}
