#include "sgpu_pipeline.h"
#include "sgpu_program.h"
#include "sgpu_nir.h"
#include <errno.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>

static int load_pipeline(const char *path, struct sgpu_pipeline **out)
{
    *out=NULL;
    uint32_t words[16384],program[16384],reference[16384];
    FILE *file=fopen(path,"rb");
    if (!file) {printf("spirv_open_errno=%d path=%s\n",errno,path);return -errno;}
    size_t bytes=fread(words,1,sizeof(words),file);
    bool bad=ferror(file) || fgetc(file)!=EOF;
    if (fclose(file) || bad) return -EIO;
    struct sgpu_xir_resource resource={.bytes=65536};
    /* RADV owns canonical NIR at this boundary. Exercise that ownership model
     * directly instead of asking the pipeline constructor to parse SPIR-V. */
    struct nir_shader *nir=NULL;
    int rc=sgpu_nir_frontend(words,bytes,&nir,stdout);
    uint32_t bridged[16384];
    int bridge_rc=rc ? rc : sgpu_nir_compile_program(nir,&resource,bridged,
                                                      sizeof(bridged),stdout);
    if (!rc) rc=bridge_rc;
    if (!rc) rc=sgpu_pipeline_create_nir_shader(nir,&resource,out,stdout);
    sgpu_nir_destroy(nir);
    printf("radv_nir_seam rc=%d nir_owned_and_destroyed_by_caller=1 gpu_opened=0\n",rc);
    if (rc) return rc;
    struct sgpu_shader_ir info;
    if (sgpu_pipeline_get_shader_ir(*out,&info) ||
        info.input_kind!=SGPU_SHADER_INPUT_SSBO0 || info.input_index!=0 ||
        info.output_index!=16 || info.add_constant!=1 ||
        sgpu_pipeline_copy_program(*out,program,sizeof(program)) ||
        memcmp(program,bridged,sizeof(program)) ||
        sgpu_program_emit_ssbo_add(reference,sizeof(reference),1) ||
        memcmp(program,reference,sizeof(program))) {
        sgpu_pipeline_destroy(*out);*out=NULL;return -EINVAL;
    }
    puts("radv_nir_program_bridge rc=0 bytes_equal_pipeline=1 bytes=65536 gpu_opened=0");
    puts("nir_resource_rebind_program constant=1 exact_emitter=1 native_capture_files_opened=0");
    return 0;
}

static bool same_resources(const struct sgpu_submit_result *result,
                           uint32_t context, uint32_t list,
                           const uint32_t handles[4])
{
    return result->context==context && result->bo_list==list &&
        !memcmp(result->handles,handles,sizeof(result->handles));
}

static bool switched_data_only(const struct sgpu_submit_result *result,
                               uint32_t context, uint32_t old_list,
                               const uint32_t old_handles[4])
{
    return result->context==context && result->bo_list &&
        result->bo_list!=old_list && result->handles[0]==old_handles[0] &&
        result->handles[1] && result->handles[1]!=old_handles[1] &&
        result->handles[2]==old_handles[2] && result->handles[3]==old_handles[3];
}

