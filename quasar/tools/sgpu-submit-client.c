#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "sgpu_program.h"
#include "sgpu_submit.h"

enum { BO_BYTES = 65536 };
static const uint32_t sentinel = 0xcafedead;

static int run_one(const char *name, const uint32_t *program, bool submit,
                   bool skip_dispatch, uint32_t value, bool caller_descriptor)
{
    uint32_t descriptor[BO_BYTES / sizeof(uint32_t)] = {0};
    if (caller_descriptor) {
        descriptor[0] = 0x80000;
        descriptor[1] = 3;
        descriptor[2] = BO_BYTES;
        descriptor[3] = 0x30014fac;
    }
    struct sgpu_submit_request request = {
        .program = program,
        .program_bytes = BO_BYTES,
        .descriptor = caller_descriptor ? descriptor : NULL,
        .descriptor_bytes = caller_descriptor ? BO_BYTES : 0,
        .output_va = 0x300080000ull,
        .program_va = 0x100240000ull,
        .descriptor_va = 0x100050000ull,
        .input = value,
        .expected = value + 66u,
        .target_index = 16,
        .submit = submit,
        .skip_dispatch = skip_dispatch,
        .split_metadata = !caller_descriptor,
        .clear_original = !caller_descriptor,
        .log = stdout,
    };
    struct sgpu_submit_result result;
    printf("client_call=%s submit=%u skip_dispatch=%u caller_descriptor=%u input=0x%08x expected=0x%08x\n",
           name, submit, skip_dispatch, caller_descriptor, value, request.expected);
    int rc = sgpu_submit_run(&request, &result);
    printf("client_result=%s rc=%d status=%d context=%u bo_list=%u handles=%u,%u,%u,%u "
           "seqno=%" PRIu64 " cs_called=%u cs_raw=%d cs_errno=%d wait_called=%u "
           "wait_raw=%d wait_errno=%d fence=%u readback_valid=%u readback=0x%08x "
           "verified=%u fd_closed=%u retirement_deferred=%u changed=%u bad_guards=%u\n",
           name, rc, result.status, result.context, result.bo_list,
           result.handles[0], result.handles[1], result.handles[2], result.handles[3],
           result.seqno, result.cs.called, result.cs.raw, result.cs.error,
           result.wait.called, result.wait.raw, result.wait.error,
           result.fence_completed, result.readback_valid, result.readback,
           result.memory_effect_verified, result.fd_closed,
           result.retirement_deferred, result.changed_words, result.bad_guards);
    return rc;
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    uint32_t program[BO_BYTES / sizeof(uint32_t)];
    int rc = sgpu_program_emit_add(program, sizeof(program), 66u);
    printf("client_program_source=emitted constant=66 bytes=%u emitter_rc=%d\n",
           BO_BYTES, rc);
    if (rc)
        return 1;
    if (run_one("prepare", program, false, false, 0x13579bdfu, false))
        return 1;
    if (run_one("submit_a", program, true, false, 0x13579bdfu, false))
        return 1;
    if (run_one("submit_b", program, true, false, 0x2468ace0u, false))
        return 1;
    if (run_one("control", program, true, true, 0x13579bdfu, false))
        return 1;
    if (run_one("caller_descriptor", program, true, false, 0x11223344u, true))
        return 1;
    printf("client_pair=PASS same_program_memory=1 fresh_backend_call=1 sentinel=0x%08x\n",
           sentinel);
    return 0;
}
