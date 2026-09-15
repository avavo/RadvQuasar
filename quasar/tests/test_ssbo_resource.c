#include "sgpu_program.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    uint32_t data[SGPU_ADD_PROGRAM_BYTES/4+1], saved[SGPU_ADD_PROGRAM_BYTES/4+1];
    const uint32_t offsets[]={0,0xffc,0x1000,0x8000,0xfffc,0x10000,0x10004,0x10008,0x1fffc};
    for (unsigned i=0;i<sizeof(offsets)/sizeof(offsets[0]);i++) {
        memset(data,0xa5,sizeof(data));
        if (sgpu_program_emit_ssbo_add_resource(data,sizeof(data),1,offsets[i],131072)) return 1;
        if (data[65536/4]!=0xa5a5a5a5 || data[0x140/4]!=0x40140 ||
            data[0x144/4]!=0x100001 || data[0x148/4] || data[0x14c/4]!=0x3dfac) return 1;
        if (offsets[i]<65536) {
            if (sgpu_program_emit_ssbo_add_offset(saved,sizeof(saved),1,offsets[i]) ||
                memcmp(data,saved,65536)) return 1;
        } else {
            if (sgpu_program_emit_ssbo_add_offset(saved,sizeof(saved),1,0x1000)) return 1;
            saved[0x1c/4]=offsets[i];
            if (memcmp(data,saved,65536)) return 1;
        }
        if (sgpu_program_emit_ssbo_add_resource(saved,sizeof(saved),1,offsets[i],262144) ||
            memcmp(data,saved,65536)) return 1;
    }
    const uint32_t invalid[][3]={
        {131072,64,1},{131072,0x10001,1},{131072,0x1000c,1},
        {65536,0x1fffc,1},{131072,0x20000,1},{131072,UINT32_MAX,1},
        {131072,0x1fff8,1},{131072,0x1fffd,1},{131072,0x1fffc,2},
        {65536,0x10000,1},{0,0,1},{524288,0x10000,1},{131072,0x10000,2}
    };
    memset(data,0xa5,sizeof(data));memcpy(saved,data,sizeof(data));
    for (unsigned i=0;i<sizeof(invalid)/sizeof(invalid[0]);i++) {
        if (sgpu_program_emit_ssbo_add_resource(data,sizeof(data),invalid[i][2],invalid[i][1],invalid[i][0])!=-EINVAL ||
            memcmp(data,saved,sizeof(data))) return 1;
    }
    if (sgpu_program_emit_ssbo_add_resource(NULL,sizeof(data),1,0,131072)!=-EINVAL ||
        sgpu_program_emit_ssbo_add_resource(data,65535,1,0,131072)!=-EINVAL ||
        memcmp(data,saved,sizeof(data))) return 1;
    puts("resource_host=PASS positive=18 negative=15 preserved_64k=1 gpu_tested=0");
    return 0;
}
