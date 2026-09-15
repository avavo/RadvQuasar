#include "sgpu_pipeline.h"
#include <errno.h>
#include <stdio.h>

/* Host-only constructor test: dispatch is intentionally not linked to DRM. */
static struct sgpu_submit_request captured;
int sgpu_submit_run(const struct sgpu_submit_request *request,
                    struct sgpu_submit_result *result)
{
    captured=*request;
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
    FILE *log=tmpfile();
    if (!log) return 1;
    struct sgpu_pipeline_dispatch dispatch={.set=0,.binding=0,.range=65536,
        .input=0x13579bdf,.expected=0x13579be0,.log=log};
    struct sgpu_submit_result result;
    if (sgpu_pipeline_dispatch(pipeline,&dispatch,&result)!=-ENOSYS ||
        !captured.ssbo_read || captured.split_metadata || captured.clear_original ||
        captured.ssbo_input_index!=1024 || captured.output_bytes!=65536) return 1;
    fclose(log);
    sgpu_pipeline_destroy(pipeline);

    resource.bytes=131072;
    if (!sgpu_pipeline_create_xir(&xir,&resource,&pipeline) || pipeline) return 1;
    resource=(struct sgpu_xir_resource){.set=1,.binding=0,.bytes=65536};
    if (!sgpu_pipeline_create_xir(&xir,&resource,&pipeline) || pipeline) return 1;
    puts("pipeline_xir=PASS constructor=validated_resource_contract");
    return 0;
}
