/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_NIR_RASTER_H
#define QUASAR_NIR_RASTER_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct nir_shader;

bool quasar_nir_prepare_interfaces(struct nir_shader *shader);
bool quasar_nir_expand_passthrough(struct nir_shader *shader);
bool quasar_nir_resolve_viewport_mask(struct nir_shader *shader, bool *multiple);
bool quasar_nir_swizzles_identity(const uint8_t (*table)[4], unsigned count);
bool quasar_nir_apply_viewport_swizzles(struct nir_shader *shader,
                                      const uint8_t (*table)[4], unsigned count,
                                      bool *incomplete);

#ifdef __cplusplus
}
#endif
#endif
