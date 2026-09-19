#include "sgpu_pipeline.h"
#include "sgpu_program.h"
#include "sgpu_submit_validate.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

/* Host-only bridge test: the opaque submit session is replaced by a stub.
 * No DRM call is linked or simulated here. */
struct sgpu_submit_session { unsigned marker; };
static struct sgpu_submit_session fake_session={0x51554153};
static struct sgpu_submit_request opened, rebound, data_rebound;
static unsigned open_calls, rebind_calls, data_rebind_calls;

int sgpu_submit_session_open(const struct sgpu_submit_request *request,
                             struct sgpu_submit_session **out,
                             struct sgpu_submit_result *result)
{
    opened=*request;
    open_calls++;
    *out=&fake_session;
    *result=(struct sgpu_submit_result){.status=0,.prepared=true};
    return 0;
}

int sgpu_submit_session_rebind_program(struct sgpu_submit_session *session,
                                       const struct sgpu_submit_request *request,
                                       struct sgpu_submit_result *result)
{
    if (session!=&fake_session) return -EINVAL;
    rebound=*request;
    rebind_calls++;
    *result=(struct sgpu_submit_result){.status=0,.prepared=true,.program_rebound=true};
    return 0;
}

int sgpu_submit_session_rebind_data(struct sgpu_submit_session *session,
                                    const struct sgpu_submit_request *request,
                                    struct sgpu_submit_result *result)
{
    if (session!=&fake_session) return -EINVAL;
    data_rebound=*request;
    data_rebind_calls++;
    *result=(struct sgpu_submit_result){.status=0,.prepared=true,
        .data_rebound=true,.descriptor_rebound=true,.bo_list_rebound=true};
    return 0;
}

static int make_pipeline(uint32_t constant, uint32_t input_index,
                         struct sgpu_pipeline **out)
{
    struct sgpu_shader_ir semantic={.add_constant=constant,.output_index=16,
        .local_size={1,1,1},.input_kind=SGPU_SHADER_INPUT_SSBO0,
        .input_index=input_index};
    struct sgpu_xir ir;
    struct sgpu_xir_resource resource={.set=0,.binding=0,.bytes=65536};
    int rc=sgpu_xir_lower(&semantic,&ir);
    return rc ? rc:sgpu_pipeline_create_xir(&ir,&resource,out);
}