int main(int argc, char **argv)
{
    setvbuf(stdout,NULL,_IONBF,0);
    if (argc!=4) return 2;
    errno=0;char *end=NULL;
    unsigned long first_parsed=strtoul(argv[2],&end,0);
    if (errno || !end || *end || first_parsed>UINT32_MAX) return 2;
    errno=0;end=NULL;
    unsigned long second_parsed=strtoul(argv[3],&end,0);
    if (errno || !end || *end || second_parsed>UINT32_MAX) return 2;
    uint32_t first_seed=(uint32_t)first_parsed,second_seed=(uint32_t)second_parsed;
    struct sgpu_pipeline *pipeline=NULL;
    int rc=load_pipeline(argv[1],&pipeline);
    if (rc) return 1;
#ifndef __ANDROID__
    sgpu_pipeline_destroy(pipeline);
    puts("nir_resource_rebind_host=PASS exact_program=1 gpu_tested=0");
    return 0;
#else
    struct sgpu_pipeline_dispatch dispatch={.range=65536,.input=first_seed,
        .expected=first_seed+1,.log=stdout};
    struct sgpu_submit_session *session=NULL;
    struct sgpu_submit_result result;
    rc=sgpu_pipeline_session_open(pipeline,&dispatch,&session,&result);
    printf("nir_resource_rebind_open rc=%d\n",rc);
    if (rc) goto done;
    uint32_t context=result.context,old_list=result.bo_list,old_handles[4];
    memcpy(old_handles,result.handles,sizeof(old_handles));

    dispatch.input=second_seed;
    dispatch.expected=second_seed+1;
    dispatch.output_va=0x300180000ull;
    int rejected=sgpu_pipeline_session_rebind_data(session,pipeline,&dispatch,&result);
    bool pre_fence=rejected==-EPERM && result.status==-EPERM &&
        !result.cs.called && !result.wait.called && !result.data_rebound &&
        same_resources(&result,context,old_list,old_handles);
    printf("nir_resource_rebind_before_fence rc=%d pass=%u same_resources=%u\n",
        rejected,pre_fence,same_resources(&result,context,old_list,old_handles));
    if (!pre_fence) {rc=-EIO;goto close;}

    rc=sgpu_submit_session_step(session,first_seed,first_seed+1,false,&result);
    uint64_t seqno=result.seqno;
    bool first=!rc && result.fence_completed && result.memory_effect_verified &&
        result.readback_valid && result.readback==first_seed+1 &&
        same_resources(&result,context,old_list,old_handles);
    printf("nir_resource_rebind_before rc=%d pass=%u readback=%08x seqno=%" PRIu64 "\n",
        rc,first,result.readback,seqno);
    if (!first) {rc=-EIO;goto close;}

    rc=sgpu_pipeline_session_rebind_data(session,pipeline,&dispatch,&result);
    bool rebound=!rc && result.prepared && result.data_rebound &&
        result.descriptor_rebound && result.bo_list_rebound &&
        !result.program_rebound && !result.cs.called && !result.wait.called &&
        result.seqno==seqno && switched_data_only(&result,context,old_list,old_handles);
    printf("nir_resource_rebind_upload rc=%d pass=%u data_handle=%u old_data_handle=%u"
           " bo_list=%u old_bo_list=%u seqno=%" PRIu64 "\n",rc,rebound,
        result.handles[1],old_handles[1],result.bo_list,old_list,result.seqno);
    if (!rebound) {rc=-EIO;goto close;}
    uint32_t new_list=result.bo_list,new_handles[4];
    memcpy(new_handles,result.handles,sizeof(new_handles));
    sgpu_pipeline_destroy(pipeline);pipeline=NULL;

    rc=sgpu_submit_session_step(session,second_seed,second_seed+1,false,&result);
    bool second=!rc && result.fence_completed && result.memory_effect_verified &&
        result.readback_valid && result.readback==second_seed+1 && result.seqno>seqno &&
        same_resources(&result,context,new_list,new_handles);
    printf("nir_resource_rebind_after rc=%d pass=%u readback=%08x seqno=%" PRIu64 "\n",
        rc,second,result.readback,result.seqno);
    if (!second) {rc=-EIO;goto close;}
    seqno=result.seqno;
    rc=sgpu_submit_session_step(session,second_seed,second_seed+1,true,&result);
    bool control=!rc && result.fence_completed && !result.memory_effect_verified &&
        result.readback_valid && result.readback==second_seed+1 &&
        !result.changed_words && !result.bad_guards && result.seqno>seqno &&
        same_resources(&result,context,new_list,new_handles);
    printf("nir_resource_rebind_control rc=%d pass=%u readback=%08x seqno=%" PRIu64 "\n",
        rc,control,result.readback,result.seqno);
    if (!control) rc=-EIO;
close:
    if (rc && !result.status) result.status=rc;
    {
        int closed=sgpu_submit_session_close(session,&result);
        printf("nir_resource_rebind_close rc=%d closed=%u deferred=%u\n",
            closed,result.fd_closed,result.retirement_deferred);
        if (rc || closed || !result.fd_closed) rc=-EIO;
    }
done:
    sgpu_pipeline_destroy(pipeline);
    if (rc) return 1;
    puts("nir_resource_rebind_gpu=PASS");
    return 0;
#endif
}
