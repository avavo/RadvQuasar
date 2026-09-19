#ifndef SGPU_SUBMIT_H
#define SGPU_SUBMIT_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/* Blocking diagnostic backend, fresh fd/VM/context per call. No environment
 * variables, native file loading, or process exit inside this API. The caller
 * owns program/descriptor memory, which is borrowed only during the call.
 * VAs/queue/layout remain restricted to the hardware-verified experiment.
 * IDs in the result are historical: resources are released before return.
 */
struct sgpu_submit_request {
    const uint32_t *program;
    size_t program_bytes;
    const uint32_t *descriptor; /* NULL constructs the observed descriptor. */
    size_t descriptor_bytes;
    uint64_t output_va, program_va, descriptor_va;
    uint32_t input, expected, target_index;
    bool submit, skip_dispatch, split_metadata, clear_original;
    bool ssbo_read; /* opt-in: same BO input, output[16], bounded observed kernels */
    uint32_t ssbo_input_index; /* Exact sgpu_program.h cases; zero for non-SSBO. */
    bool ssbo_rule; /* Explicit experimental byte-offset rule opt-in. */
    bool ssbo_inplace; /* Isolated SSBO[16] += 1 experiment; 64KiB, explicit opt-in. */
    uint32_t output_bytes; /* 0/65536 default; 131072/262144 only with SSBO rule opt-in. */
    FILE *log; /* Required; caller owns it. */
};
struct sgpu_ioctl_result { bool called; int raw, error; };
struct sgpu_context_result {
    bool state_valid, state2_valid, faults_valid;
    uint32_t hangs, reset, fault_count;
    uint64_t flags, state2_flags, fault_addr[4];
};
struct sgpu_submit_result {
    int status;
    uint32_t context, bo_list, handles[4];
    uint64_t seqno, wait_status;
    struct sgpu_ioctl_result cs, wait;
    struct sgpu_context_result before, after;
    bool prepared, fence_completed, readback_valid, memory_effect_verified;
    bool fd_closed, retirement_deferred, program_rebound;
    bool data_rebound, descriptor_rebound, bo_list_rebound;
    uint32_t readback, changed_words, bad_guards;
};
/* Returns 0 or negative errno; never converts errors into process exit codes.
 * prepare success is not execution. CS==0 alone is not execution either.
 * In-flight failure avoids explicit VA/GEM teardown; fd close owns retirement.
 */
int sgpu_submit_run(const struct sgpu_submit_request *request,
                    struct sgpu_submit_result *result);
/* Opt-in persistent resources, blocking and single-threaded. Open uploads and
 * seeds once; step never rewrites output. Input changes only push data in IB.
 * A failed GPU step poisons the session. Close is mandatory, including on error;
 * in-flight failures defer kernel resource retirement to fd release.
 * Unlike run(), IDs remain live until close(). Log must outlive the session.
 * Close consumes the session and preserves result->status: pass the latest
 * open/step result, or initialize it to zero when closing without a step. */
struct sgpu_submit_session;
int sgpu_submit_session_open(const struct sgpu_submit_request *request,
                             struct sgpu_submit_session **out,
                             struct sgpu_submit_result *result);
int sgpu_submit_session_step(struct sgpu_submit_session *session,
                             uint32_t input, uint32_t expected, bool skip_dispatch,
                             struct sgpu_submit_result *result);
/* Replace only the already-proven 64KiB SSBO[0] + {1,2} program after a
 * completed fence. Context, BO list, mappings, descriptor and data BO remain
 * live. The seed/input and resource contract must match the open request.
 * Validation failures perform no ioctl and leave the session unchanged; a
 * cache-sync failure poisons the session and requires close(). */
int sgpu_submit_session_rebind_program(struct sgpu_submit_session *session,
                                       const struct sgpu_submit_request *request,
                                       struct sgpu_submit_result *result);
/* Replace the 64KiB SSBO data BO after a completed fence, patching the
 * existing descriptor and rebuilding the BO list while preserving the
 * context, IB, program BO and descriptor BO. The program and resource
 * contract must be unchanged; output_va and the seed must change. */
int sgpu_submit_session_rebind_data(struct sgpu_submit_session *session,
                                    const struct sgpu_submit_request *request,
                                    struct sgpu_submit_result *result);
int sgpu_submit_session_close(struct sgpu_submit_session *session,
                              struct sgpu_submit_result *result);
#endif
