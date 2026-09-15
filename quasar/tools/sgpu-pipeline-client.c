#include "sgpu_pipeline.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

int main(int argc,char **argv)
{
    setvbuf(stdout,NULL,_IONBF,0);
    if (argc!=2) return 2;
    uint32_t words[16384];
    FILE *f=fopen(argv[1],"rb");
    if (!f) { printf("spirv_open_errno=%d\n",errno);return 1; }
    size_t bytes=fread(words,1,sizeof(words),f);
    bool bad=ferror(f)!=0 || fgetc(f)!=EOF;
    if (fclose(f) || bad) return 1;
    struct sgpu_pipeline *p=NULL;
    int rc=sgpu_pipeline_create(words,bytes,&p);
    printf("pipeline_create rc=%d gpu_opened=0\n",rc);
    if (rc) return 1;
    /* The object must own its program after source storage is reused. */
    memset(words,0,sizeof(words));
    struct sgpu_pipeline_dispatch d={.binding=1,.range=65536,
        .input=0x13579bdf,.expected=0x13579c21,.log=stdout};
    struct sgpu_submit_result r;
    rc=sgpu_pipeline_dispatch(p,&d,&r);
    if (rc!=-ENOTSUP || r.cs.called) { sgpu_pipeline_destroy(p);return 1; }
    d.binding=0;
    for (unsigned i=0;i<3;i++) {
        d.input=i==1 ? 0x2468ace0:0x13579bdf;
        d.expected=i==1 ? 0x2468ad22:0x13579c21;
        d.skip_dispatch=i==2;
        printf("pipeline_call=%u source_overwritten=1\n",i);
        rc=sgpu_pipeline_dispatch(p,&d,&r);
        printf("pipeline_result=%u rc=%d fence=%u verified=%u readback=%08x closed=%u\n",
            i,rc,r.fence_completed,r.memory_effect_verified,r.readback,r.fd_closed);
        if (rc) break;
    }
    sgpu_pipeline_destroy(p);
    printf("pipeline_destroyed=1 result=%s\n",rc ? "FAIL":"PASS");
    return rc ? 1:0;
}
