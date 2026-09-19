#include "sgpu_pipeline.h"
#include "sgpu_program.h"
#include <errno.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>

static int load_pipeline(const char *path, uint32_t constant,
                         struct sgpu_pipeline **out)
{
    *out=NULL;
    uint32_t words[16384],program[16384],reference[16384];
    FILE *file=fopen(path,"rb");
    if (!file) {printf("spirv_open_errno=%d path=%s\n",errno,path);return -errno;}
    size_t bytes=fread(words,1,sizeof(words),file);
    bool bad=ferror(file) || fgetc(file)!=EOF;
    if (fclose(file) || bad) return -EIO;
    struct sgpu_xir_resource resource={.bytes=65536};
    int rc=sgpu_pipeline_create_nir(words,bytes,&resource,out,stdout);
    if (rc) return rc;
    struct sgpu_shader_ir info;
    if (sgpu_pipeline_get_shader_ir(*out,&info) ||
        info.input_kind!=SGPU_SHADER_INPUT_SSBO0 || info.input_index!=0 ||
        info.output_index!=16 || info.add_constant!=constant ||
        sgpu_pipeline_copy_program(*out,program,sizeof(program)) ||
        sgpu_program_emit_ssbo_add(reference,sizeof(reference),constant) ||
        memcmp(program,reference,sizeof(program))) {
        sgpu_pipeline_destroy(*out);*out=NULL;return -EINVAL;
    }
    printf("nir_rebind_program constant=%u exact_emitter=1 native_capture_files_opened=0\n",
        constant);
    return 0;
}

static bool same_resources(const struct sgpu_submit_result *result,
                           uint32_t context, uint32_t list,
                           const uint32_t handles[4])
{
    return result->context==context && result->bo_list==list &&
        !memcmp(result->handles,handles,sizeof(result->handles));
}

int main(int argc, char **argv)
{
    setvbuf(stdout,NULL,_IONBF,0);
    if (argc!=4) return 2;
    errno=0;char *end=NULL;
    unsigned long parsed=strtoul(argv[3],&end,0);
    if (errno || !end || *end || parsed>UINT32_MAX) return 2;
    uint32_t seed=(uint32_t)parsed;
    struct sgpu_pipeline *add1=NULL,*add2=NULL;
    int rc=load_pipeline(argv[1],1,&add1);
    if (!rc) rc=load_pipeline(argv[2],2,&add2);
    if (rc) {sgpu_pipeline_destroy(add1);sgpu_pipeline_destroy(add2);return 1;}
#ifndef __ANDROID__
    sgpu_pipeline_destroy(add1);sgpu_pipeline_destroy(add2);
    puts("nir_session_rebind_host=PASS exact_programs=2 gpu_tested=0");
    return 0;
#else
    struct sgpu_pipeline_dispatch dispatch={.range=65536,.input=seed,
        .expected=seed+1,.log=stdout};
    struct sgpu_submit_session *session=NULL;
    struct sgpu_submit_result result;
    rc=sgpu_pipeline_session_open(add1,&dispatch,&session,&result);
    printf("nir_rebind_open rc=%d\n",rc);
    if (rc) goto done;
    uint32_t context=result.context,list=result.bo_list,handles[4];
    memcpy(handles,result.handles,sizeof(handles));

    dispatch.expected=seed+2;
    int rejected=sgpu_pipeline_session_rebind_program(session,add2,&dispatch,&result);
    bool pre_fence=rejected==-EPERM && result.status==-EPERM &&
        !result.cs.called && !result.wait.called && !result.program_rebound &&
        same_resources(&result,context,list,handles);
    printf("nir_rebind_before_fence rc=%d pass=%u same_resources=%u\n",
        rejected,pre_fence,same_resources(&result,context,list,handles));
    if (!pre_fence) {rc=-EIO;goto close;}
    sgpu_pipeline_destroy(add1);add1=NULL;

    rc=sgpu_submit_session_step(session,seed,seed+1,false,&result);
    uint64_t seqno=result.seqno;
    bool first=!rc && result.fence_completed && result.memory_effect_verified &&
        result.readback_valid && result.readback==seed+1 &&
        same_resources(&result,context,list,handles);
    printf("nir_rebind_before rc=%d pass=%u readback=%08x seqno=%" PRIu64 "\n",
        rc,first,result.readback,seqno);
    if (!first) {rc=-EIO;goto close;}

    rc=sgpu_pipeline_session_rebind_program(session,add2,&dispatch,&result);
    bool rebound=!rc && result.program_rebound && result.prepared &&
        !result.cs.called && !result.wait.called && result.seqno==seqno &&
        same_resources(&result,context,list,handles);
    printf("nir_rebind_upload rc=%d pass=%u same_resources=%u seqno=%" PRIu64 "\n",
        rc,rebound,same_resources(&result,context,list,handles),result.seqno);
    sgpu_pipeline_destroy(add2);add2=NULL;
    if (!rebound) {rc=-EIO;goto close;}

    rc=sgpu_submit_session_step(session,seed,seed+2,false,&result);
    bool second=!rc && result.fence_completed && result.memory_effect_verified &&
        result.readback_valid && result.readback==seed+2 && result.seqno>seqno &&
        same_resources(&result,context,list,handles);
    printf("nir_rebind_after rc=%d pass=%u readback=%08x seqno=%" PRIu64 "\n",
        rc,second,result.readback,result.seqno);
    if (!second) {rc=-EIO;goto close;}
    seqno=result.seqno;
    rc=sgpu_submit_session_step(session,seed,seed+2,true,&result);
    bool control=!rc && result.fence_completed && !result.memory_effect_verified &&
        result.readback_valid && result.readback==seed+2 && !result.changed_words &&
        !result.bad_guards && result.seqno>seqno &&
        same_resources(&result,context,list,handles);
    printf("nir_rebind_control rc=%d pass=%u readback=%08x seqno=%" PRIu64 "\n",
        rc,control,result.readback,result.seqno);
    if (!control) rc=-EIO;
close:
    if (rc && !result.status) result.status=rc;
    {
        int closed=sgpu_submit_session_close(session,&result);
        printf("nir_rebind_close rc=%d closed=%u deferred=%u\n",
            closed,result.fd_closed,result.retirement_deferred);
        if (rc || closed || !result.fd_closed) rc=-EIO;
    }
done:
    sgpu_pipeline_destroy(add1);sgpu_pipeline_destroy(add2);
    if (rc) return 1;
    puts("nir_session_rebind_gpu=PASS");
    return 0;
#endif
}
