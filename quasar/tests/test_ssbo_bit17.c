#include "sgpu_program.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    uint32_t data[SGPU_ADD_PROGRAM_BYTES/4+1], expected[SGPU_ADD_PROGRAM_BYTES/4+1];
    const uint32_t offsets[]={0x20000,0x20004,0x20008};
    for (unsigned i=0;i<sizeof(offsets)/sizeof(offsets[0]);i++) {
        memset(data,0xa5,sizeof(data));memset(expected,0xa5,sizeof(expected));
        if (sgpu_program_emit_ssbo_add_resource(expected,sizeof(expected),1,0x10000,131072)) return 1;
        expected[0x1c/4]=offsets[i];
        if (sgpu_program_emit_ssbo_add_resource(data,sizeof(data),1,offsets[i],262144) ||
            memcmp(data,expected,sizeof(data))) return 1;
    }
    const uint32_t invalid[][3]={
        {131072,0x20000,1},{65536,0x20000,1},{262144,0x20001,1},
        {262144,0x2000c,1},{262144,0x3fffc,1},{262144,0x40000,1},
        {262144,UINT32_MAX,1},{262144,0x20000,2},{524288,0x20000,1}
    };
    memset(data,0xa5,sizeof(data));memcpy(expected,data,sizeof(data));
    for (unsigned i=0;i<sizeof(invalid)/sizeof(invalid[0]);i++) {
        if (sgpu_program_emit_ssbo_add_resource(data,sizeof(data),invalid[i][2],invalid[i][1],invalid[i][0])!=-EINVAL ||
            memcmp(data,expected,sizeof(data))) return 1;
    }
    puts("bit17_host=PASS positive=3 negative=9 literal_only=1 rejected_unchanged=1 gpu_tested=0");
    return 0;
}
