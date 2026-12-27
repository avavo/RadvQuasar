/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_VRS_POLICY_H
#define QUASAR_VRS_POLICY_H

#include <stdbool.h>
#include <stdint.h>

#include "quasar_device_contract.h"

/* Configuration values are 0=off, 1=2x1, 2=2x2. This remains opt-in because
 * coarse shading can trade image quality for lower fragment work. */
static inline uint8_t
quasar_xclipse_vrs_rate(enum quasar_soc model, int requested)
{
   if (!quasar_soc_is_supported_xclipse(model))
      return 0;
   return requested == 1 ? 1 : requested == 2 ? 3 : 0;
}

static inline bool
quasar_xclipse_vrs_draw_enabled(enum quasar_soc model, uint8_t rate, bool api_vrs_disabled,
                                bool has_vrs_attachment, bool shader_safe, bool has_depth,
                                bool depth_test, unsigned samples, bool sample_shading)
{
   return quasar_soc_is_supported_xclipse(model) && rate && api_vrs_disabled &&
          !has_vrs_attachment && shader_safe && has_depth && depth_test && samples == 1 &&
          !sample_shading;
}

#endif