int main(void)
{
    FILE *log=tmpfile();
    if (!log) return 1;
    struct sgpu_pipeline *add1=NULL,*add2=NULL;
    if (make_pipeline(1,0,&add1) || make_pipeline(2,0,&add2)) return 1;
    struct sgpu_pipeline_dispatch dispatch={.set=0,.binding=0,.range=65536,
        .input=0x13579bdf,.expected=0x13579be0,.log=log};
    struct sgpu_submit_session *session=NULL;
    struct sgpu_submit_result result;
    if (sgpu_pipeline_session_open(add1,&dispatch,&session,&result) ||
        session!=&fake_session || open_calls!=1 || !opened.ssbo_read ||
        opened.ssbo_input_index || opened.output_bytes!=65536) return 1;
    uint32_t expected[SGPU_ADD_PROGRAM_BYTES/4];
    if (sgpu_program_emit_ssbo_add(expected,sizeof(expected),1) ||
        memcmp(opened.program,expected,sizeof(expected))) return 1;

    dispatch.expected=0x13579be1;
    if (sgpu_pipeline_session_rebind_program(session,add2,&dispatch,&result) ||
        rebind_calls!=1 || !result.program_rebound || !rebound.ssbo_read ||
        rebound.ssbo_input_index || rebound.output_bytes!=65536 ||
        rebound.input!=opened.input || rebound.log!=opened.log) return 1;
    if (sgpu_program_emit_ssbo_add(expected,sizeof(expected),2) ||
        memcmp(rebound.program,expected,sizeof(expected))) return 1;
    if (sgpu_submit_validate_rebind(&opened,&rebound,1,7,false,false)) return 1;
    unsigned validation_rejects=0;
    if (sgpu_submit_validate_rebind(&opened,&rebound,0,7,false,false)!=-EPERM) return 1;
    validation_rejects++;
    if (sgpu_submit_validate_rebind(&opened,&rebound,1,0,false,false)!=-EPERM) return 1;
    validation_rejects++;
    if (sgpu_submit_validate_rebind(&opened,&rebound,1,7,true,false)!=-EPERM) return 1;
    validation_rejects++;
    if (sgpu_submit_validate_rebind(&opened,&rebound,1,7,false,true)!=-EPERM) return 1;
    validation_rejects++;
    struct sgpu_submit_request incompatible=rebound;
    incompatible.input++;
    if (sgpu_submit_validate_rebind(&opened,&incompatible,1,7,false,false)!=-ENOTSUP) return 1;
    validation_rejects++;
    incompatible=rebound;incompatible.output_bytes=131072;
    if (sgpu_submit_validate_rebind(&opened,&incompatible,1,7,false,false)!=-ENOTSUP) return 1;
    validation_rejects++;

    /* A data rebind intentionally changes the resource VA and seed while the
     * exact pipeline program and descriptor contract stay fixed. */
    dispatch.input=0x2468ace0;
    dispatch.expected=0x2468ace2;
    dispatch.output_va=0x300180000ull;
    if (sgpu_pipeline_session_rebind_data(session,add2,&dispatch,&result) ||
        data_rebind_calls!=1 || !result.data_rebound ||
        !result.descriptor_rebound || !result.bo_list_rebound ||
        data_rebound.output_va!=dispatch.output_va ||
        data_rebound.input!=dispatch.input || data_rebound.program_va!=opened.program_va ||
        data_rebound.descriptor_va!=opened.descriptor_va ||
        data_rebound.log!=opened.log) return 1;
    if (memcmp(data_rebound.program,rebound.program,SGPU_ADD_PROGRAM_BYTES)) return 1;
    if (sgpu_submit_validate_data_rebind(&rebound,&data_rebound,1,7,false,false)) return 1;
    unsigned data_validation_rejects=0;
    if (sgpu_submit_validate_data_rebind(&rebound,&data_rebound,0,7,false,false)!=-EPERM) return 1;
    data_validation_rejects++;
    if (sgpu_submit_validate_data_rebind(&rebound,&data_rebound,1,0,false,false)!=-EPERM) return 1;
    data_validation_rejects++;
    if (sgpu_submit_validate_data_rebind(&rebound,&data_rebound,1,7,true,false)!=-EPERM) return 1;
    data_validation_rejects++;
    if (sgpu_submit_validate_data_rebind(&rebound,&data_rebound,1,7,false,true)!=-EPERM) return 1;
    data_validation_rejects++;
    incompatible=data_rebound;incompatible.output_va=rebound.output_va;
    if (sgpu_submit_validate_data_rebind(&rebound,&incompatible,1,7,false,false)!=-ENOTSUP) return 1;
    data_validation_rejects++;
    incompatible=data_rebound;incompatible.program_va++;
    if (sgpu_submit_validate_data_rebind(&rebound,&incompatible,1,7,false,false)!=-ENOTSUP) return 1;
    data_validation_rejects++;
    incompatible=data_rebound;incompatible.output_va=0x500180000ull;
    if (sgpu_submit_validate_data_rebind(&rebound,&incompatible,1,7,false,false)!=-ENOTSUP) return 1;
    data_validation_rejects++;
    incompatible=data_rebound;incompatible.input=rebound.input;
    if (sgpu_submit_validate_data_rebind(&rebound,&incompatible,1,7,false,false)!=-ENOTSUP) return 1;
    data_validation_rejects++;
    uint32_t corrupt[SGPU_ADD_PROGRAM_BYTES/4],saved[SGPU_ADD_PROGRAM_BYTES/4];
    memcpy(corrupt,rebound.program,sizeof(corrupt));
    corrupt[0]^=1;memcpy(saved,corrupt,sizeof(saved));
    incompatible=rebound;incompatible.program=corrupt;
    if (sgpu_submit_validate_rebind(&opened,&incompatible,1,7,false,false)!=-EINVAL ||
        memcmp(corrupt,saved,sizeof(corrupt))) return 1;
    validation_rejects++;

    for (unsigned n=0;n<3;n++) {
        dispatch.set=n==0 ? 1:0;
        dispatch.binding=n==1 ? 1:0;
        dispatch.range=n==2 ? 131072:65536;
        if (sgpu_pipeline_session_rebind_program(session,add2,&dispatch,&result)!=-ENOTSUP ||
            result.status!=-ENOTSUP || rebind_calls!=1) return 1;
    }
    if (sgpu_pipeline_session_rebind_program(NULL,add2,&dispatch,&result)!=-EINVAL ||
        sgpu_pipeline_session_rebind_program(session,add2,&dispatch,NULL)!=-EINVAL ||
        sgpu_pipeline_session_rebind_data(NULL,add2,&dispatch,&result)!=-EINVAL ||
        sgpu_pipeline_session_rebind_data(session,add2,&dispatch,NULL)!=-EINVAL)
        return 1;
    sgpu_pipeline_destroy(add1);
    sgpu_pipeline_destroy(add2);
    fclose(log);
    puts("pipeline_session_rebind=PASS open=1 program_rebind=1 data_rebind=1 rejected_before_submit=5");
    printf("pipeline_session_rebind_program=PASS ssbo0_add1_to_add2=exact validation_rejects=%u gpu_tested=0\n",
        validation_rejects);
    printf("pipeline_session_rebind_data=PASS output_va_switch=1 validation_rejects=%u gpu_tested=0\n",
        data_validation_rejects);
    return 0;
}
