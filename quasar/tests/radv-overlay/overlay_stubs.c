/* Stubs for the Mesa and Quasar entry points the overlay calls, so
 * scripts/check-radv-overlay.sh can link the extracted block without a Mesa
 * build. Nothing here is meant to behave correctly: the script checks types
 * and the launch-configuration gate, not NIR compilation. */
#include <stdint.h>
#include <stdio.h>
#include <stdbool.h>
#include <stddef.h>
struct nir_shader;
struct sgpu_xir_resource { uint32_t set, binding, bytes; };
struct sgpu_shader_usage;
struct nir_shader *nir_shader_clone(void *m, struct nir_shader *s) { (void)m; return s; }
void ralloc_free(void *p) { (void)p; }
bool debug_get_bool_option(const char *n, bool d) { (void)n; return d; }
int sgpu_nir_compile_program_full(struct nir_shader *nir, const struct sgpu_xir_resource *r,
                                  uint32_t *dst, size_t bytes, FILE *log,
                                  struct sgpu_shader_usage *u, uint64_t *d)
{ (void)nir; (void)r; (void)dst; (void)bytes; (void)log; (void)u; (void)d; return -38; }
