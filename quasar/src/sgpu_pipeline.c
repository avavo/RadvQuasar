#include "sgpu_pipeline.h"
#include "sgpu_pipeline_internal.h"
#include "sgpu_shader.h"
#include "sgpu_program.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

struct sgpu_pipeline {
    struct sgpu_shader_ir ir;
    struct sgpu_xir xir;
    struct sgpu_xir_resource resource;
    bool xir_source;
    uint32_t program[SGPU_ADD_PROGRAM_BYTES / 4];
};
int sgpu_pipeline_create(const uint32_t *spirv, size_t bytes,
                         struct sgpu_pipeline **out)
{
    if (!out) return -EINVAL;
    *out=NULL;
    struct sgpu_shader_ir ir;
    int rc=sgpu_shader_parse_spirv(spirv,bytes,&ir);
    if (rc) return rc;
    struct sgpu_pipeline *p=calloc(1,sizeof(*p));
    if (!p) return -ENOMEM;
    p->ir=ir;
    rc=sgpu_program_emit_add(p->program,sizeof(p->program),ir.add_constant);
    if (rc) { free(p);return rc; }
    *out=p;
    return 0;
}
int sgpu_pipeline_create_xir(const struct sgpu_xir *ir,
                             const struct sgpu_xir_resource *resource,
                             struct sgpu_pipeline **out)
{
    if (!out) return -EINVAL;
    *out=NULL;
    if (!ir || !resource) return -EINVAL;
    struct sgpu_pipeline *p=calloc(1,sizeof(*p));
    if (!p) return -ENOMEM;
    int rc=sgpu_xir_emit(ir,resource,p->program,sizeof(p->program));
    if (rc) { free(p); return rc; }
    p->xir=*ir;
    p->resource=*resource;
    p->xir_source=true;
    p->ir=(struct sgpu_shader_ir){
        .add_constant=ir->add_constant,
        .output_index=ir->store.byte_offset/4,
        .local_size={1,1,1},
        .input_kind=ir->input==SGPU_XIR_SSBO_U32 ? SGPU_SHADER_INPUT_SSBO0 : SGPU_SHADER_INPUT_PUSH,
        .input_index=ir->load.byte_offset/4,
    };
    *out=p;
    return 0;
}
void sgpu_pipeline_destroy(struct sgpu_pipeline *p) { free(p); }
int sgpu_pipeline_get_shader_ir(const struct sgpu_pipeline *p, struct sgpu_shader_ir *out)
{
    if (!p || !out) return -EINVAL;
    *out=p->ir;
    return 0;
}
int sgpu_pipeline_copy_program(const struct sgpu_pipeline *p, uint32_t *out, size_t bytes)
{
    if (!p || !out || bytes<sizeof(p->program)) return -EINVAL;
    memcpy(out,p->program,sizeof(p->program));
    return 0;
}
int sgpu_pipeline_prepare_dispatch(const struct sgpu_pipeline *p,
                                   const struct sgpu_pipeline_dispatch *d,
                                   struct sgpu_submit_request *out)
{
    if (!p || !d || !d->log || !out) return -EINVAL;
    const struct sgpu_xir_resource resource=p->xir_source ? p->resource :
        (struct sgpu_xir_resource){.bytes=65536};
    if (d->set!=resource.set || d->binding!=resource.binding || d->range!=resource.bytes) {
        fprintf(d->log,"pipeline_binding_rejected set=%u binding=%u range=%zu gpu_opened=0 rc=%d\n",
                d->set,d->binding,d->range,-ENOTSUP);
        return -ENOTSUP;
    }
    fprintf(d->log,"pipeline_dispatch constant=%u index=%u program_reused=1\n",
            p->ir.add_constant,p->ir.output_index);
    bool ssbo_xir = p->xir_source && p->xir.input == SGPU_XIR_SSBO_U32;
    struct sgpu_submit_request request={
        .program=p->program,.program_bytes=sizeof(p->program),
        .output_va=d->output_va ? d->output_va:0x300080000ull,
        .program_va=0x100240000ull,
        .descriptor_va=0x100050000ull,.input=d->input,.expected=d->expected,
        .target_index=p->ir.output_index,.submit=true,.skip_dispatch=d->skip_dispatch,
        /* SSBO submit validation uses the resource descriptor in-place;
         * split metadata is only valid for the observed push path. */
        .split_metadata=!ssbo_xir,.clear_original=!ssbo_xir,.log=d->log
    };
    if (ssbo_xir) {
        request.ssbo_read=true;
        request.ssbo_input_index=p->xir.load.byte_offset/4;
        request.ssbo_inplace=p->xir.load.byte_offset==p->xir.store.byte_offset;
        request.output_bytes=p->resource.bytes;
    }
    *out=request;
    return 0;
}
