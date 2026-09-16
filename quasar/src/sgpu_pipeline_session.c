#include "sgpu_pipeline_internal.h"
#include <errno.h>

int sgpu_pipeline_session_open(const struct sgpu_pipeline *pipeline,
                               const struct sgpu_pipeline_dispatch *initial,
                               struct sgpu_submit_session **out,
                               struct sgpu_submit_result *result)
{
    if (!out) return -EINVAL;
    *out=NULL;
    if (!result) return -EINVAL;
    *result=(struct sgpu_submit_result){.status=-EINVAL};
    struct sgpu_submit_request request;
    int rc=sgpu_pipeline_prepare_dispatch(pipeline,initial,&request);
    if (rc) {result->status=rc;return rc;}
    return sgpu_submit_session_open(&request,out,result);
}
