#ifndef SGPU_PIPELINE_H
#define SGPU_PIPELINE_H
#include "sgpu_submit.h"
#include "sgpu_xir.h"
struct sgpu_pipeline;
struct nir_shader;
/* CPU-owned immutable program; supports one-shot dispatch or explicit sessions. */
int sgpu_pipeline_create(const uint32_t *spirv, size_t bytes,
                         struct sgpu_pipeline **out);
/* Create the same immutable pipeline object from validated XIR.  The resource
 * contract is copied into the object and checked before any program bytes are
 * produced; callers may release both arguments after this returns. */
int sgpu_pipeline_create_xir(const struct sgpu_xir *ir,
                             const struct sgpu_xir_resource *resource,
                             struct sgpu_pipeline **out);
/* Mesa-enabled builds only. CPU-only constructor; owns/destroys temporary NIR.
 * Input is borrowed for this call. On failure *out is NULL; dump is optional.
 * Accepts the existing validated SPIR-V subset, not arbitrary untrusted modules. */
int sgpu_pipeline_create_nir(const uint32_t *spirv, size_t bytes,
                             const struct sgpu_xir_resource *resource,
                             struct sgpu_pipeline **out, FILE *dump);
/* Mesa/RADV integration seam. The caller owns NIR and may keep using or
 * destroy it after this call; Quasar copies only the validated semantic/XIR
 * result into the pipeline. This deliberately accepts the same fail-closed
 * resource and instruction subset as sgpu_pipeline_create_nir(). */
int sgpu_pipeline_create_nir_shader(struct nir_shader *nir,
                                    const struct sgpu_xir_resource *resource,
                                    struct sgpu_pipeline **out, FILE *dump);
/* Copy diagnostics/export data without exposing mutable pipeline storage. */
int sgpu_pipeline_get_shader_ir(const struct sgpu_pipeline *pipeline,
                                struct sgpu_shader_ir *out);
int sgpu_pipeline_copy_program(const struct sgpu_pipeline *pipeline,
                               uint32_t *out, size_t bytes);
void sgpu_pipeline_destroy(struct sgpu_pipeline *pipeline);
struct sgpu_pipeline_dispatch {
    uint32_t set, binding;
    size_t range;
    uint32_t input, expected;
    bool skip_dispatch;
    /* Zero selects the verified default. Nonzero VAs are accepted only by
     * the submit layer's explicit hardware-verified allowlist. */
    uint64_t output_va;
    FILE *log;
};
/* Only observed set0/binding0, 64KiB buffer, index16 contract. */
int sgpu_pipeline_dispatch(const struct sgpu_pipeline *pipeline,
                          const struct sgpu_pipeline_dispatch *dispatch,
                          struct sgpu_submit_result *result);
/* Validate binding and upload once; no CS. Session owns the copied GPU program
 * and may outlive pipeline. Initial input seeds the SSBO once. Subsequent calls
 * use sgpu_submit_session_step/close; the log must outlive the session. */
int sgpu_pipeline_session_open(const struct sgpu_pipeline *pipeline,
                               const struct sgpu_pipeline_dispatch *initial,
                               struct sgpu_submit_session **out,
                               struct sgpu_submit_result *result);
/* Rebind an exactly compatible program into a live session. Currently this is
 * limited by the submit layer to 64KiB SSBO[0] + {1,2}, after a completed
 * dispatch. The pipeline and dispatch are borrowed only during this call. */
int sgpu_pipeline_session_rebind_program(struct sgpu_submit_session *session,
                                         const struct sgpu_pipeline *pipeline,
                                         const struct sgpu_pipeline_dispatch *dispatch,
                                         struct sgpu_submit_result *result);
/* Rebind only the data resource. The pipeline must be identical to the live
 * program; the dispatch supplies a different allowed output_va and new seed. */
int sgpu_pipeline_session_rebind_data(struct sgpu_submit_session *session,
                                      const struct sgpu_pipeline *pipeline,
                                      const struct sgpu_pipeline_dispatch *dispatch,
                                      struct sgpu_submit_result *result);
#endif
