#include "sgpu_program.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    uint32_t data[SGPU_ADD_PROGRAM_BYTES/4+1], saved[SGPU_ADD_PROGRAM_BYTES/4+1];
    memset(data,0xa5,sizeof(data));
    memcpy(saved,data,sizeof(data));
    const uint32_t invalid[]={1,2,3,64,65533,65536,UINT32_MAX};
    for (unsigned n=0;n<sizeof(invalid)/sizeof(invalid[0]);n++)
        if (sgpu_program_emit_ssbo_add_offset(data,sizeof(data),1,invalid[n])!=-EINVAL ||
            memcmp(data,saved,sizeof(data))) return 1;
    if (sgpu_program_emit_ssbo_add_offset(NULL,sizeof(data),1,0)!=-EINVAL ||
        sgpu_program_emit_ssbo_add_offset(data,65535,1,0)!=-EINVAL ||
        sgpu_program_emit_ssbo_add_offset(data,sizeof(data),2,4)!=-EINVAL ||
        memcmp(data,saved,sizeof(data))) return 1;
    unsigned accepted=0;
    const uint32_t boundaries[]={0xffc,0x1000,0x1004,0x1ffc,0x2000,0x3ffc,0x4000,0x7ffc,0x8000,0xfffc};
    for (unsigned n=0;n<sizeof(boundaries)/sizeof(boundaries[0]);n++) {
        uint32_t offset=boundaries[n];
        if (sgpu_program_emit_ssbo_add_offset(data,sizeof(data),1,offset)) return 1;
        if (offset<0x1000) {
            if (data[0x18/4]!=0xbf89fc07 || data[0x1c/4]!=(0xe0500000|offset)) return 1;
        } else if (data[0x18/4]!=0x7e0002ff || data[0x1c/4]!=offset ||
                   data[0x24/4]!=0xe0500000 || data[0x28/4]!=0x80400000) return 1;
    }
    puts("rule_named_boundaries=PASS count=10 offline_only=1");
    for (uint32_t offset=0;offset<65536;offset+=4) {
        if (offset==64) continue;
        if (sgpu_program_emit_ssbo_add_offset(data,sizeof(data),1,offset)) return 1;
        if (data[65536/4]!=0xa5a5a5a5 || data[0x140/4]!=0x40140 ||
            data[0x144/4]!=0x00100001 || data[0x148/4] || data[0x14c/4]!=0x0003dfac)
            return 1;
        if (offset<0x1000) {
            if (data[0x1c/4]!=(0xe0500000|offset) || data[0x28/4]!=0x4a000081) return 1;
        } else if (data[0x1c/4]!=offset || data[0x18/4]!=0x7e0002ff ||
                   data[0x24/4]!=0xe0500000 || data[0x28/4]!=0x80400000) return 1;
        accepted++;
    }
    printf("rule_host_profile=PASS accepted=%u rejected_unchanged=PASS gpu_tested=0\n",accepted);
    return 0;
}
