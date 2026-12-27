/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_ZPP_POLICY_H
#define QUASAR_ZPP_POLICY_H

#include <stdint.h>

#include "quasar_device_contract.h"

struct quasar_xclipse_binner_policy {
   uint16_t bin_width;
   uint16_t bin_height;
   uint16_t context_states;
   uint16_t persistent_states;
   uint32_t cntl_1;
   uint32_t cntl_2;
   uint16_t zpp_max_vertices;
};

static inline const struct quasar_xclipse_binner_policy *
quasar_xclipse_binner_policy_for_model(enum quasar_soc model)
{
   static const struct quasar_xclipse_binner_policy policies[] = {
      [QUASAR_SOC_920] = {64, 64, 3, 8, 0x03ff0154, 0x00c00000, 3000},
      [QUASAR_SOC_530] = {0, 0, 4, 32, 0x06ff0154, 0x03e00000, 4096},
      /* Retain Quasar's existing 940 cap, which was higher than the reference value. */
      [QUASAR_SOC_940] = {64, 128, 4, 32, 0x01ff00a9, 0x03e00000, 8192},
      [QUASAR_SOC_540] = {32, 64, 4, 32, 0x06ff0154, 0x03e00000, 0},
      /* TRITON, GALILEO and JUNO values from JimVulkan 1fb017bd.
       * These policies remain opt-in until tested on the respective devices. */
      [QUASAR_SOC_550] = {64, 64, 4, 32, 0x01ff00a9, 0x03e00000, 0},
      [QUASAR_SOC_950] = {128, 128, 4, 8, 0x01ff00a9, 0x03e00000, 4096},
      [QUASAR_SOC_960] = {128, 128, 4, 32, 0x01ff00a9, 0x03e00000, 0},
   };

   if (model < QUASAR_SOC_920 || model > QUASAR_SOC_960)
      return 0;
   return &policies[model];
}

static inline bool
quasar_xclipse_vendor_binner_enabled(enum quasar_soc model, bool opt_in)
{
   return opt_in && model != QUASAR_SOC_940 && quasar_xclipse_binner_policy_for_model(model);
}

/* The per-model ZPP limits and the two GFX11 register bases follow the
 * published JimVulkan RADV Xclipse table. Quasar keeps ZPP opt-in and limits
 * draws to its existing conservative direct-draw path.
 */
static inline uint32_t
quasar_zpp_hardware_limit(enum quasar_soc model)
{
   const struct quasar_xclipse_binner_policy *policy = quasar_xclipse_binner_policy_for_model(model);
   return policy ? policy->zpp_max_vertices : 0;
}

static inline uint32_t
quasar_zpp_resolve_limit(enum quasar_soc model, uint32_t requested)
{
   const uint32_t cap = quasar_zpp_hardware_limit(model);
   return requested && requested <= cap ? requested : 0;
}

static inline uint32_t
quasar_zpp_binner_cntl2_base(enum quasar_soc model)
{
   const struct quasar_xclipse_binner_policy *policy = quasar_xclipse_binner_policy_for_model(model);
   return policy && (model == QUASAR_SOC_530 || model == QUASAR_SOC_920) ? policy->cntl_2 : 0;
}

#endif
