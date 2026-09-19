#include "sgpu_submit_validate.h"
#include "sgpu_program.h"
#include <errno.h>
#include <string.h>

enum { SUBMIT_BO_BYTES=65536, SUBMIT_TARGET=16 };
static const uint32_t submit_sentinel=0xcafedead;

uint32_t sgpu_submit_request_output_bytes(const struct sgpu_submit_request *request)
{
    return request->output_bytes ? request->output_bytes : SUBMIT_BO_BYTES;
}

bool sgpu_submit_exact_ssbo_program(const struct sgpu_submit_request *request)
{
    if (!request || !request->program || request->program_bytes!=SUBMIT_BO_BYTES)
        return false;
    uint32_t reference[SUBMIT_BO_BYTES/4];
    for (uint32_t constant=1;constant<=2;constant++) {
        int rc=request->ssbo_inplace ?
            (constant==1 ? sgpu_program_emit_ssbo_inplace_add1(reference,sizeof(reference)):-EINVAL) :
            request->ssbo_rule ? sgpu_program_emit_ssbo_add_resource(reference,sizeof(reference),
                constant,request->ssbo_input_index*4,sgpu_submit_request_output_bytes(request)) :
            sgpu_program_emit_ssbo_add_index(reference,sizeof(reference),constant,request->ssbo_input_index);
        if (!rc && !memcmp(reference,request->program,SUBMIT_BO_BYTES)) return true;
    }
    return false;
}

int sgpu_submit_validate_rebind(const struct sgpu_submit_request *current,
                                const struct sgpu_submit_request *next,
                                uint32_t completed_steps, uint64_t completed_seqno,
                                bool pending, bool failed)
{
    if (!current || !next || !next->program ||
        next->program_bytes!=SUBMIT_BO_BYTES || next->descriptor ||
        next->descriptor_bytes || next->expected==submit_sentinel ||
        next->program[0x140/4]!=0x40140 || next->program[0x144/4]!=0x00100001 ||
        next->program[0x148/4] || next->program[0x14c/4]!=0x0003dfac ||
        !sgpu_submit_exact_ssbo_program(next)) return -EINVAL;
    if (!completed_steps || !completed_seqno || pending || failed) return -EPERM;
    /* Deliberately one proven profile. Wider resources, in-place aliasing and
     * inferred A/B offsets require independent GPU evidence. */
    if (!current->ssbo_read || current->ssbo_rule || current->ssbo_inplace ||
        current->ssbo_input_index || current->target_index!=SUBMIT_TARGET ||
        sgpu_submit_request_output_bytes(current)!=SUBMIT_BO_BYTES ||
        current->descriptor || current->descriptor_bytes || current->split_metadata ||
        current->clear_original ||
        !next->ssbo_read || next->ssbo_rule || next->ssbo_inplace ||
        next->ssbo_input_index || next->target_index!=SUBMIT_TARGET ||
        sgpu_submit_request_output_bytes(next)!=SUBMIT_BO_BYTES ||
        next->split_metadata || next->clear_original ||
        next->output_va!=current->output_va || next->program_va!=current->program_va ||
        next->descriptor_va!=current->descriptor_va || next->input!=current->input ||
        next->log!=current->log) return -ENOTSUP;
    return 0;
}

int sgpu_submit_validate_data_rebind(const struct sgpu_submit_request *current,
                                     const struct sgpu_submit_request *next,
                                     uint32_t completed_steps, uint64_t completed_seqno,
                                     bool pending, bool failed)
{
    if (!current || !next || !next->program ||
        next->program_bytes!=SUBMIT_BO_BYTES || next->descriptor ||
        next->descriptor_bytes || next->expected==submit_sentinel ||
        next->program[0x140/4]!=0x40140 || next->program[0x144/4]!=0x00100001 ||
        next->program[0x148/4] || next->program[0x14c/4]!=0x0003dfac ||
        !sgpu_submit_exact_ssbo_program(next)) return -EINVAL;
    if (!completed_steps || !completed_seqno || pending || failed) return -EPERM;
    if (!current->ssbo_read || current->ssbo_rule || current->ssbo_inplace ||
        current->ssbo_input_index || current->target_index!=SUBMIT_TARGET ||
        sgpu_submit_request_output_bytes(current)!=SUBMIT_BO_BYTES ||
        current->descriptor || current->descriptor_bytes || current->split_metadata ||
        current->clear_original ||
        !next->ssbo_read || next->ssbo_rule || next->ssbo_inplace ||
        next->ssbo_input_index || next->target_index!=SUBMIT_TARGET ||
        sgpu_submit_request_output_bytes(next)!=SUBMIT_BO_BYTES ||
        next->split_metadata || next->clear_original ||
        next->output_va==current->output_va ||
        next->input==current->input ||
        (next->output_va!=0x300080000ull && next->output_va!=0x300180000ull &&
         next->output_va!=0x400180000ull) ||
        next->program_va!=current->program_va ||
        next->descriptor_va!=current->descriptor_va || next->log!=current->log)
        return -ENOTSUP;
    return 0;
}
