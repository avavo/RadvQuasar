#ifndef SGPU_PIPELINE_H
#define SGPU_PIPELINE_H
#include "sgpu_submit.h"
#include "sgpu_xir.h"
struct sgpu_pipeline;
/* CPU-owned immutable program. GPU resources remain per-submit for now. */
int sgpu_pipeline_create(const uint32_t *spirv, size_t bytes,
                         struct sgpu_pipeline **out);
/* Create the same immutable pipeline object from validated XIR.  The resource
 * contract is copied into the object and checked before any program bytes are
 * produced; callers may release both arguments after this returns. */
int sgpu_pipeline_create_xir(const struct sgpu_xir *ir,
                             const struct sgpu_xir_resource *resource,
                             struct sgpu_pipeline **out);
void sgpu_pipeline_destroy(struct sgpu_pipeline *pipeline);
struct sgpu_pipeline_dispatch {
    uint32_t set, binding;
    size_t range;
    uint32_t input, expected;
    bool skip_dispatch;
    FILE *log;
};
/* Only observed set0/binding0, 64KiB buffer, index16 contract. */
int sgpu_pipeline_dispatch(const struct sgpu_pipeline *pipeline,
                          const struct sgpu_pipeline_dispatch *dispatch,
                          struct sgpu_submit_result *result);
#endif
