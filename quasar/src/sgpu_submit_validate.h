#ifndef SGPU_SUBMIT_VALIDATE_H
#define SGPU_SUBMIT_VALIDATE_H
#include "sgpu_submit.h"

uint32_t sgpu_submit_request_output_bytes(const struct sgpu_submit_request *request);
bool sgpu_submit_exact_ssbo_program(const struct sgpu_submit_request *request);
int sgpu_submit_validate_rebind(const struct sgpu_submit_request *current,
                                const struct sgpu_submit_request *next,
                                uint32_t completed_steps, uint64_t completed_seqno,
                                bool pending, bool failed);
int sgpu_submit_validate_data_rebind(const struct sgpu_submit_request *current,
                                     const struct sgpu_submit_request *next,
                                     uint32_t completed_steps, uint64_t completed_seqno,
                                     bool pending, bool failed);
#endif
