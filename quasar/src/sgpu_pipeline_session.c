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

int sgpu_pipeline_session_rebind_program(struct sgpu_submit_session *session,
                                         const struct sgpu_pipeline *pipeline,
                                         const struct sgpu_pipeline_dispatch *dispatch,
                                         struct sgpu_submit_result *result)
{
    if (!result) return -EINVAL;
    *result=(struct sgpu_submit_result){.status=-EINVAL};
    if (!session) return -EINVAL;
    struct sgpu_submit_request request;
    int rc=sgpu_pipeline_prepare_dispatch(pipeline,dispatch,&request);
    if (rc) {result->status=rc;return rc;}
    return sgpu_submit_session_rebind_program(session,&request,result);
}

int sgpu_pipeline_session_rebind_data(struct sgpu_submit_session *session,
                                      const struct sgpu_pipeline *pipeline,
                                      const struct sgpu_pipeline_dispatch *dispatch,
                                      struct sgpu_submit_result *result)
{
    if (!result) return -EINVAL;
    *result=(struct sgpu_submit_result){.status=-EINVAL};
    if (!session) return -EINVAL;
    struct sgpu_submit_request request;
    int rc=sgpu_pipeline_prepare_dispatch(pipeline,dispatch,&request);
    if (rc) {result->status=rc;return rc;}
    return sgpu_submit_session_rebind_data(session,&request,result);
}
