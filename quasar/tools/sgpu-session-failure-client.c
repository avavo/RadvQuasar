#include "sgpu_submit.h"
#include "sgpu_program.h"
#include <errno.h>
#include <stdio.h>

/* Exercise software verification failure using the known push+1 program.
 * No malformed commands, timeout injection or GPU fault is requested. */
int main(void)
{
    setvbuf(stdout,NULL,_IONBF,0);
    uint32_t program[16384];
    if (sgpu_program_emit_add(program,sizeof(program),1)) return 1;
    struct sgpu_submit_request request={.program=program,.program_bytes=sizeof(program),
        .output_va=0x300080000ull,.program_va=0x100240000ull,.descriptor_va=0x100050000ull,
        .input=5,.expected=6,.target_index=16,.log=stdout};
    struct sgpu_submit_session *session=NULL;
    struct sgpu_submit_result r;
    int rc=sgpu_submit_session_open(&request,&session,&r);
    if (rc) return 1;
    rc=sgpu_submit_session_step(session,5,0xcafedead,false,&r);
    bool invalid_ok=rc==-EINVAL && !r.cs.called && !r.wait.called;
    printf("session_invalid_step rc=%d pass=%u cs_called=%u\n",rc,invalid_ok,r.cs.called);
    if (!invalid_ok) { sgpu_submit_session_close(session,&r); return 1; }
    /* Actual value is 6; deliberately require 7 to poison the session. */
    rc=sgpu_submit_session_step(session,5,7,false,&r);
    bool mismatch_ok=rc==-EIO && r.status==-EIO && r.fence_completed &&
        r.cs.called && !r.cs.raw && !r.cs.error && r.wait.called && !r.wait.raw &&
        !r.wait.error && !r.wait_status && r.readback_valid && r.readback==6 &&
        r.changed_words==1 && !r.bad_guards && !r.after.fault_count &&
        !r.after.hangs && !r.after.reset && !r.after.flags && !r.after.state2_flags;
    printf("session_intentional_mismatch rc=%d pass=%u actual=%u expected_wrong=7 fence=%u\n",
        rc,mismatch_ok,r.readback,r.fence_completed);
    if (!mismatch_ok) { sgpu_submit_session_close(session,&r); return 1; }
    rc=sgpu_submit_session_step(session,6,7,false,&r);
    bool poison_ok=rc==-EIO && !r.cs.called && !r.wait.called;
    printf("session_poison_rejected rc=%d pass=%u cs_called=%u\n",rc,poison_ok,r.cs.called);
    rc=sgpu_submit_session_close(session,&r);
    bool close_ok=rc==-EIO && r.fd_closed && !r.retirement_deferred;
    printf("session_failure_close rc=%d pass=%u closed=%u deferred=%u\n",rc,close_ok,r.fd_closed,r.retirement_deferred);
    if (!poison_ok || !close_ok) return 1;
    puts("session_failure_policy=PASS intentional_readback_mismatch=1");
    puts("persistent_gpu=PASS");
    return 0;
}
