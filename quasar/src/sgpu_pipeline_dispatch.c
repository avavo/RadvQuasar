#include "sgpu_pipeline_internal.h"
#include <errno.h>

int sgpu_pipeline_dispatch(const struct sgpu_pipeline *pipeline,
                          const struct sgpu_pipeline_dispatch *dispatch,
                          struct sgpu_submit_result *result)
{
    if (!result) return -EINVAL;
    *result=(struct sgpu_submit_result){.status=-EINVAL};
    struct sgpu_submit_request request;
    int rc=sgpu_pipeline_prepare_dispatch(pipeline,dispatch,&request);
    if (rc) { result->status=rc; return rc; }
    return sgpu_submit_run(&request,result);
}
