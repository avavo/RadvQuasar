#ifndef SGPU_NIR_H
#define SGPU_NIR_H
#include "sgpu_shader.h"
#include <stdio.h>
struct nir_shader;
struct sgpu_xir_resource;
/* Caller owns returned NIR and must use sgpu_nir_destroy (type singleton ref). */
int sgpu_nir_frontend(const uint32_t *words, size_t bytes,
                     struct nir_shader **out, FILE *dump);
void sgpu_nir_destroy(struct nir_shader *nir);
/* Fail-closed semantic lowering, not an ISA encoder. Output unchanged on error.
 * Recognises the deref form that Quasar's own spirv_to_nir frontend produces. */
int sgpu_nir_lower(struct nir_shader *nir, struct sgpu_shader_ir *out, FILE *log);

/* The same job for the form RADV hands over: post nir_lower_explicit_io, so
 * vulkan_resource_index/load_ssbo/store_ssbo with byte offsets instead of
 * derefs. Emits straight into the compositional XIR and its resource table,
 * which is the model already proven on the SM-S926B; it does not go through
 * the single-resource struct sgpu_xir. Fail-closed, output unchanged on error.
 * resource_bytes is the size recorded for every binding in the table. */
struct sgpu_xirp_program;
struct sgpu_xirp_bindings;
int sgpu_nir_lower_explicit(struct nir_shader *nir, struct sgpu_xirp_program *out_prog,
                            struct sgpu_xirp_bindings *out_bindings,
                            uint32_t resource_bytes, FILE *log);
/* RADV-facing compiler seam. NIR remains caller-owned. The destination is
 * updated only after the complete fail-closed lowering and emission succeeds.
 * This produces a Quasar program; it does not create or submit a RADV shader. */
int sgpu_nir_compile_program(struct nir_shader *nir,
                             const struct sgpu_xir_resource *resource,
                             uint32_t *destination, size_t bytes, FILE *log);

/* Same, and additionally reports what the emitted program requires and a
 * digest of the lowered program plus its resource table.  Those two outputs
 * are what the caller needs to derive the launch configuration and to build a
 * cache key that cannot confuse two different shaders; see sgpu_config.h.
 * Both out pointers may be NULL.  The digest is 0 when the legacy deref path
 * produced the program, because that path has no compositional form to hash --
 * a caller using the digest in a cache key must treat 0 as "do not cache". */
struct sgpu_shader_usage;
int sgpu_nir_compile_program_full(struct nir_shader *nir,
                                  const struct sgpu_xir_resource *resource,
                                  uint32_t *destination, size_t bytes, FILE *log,
                                  struct sgpu_shader_usage *usage,
                                  uint64_t *program_digest);
#endif
