#include "sgpu_pipeline.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

/* Host-only constructor test: dispatch is intentionally not linked to DRM. */
static struct sgpu_submit_request captured;
static unsigned submit_calls;
int sgpu_submit_run(const struct sgpu_submit_request *request,
                    struct sgpu_submit_result *result)
{
    captured=*request;
    submit_calls++;
    if (result) result->status=-ENOSYS;
    return -ENOSYS;
}

int main(void)
{
    struct sgpu_shader_ir semantic={
        .add_constant=1,.output_index=16,.local_size={1,1,1},
        .input_kind=SGPU_SHADER_INPUT_SSBO0,.input_index=1024};
    struct sgpu_xir xir;
    if (sgpu_xir_lower(&semantic,&xir)) return 1;
    struct sgpu_xir_resource resource={.set=0,.binding=0,.bytes=65536};
    struct sgpu_pipeline *pipeline=NULL;
    if (sgpu_pipeline_create_xir(&xir,&resource,&pipeline) || !pipeline) return 1;
    uint32_t expected_program[16384];
    if (sgpu_xir_emit(&xir,&resource,expected_program,sizeof(expected_program))) return 1;
    memset(&xir,0xa5,sizeof(xir));
    memset(&resource,0xa5,sizeof(resource));
    FILE *log=tmpfile();
    if (!log) return 1;
    struct sgpu_pipeline_dispatch dispatch={.set=0,.binding=0,.range=65536,
        .input=0x13579bdf,.expected=0x13579be0,.log=log};
    struct sgpu_submit_result result;
    if (sgpu_pipeline_dispatch(pipeline,&dispatch,&result)!=-ENOSYS ||
        !captured.ssbo_read || captured.split_metadata || captured.clear_original ||
        captured.ssbo_input_index!=1024 || captured.output_bytes!=65536 ||
        memcmp(captured.program,expected_program,sizeof(expected_program))) return 1;
    for (unsigned n=0;n<3;n++) {
        dispatch.set=n==0; dispatch.binding=n==1; dispatch.range=n==2 ? 131072:65536;
        if (sgpu_pipeline_dispatch(pipeline,&dispatch,&result)!=-ENOTSUP ||
            result.status!=-ENOTSUP || result.cs.called || submit_calls!=1) return 1;
    }
    fclose(log);
    sgpu_pipeline_destroy(pipeline);

    if (sgpu_xir_lower(&semantic,&xir)) return 1;
    resource=(struct sgpu_xir_resource){.bytes=131072};
    if (!sgpu_pipeline_create_xir(&xir,&resource,&pipeline) || pipeline) return 1;
    resource=(struct sgpu_xir_resource){.set=1,.binding=0,.bytes=65536};
    if (!sgpu_pipeline_create_xir(&xir,&resource,&pipeline) || pipeline) return 1;
    if (sgpu_pipeline_create_xir(NULL,&resource,&pipeline)!=-EINVAL || pipeline ||
        sgpu_pipeline_create_xir(&xir,NULL,&pipeline)!=-EINVAL || pipeline ||
        sgpu_pipeline_create_xir(&xir,&resource,NULL)!=-EINVAL) return 1;
    puts("pipeline_xir=PASS constructor=validated_resource_contract");
    puts("pipeline_xir_ownership=PASS source_overwritten=1 exact_program=1 rejected_before_submit=3");
    return 0;
}
