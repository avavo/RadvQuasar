#ifndef SGPU_PIPELINE_INTERNAL_H
#define SGPU_PIPELINE_INTERNAL_H
#include "sgpu_pipeline.h"
/* Private CPU-side validation and request preparation; no DRM calls. */
int sgpu_pipeline_prepare_dispatch(const struct sgpu_pipeline *pipeline,
                                   const struct sgpu_pipeline_dispatch *dispatch,
                                   struct sgpu_submit_request *request);
#endif
