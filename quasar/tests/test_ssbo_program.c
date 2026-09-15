#include "sgpu_program.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    uint32_t data[SGPU_ADD_PROGRAM_BYTES/4+1], before[SGPU_ADD_PROGRAM_BYTES/4+1];
    memset(data,0xa5,sizeof(data));
    memcpy(before,data,sizeof(data));
    const uint32_t rejected[]={0,3,64,65,UINT32_MAX};
    for (unsigned i=0;i<sizeof(rejected)/sizeof(rejected[0]);i++) {
        if (sgpu_program_emit_ssbo_add(data,sizeof(data),rejected[i])!=-EINVAL ||
            memcmp(data,before,sizeof(data))) return 1;
    }
    if (sgpu_program_emit_ssbo_add(NULL,SGPU_ADD_PROGRAM_BYTES,1)!=-EINVAL ||
        sgpu_program_emit_ssbo_add(data,SGPU_ADD_PROGRAM_BYTES-4,1)!=-EINVAL ||
        memcmp(data,before,sizeof(data))) return 1;
    for (uint32_t c=1;c<=2;c++) {
        if (sgpu_program_emit_ssbo_add(data,sizeof(data),c) ||
            data[SGPU_ADD_PROGRAM_BYTES/4]!=0xa5a5a5a5 ||
            data[0x28/4]!=(c==1 ? 0x4a000081u:0x4a000082u)) return 1;
    }
    puts("ssbo_encoder_boundaries=PASS rejected_unchanged=7 accepted=2 trailing_guard=PASS");
    memset(data,0xa5,sizeof(data));
    memcpy(before,data,sizeof(data));
    if (sgpu_program_emit_ssbo_add_index(data,sizeof(data),2,1)!=-EINVAL ||
        sgpu_program_emit_ssbo_add_index(data,sizeof(data),1,3)!=-EINVAL ||
        sgpu_program_emit_ssbo_add_index(data,sizeof(data),1,UINT32_MAX)!=-EINVAL ||
        sgpu_program_emit_ssbo_add_index(data,SGPU_ADD_PROGRAM_BYTES-4,1,1)!=-EINVAL ||
        sgpu_program_emit_ssbo_add_index(NULL,sizeof(data),1,1)!=-EINVAL ||
        memcmp(data,before,sizeof(data))) return 1;
    if (sgpu_program_emit_ssbo_add_index(data,sizeof(data),1,1) ||
        data[0x1c/4]!=0xe0500004 || data[SGPU_ADD_PROGRAM_BYTES/4]!=0xa5a5a5a5)
        return 1;
    if (sgpu_program_emit_ssbo_add(before,sizeof(before),1)) return 1;
    before[0x1c/4]=0xe0500004;
    if (memcmp(data,before,sizeof(data))) return 1;
    puts("ssbo_index1_boundaries=PASS exact_one_word_delta=PASS");
    if (sgpu_program_emit_ssbo_add_index(data,sizeof(data),1,2)) return 1;
    before[0x1c/4]=0xe0500008;
    if (memcmp(data,before,sizeof(data))) return 1;
    if (sgpu_program_emit_ssbo_add_index(data,sizeof(data),2,2)!=-EINVAL ||
        memcmp(data,before,sizeof(data))) return 1;
    puts("ssbo_index2_boundaries=PASS exact_one_word_delta=PASS");
    for (uint32_t index=63;index<=64;index++) {
        if (sgpu_program_emit_ssbo_add_index(data,sizeof(data),1,index)) return 1;
        before[0x1c/4]=index==63 ? 0xe05000fc : 0xe0500100;
        if (memcmp(data,before,sizeof(data)) ||
            sgpu_program_emit_ssbo_add_index(data,sizeof(data),2,index)!=-EINVAL ||
            memcmp(data,before,sizeof(data))) return 1;
    }
    if (sgpu_program_emit_ssbo_add_index(data,sizeof(data),1,62)!=-EINVAL ||
        sgpu_program_emit_ssbo_add_index(data,sizeof(data),1,65)!=-EINVAL ||
        memcmp(data,before,sizeof(data))) return 1;
    puts("ssbo_carry_cases=PASS unsupported_neighbors_unchanged=PASS");
    if (sgpu_program_emit_ssbo_add_index(data,sizeof(data),1,4)) return 1;
    before[0x1c/4]=0xe0500010;
    if (memcmp(data,before,sizeof(data)) ||
        sgpu_program_emit_ssbo_add_index(data,sizeof(data),2,4)!=-EINVAL ||
        sgpu_program_emit_ssbo_add_index(data,sizeof(data),1,5)!=-EINVAL ||
        memcmp(data,before,sizeof(data))) return 1;
    puts("ssbo_index4_boundaries=PASS");
    if (sgpu_program_emit_ssbo_add_index(data,sizeof(data),1,1023) ||
        data[0x1c/4]!=0xe0500ffc || data[SGPU_ADD_PROGRAM_BYTES/4]!=0xa5a5a5a5) return 1;
    if (sgpu_program_emit_ssbo_add_index(data,sizeof(data),1,1024) ||
        data[0x18/4]!=0x7e0002ff || data[0x1c/4]!=0x1000 ||
        data[0x24/4]!=0xe0500000 || data[0x28/4]!=0x80400000 ||
        data[0x140/4]!=0x40140 || data[SGPU_ADD_PROGRAM_BYTES/4]!=0xa5a5a5a5) return 1;
    memcpy(before,data,sizeof(data));
    if (sgpu_program_emit_ssbo_add_index(data,sizeof(data),1,1022)!=-EINVAL ||
        sgpu_program_emit_ssbo_add_index(data,sizeof(data),1,1026)!=-EINVAL ||
        sgpu_program_emit_ssbo_add_index(data,sizeof(data),2,1023)!=-EINVAL ||
        sgpu_program_emit_ssbo_add_index(data,sizeof(data),2,1024)!=-EINVAL ||
        memcmp(data,before,sizeof(data))) return 1;
    puts("ssbo_boundary12_exact_forms=PASS unsupported_neighbors_unchanged=PASS");
    if (sgpu_program_emit_ssbo_add_index(data,sizeof(data),1,1025)) return 1;
    before[0x1c/4]=0x1004;
    if (memcmp(data,before,sizeof(data))) return 1;
    if (sgpu_program_emit_ssbo_add_index(data,sizeof(data),2,1025)!=-EINVAL ||
        memcmp(data,before,sizeof(data))) return 1;
    puts("ssbo_index1025_exact_delta=PASS");
    return 0;
}
