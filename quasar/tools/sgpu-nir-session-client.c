#include "sgpu_pipeline.h"
#include "sgpu_program.h"
#include <errno.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>

static int exercise(struct sgpu_pipeline *pipeline, uint32_t seed)
{
#ifdef __ANDROID__
    struct sgpu_submit_session *session=NULL;
    struct sgpu_submit_result result;
    for (unsigned n=0;n<3;n++) {
        struct sgpu_pipeline_dispatch bad={.set=n==0,.binding=n==1,
            .range=n==2 ? 131072:65536,.input=seed,.expected=seed+1,.log=stdout};
        int rc=sgpu_pipeline_session_open(pipeline,&bad,&session,&result);
        bool pass=rc==-ENOTSUP && !session && !result.cs.called && !result.context;
        printf("nir_session_binding_reject case=%u rc=%d pass=%u\n",n,rc,pass);
        if (!pass) {
            if (session) sgpu_submit_session_close(session,&result);
            sgpu_pipeline_destroy(pipeline); return 1;
        }
    }
    struct sgpu_pipeline_dispatch initial={.range=65536,.input=seed,.expected=seed+1,.log=stdout};
    int rc=sgpu_pipeline_session_open(pipeline,&initial,&session,&result);
    /* GPU session must no longer depend on the CPU pipeline. */
    sgpu_pipeline_destroy(pipeline);
    printf("nir_session_open rc=%d pipeline_destroyed_before_cs=1\n",rc);
    if (rc) return 1;
    uint32_t context=result.context,list=result.bo_list,handles[4];
    memcpy(handles,result.handles,sizeof(handles));
    uint64_t seqno=0;
    for (unsigned n=0;n<3;n++) {
        bool control=n==2;
        uint32_t expected=seed+(control ? 2u:n+1u);
        rc=sgpu_submit_session_step(session,seed,expected,control,&result);
        bool same=result.context==context && result.bo_list==list && !memcmp(handles,result.handles,sizeof(handles));
        bool pass=!rc && result.cs.called && !result.cs.raw && !result.cs.error &&
            result.wait.called && !result.wait.raw && !result.wait.error && !result.wait_status &&
            result.fence_completed && result.readback_valid && result.readback==expected &&
            result.changed_words==(control ? 0u:1u) && !result.bad_guards &&
            result.memory_effect_verified==!control && !result.fd_closed && same &&
            result.seqno>seqno && result.before.state_valid && result.before.state2_valid &&
            result.before.faults_valid && result.after.state_valid && result.after.state2_valid &&
            result.after.faults_valid && !result.after.hangs && !result.after.reset &&
            !result.after.flags && !result.after.state2_flags && !result.after.fault_count;
        printf("nir_session_result step=%u rc=%d pass=%u readback=%08x seqno=%" PRIu64 " same_resources=%u control=%u cpu_feedback=0\n",
            n,rc,pass,result.readback,result.seqno,same,control);
        if (!pass) {if (!result.status) result.status=-EIO; rc=-EIO;break;}
        seqno=result.seqno;
    }
    int closed=sgpu_submit_session_close(session,&result);
    printf("nir_session_close rc=%d closed=%u deferred=%u\n",closed,result.fd_closed,result.retirement_deferred);
    if (rc || closed || !result.fd_closed) return 1;
    puts("persistent_gpu=PASS");
    return 0;
#else
    (void)seed;
    sgpu_pipeline_destroy(pipeline);
    puts("nir_session_host=PASS GPU_execution_tested=0");
    return 0;
#endif
}

int main(int argc, char **argv)
{
    setvbuf(stdout,NULL,_IONBF,0);
    if (argc!=3) return 2;
    errno=0; char *end=NULL;
    unsigned long value=strtoul(argv[2],&end,0);
    if (errno || !end || *end || value>UINT32_MAX) return 2;
    uint32_t seed=(uint32_t)value,words[16384],program[16384],reference[16384];
    FILE *f=fopen(argv[1],"rb");
    if (!f) {printf("spirv_open_errno=%d\n",errno);return 1;}
    size_t bytes=fread(words,1,sizeof(words),f);
    bool bad=ferror(f) || fgetc(f)!=EOF;
    if (fclose(f) || bad) return 1;
    struct sgpu_xir_resource resource={.bytes=65536};
    struct sgpu_pipeline *pipeline=NULL;
    int rc=sgpu_pipeline_create_nir(words,bytes,&resource,&pipeline,stdout);
    if (rc) return 1;
    struct sgpu_shader_ir info;
    if (sgpu_pipeline_get_shader_ir(pipeline,&info) || info.input_kind!=SGPU_SHADER_INPUT_SSBO0 ||
        info.input_index!=16 || info.output_index!=16 || info.add_constant!=1 ||
        sgpu_pipeline_copy_program(pipeline,program,sizeof(program)) ||
        sgpu_program_emit_ssbo_inplace_add1(reference,sizeof(reference)) ||
        memcmp(program,reference,sizeof(program))) {
        sgpu_pipeline_destroy(pipeline); return 1;
    }
    puts("nir_session_program_equivalent=1 native_capture_files_opened=0");
    memset(words,0xa5,sizeof(words)); memset(program,0xa5,sizeof(program));
    memset(&resource,0xa5,sizeof(resource));
    return exercise(pipeline,seed);
}
