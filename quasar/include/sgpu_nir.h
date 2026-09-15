#ifndef SGPU_NIR_H
#define SGPU_NIR_H
#include "sgpu_shader.h"
#include <stdio.h>
struct nir_shader;
/* Caller owns returned NIR and must use sgpu_nir_destroy (type singleton ref). */
int sgpu_nir_frontend(const uint32_t *words, size_t bytes,
                     struct nir_shader **out, FILE *dump);
void sgpu_nir_destroy(struct nir_shader *nir);
/* Fail-closed semantic lowering, not an ISA encoder. Output unchanged on error. */
int sgpu_nir_lower(struct nir_shader *nir, struct sgpu_shader_ir *out, FILE *log);
#endif
