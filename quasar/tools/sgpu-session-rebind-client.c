#include "sgpu_submit.h"
#include "sgpu_program.h"
#include <errno.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>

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
    if (argc!=2) return 2;
    errno=0;char *end=NULL;
    unsigned long parsed=strtoul(argv[1],&end,0);
    if (errno || !end || *end || parsed>UINT32_MAX) return 2;
    uint32_t seed=(uint32_t)parsed;
    uint32_t add1[SGPU_ADD_PROGRAM_BYTES/4],add2[SGPU_ADD_PROGRAM_BYTES/4];
    if (sgpu_program_emit_ssbo_add(add1,sizeof(add1),1) ||
        sgpu_program_emit_ssbo_add(add2,sizeof(add2),2)) return 1;
    struct sgpu_submit_request request={.program=add1,.program_bytes=sizeof(add1),
        .output_va=0x300080000ull,.program_va=0x100240000ull,
        .descriptor_va=0x100050000ull,.input=seed,.expected=seed+1,
        .target_index=16,.submit=true,.ssbo_read=true,.output_bytes=65536,
        .log=stdout};
    struct sgpu_submit_session *session=NULL;
    struct sgpu_submit_result result;
    int rc=sgpu_submit_session_open(&request,&session,&result);
    printf("rebind_open rc=%d\n",rc);
    if (rc) return 1;
    uint32_t context=result.context,list=result.bo_list,handles[4];
    memcpy(handles,result.handles,sizeof(handles));
    rc=sgpu_submit_session_step(session,seed,seed+1,false,&result);
    uint64_t seqno=result.seqno;
    bool first=!rc && result.fence_completed && result.memory_effect_verified &&
        result.readback_valid && result.readback==seed+1 &&
        same_resources(&result,context,list,handles);
    printf("rebind_before rc=%d pass=%u readback=%08x seqno=%" PRIu64 "\n",
        rc,first,result.readback,seqno);
    if (!first) {rc=-EIO;goto close;}

    request.program=add2;
    request.expected=seed+2;
    rc=sgpu_submit_session_rebind_program(session,&request,&result);
    bool rebound_ok=!rc && result.program_rebound && result.prepared &&
        !result.cs.called && !result.wait.called && result.seqno==seqno &&
        same_resources(&result,context,list,handles);
    printf("rebind_upload rc=%d pass=%u same_resources=%u seqno=%" PRIu64 "\n",
        rc,rebound_ok,same_resources(&result,context,list,handles),result.seqno);
    if (!rebound_ok) {rc=-EIO;goto close;}
    memset(add1,0xa5,sizeof(add1));
    memset(add2,0xa5,sizeof(add2));

    rc=sgpu_submit_session_step(session,seed,seed+2,false,&result);
    bool second=!rc && result.fence_completed && result.memory_effect_verified &&
        result.readback_valid && result.readback==seed+2 && result.seqno>seqno &&
        same_resources(&result,context,list,handles);
    printf("rebind_after rc=%d pass=%u readback=%08x seqno=%" PRIu64 "\n",
        rc,second,result.readback,result.seqno);
    if (!second) {rc=-EIO;goto close;}
    seqno=result.seqno;
    rc=sgpu_submit_session_step(session,seed,seed+2,true,&result);
    bool control=!rc && result.fence_completed && !result.memory_effect_verified &&
        result.readback_valid && result.readback==seed+2 && !result.changed_words &&
        !result.bad_guards && result.seqno>seqno &&
        same_resources(&result,context,list,handles);
    printf("rebind_control rc=%d pass=%u readback=%08x seqno=%" PRIu64 "\n",
        rc,control,result.readback,result.seqno);
    if (!control) rc=-EIO;
close:
    if (rc && !result.status) result.status=rc;
    {
        int closed=sgpu_submit_session_close(session,&result);
        printf("rebind_close rc=%d closed=%u deferred=%u\n",
            closed,result.fd_closed,result.retirement_deferred);
        if (rc || closed || !result.fd_closed) return 1;
    }
    puts("session_rebind_gpu=PASS");
    return 0;
}
