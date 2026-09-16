#include "sgpu_submit.h"
#include "sgpu_program.h"
#include <errno.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
    setvbuf(stdout,NULL,_IONBF,0);
    bool inplace=argc==3 && !strcmp(argv[1],"--inplace");
    if (argc!=2 && !inplace) return 2;
    errno=0; char *end=NULL;
    unsigned long parsed=strtoul(argv[inplace ? 2:1],&end,0);
    if (errno || !end || *end || parsed>UINT32_MAX) return 2;
    uint32_t seed=(uint32_t)parsed, program[16384];
    int emitted=inplace ? sgpu_program_emit_ssbo_inplace_add1(program,sizeof(program)):
        sgpu_program_emit_add(program,sizeof(program),1);
    if (emitted) return 1;
    if (inplace) {
        uint32_t reference[16384];
        if (sgpu_program_emit_ssbo_add_index(reference,sizeof(reference),1,0)) return 1;
        unsigned changed=0;
        for (unsigned n=0;n<16384;n++) if (program[n]!=reference[n]) {
            if (n!=0x1c/4) return 1;
            printf("inplace_prediction_offset=%x old=%08x new=%08x\n",n*4,reference[n],program[n]);
            changed++;
        }
        if (changed!=1) return 1;
    }
    struct sgpu_submit_request request={.program=program,.program_bytes=sizeof(program),
        .output_va=0x300080000ull,.program_va=0x100240000ull,.descriptor_va=0x100050000ull,
        .input=seed,.expected=seed+1,.target_index=16,.log=stdout,
        .ssbo_read=inplace,.ssbo_input_index=inplace ? 16:0,.ssbo_inplace=inplace};
    struct sgpu_submit_session *session=NULL;
    struct sgpu_submit_result result;
    int rc=sgpu_submit_session_open(&request,&session,&result);
    printf("persistent_open rc=%d mode=%s cpu_feedback=%u\n",rc,inplace ? "inplace":"push",!inplace);
    if (rc) return 1;
    uint32_t context=result.context,list=result.bo_list,handles[4];
    memcpy(handles,result.handles,sizeof(handles));
    memset(program,0xa5,sizeof(program));
    uint64_t seqno=0;
    uint32_t argument=seed;
    for (unsigned n=0;n<3;n++) {
        bool control=n==2;
        uint32_t expected=seed+(control ? 2u:n+1u);
        rc=sgpu_submit_session_step(session,argument,expected,control,&result);
        bool same=result.context==context && result.bo_list==list &&
            !memcmp(result.handles,handles,sizeof(handles));
        bool pass=!rc && result.cs.called && !result.cs.raw && !result.cs.error &&
            result.wait.called && !result.wait.raw && !result.wait.error && !result.wait_status &&
            result.fence_completed && result.readback_valid && result.readback==expected &&
            result.changed_words==(control ? 0u:1u) && !result.bad_guards &&
            result.memory_effect_verified==!control && !result.fd_closed &&
            same && result.seqno>seqno &&
            result.before.state_valid && result.before.state2_valid && result.before.faults_valid &&
            result.after.state_valid && result.after.state2_valid && result.after.faults_valid &&
            !result.after.hangs && !result.after.reset && !result.after.flags &&
            !result.after.state2_flags && !result.after.fault_count;
        printf("persistent_result step=%u rc=%d pass=%u readback=%08x seqno=%" PRIu64 " same_resources=%u control=%u\n",
            n,rc,pass,result.readback,result.seqno,same,control);
        if (!pass) { if (!result.status) result.status=-EIO; rc=-EIO; break; }
        seqno=result.seqno;
        if (!inplace) argument=result.readback;
    }
    int closed=sgpu_submit_session_close(session,&result);
    printf("persistent_close rc=%d closed=%u deferred=%u\n",closed,result.fd_closed,result.retirement_deferred);
    if (rc || closed || !result.fd_closed) return 1;
    puts("persistent_gpu=PASS");
    return 0;
}
