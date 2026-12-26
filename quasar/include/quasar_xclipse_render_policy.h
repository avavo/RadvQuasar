/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_XCLIPSE_RENDER_POLICY_H
#define QUASAR_XCLIPSE_RENDER_POLICY_H

#include "quasar_device_contract.h"

/* Keep a CU available to pixel waves when vertex waves occupy an Xclipse SA. */
static inline uint32_t
quasar_xclipse_vertex_mask(enum quasar_soc model, unsigned usable_cus, uint32_t mask)
{
   return quasar_soc_is_supported_xclipse(model) && usable_cus > 2 ? mask & ~(1u << 1) : mask;
}

/* Shader-readable depth needs the flush bit on the supported Xclipse models. */
static inline bool
quasar_xclipse_depth_flush(enum quasar_soc model, bool has_depth, bool shader_readable)
{
   return quasar_soc_is_supported_xclipse(model) && has_depth && shader_readable;
}

#endif
