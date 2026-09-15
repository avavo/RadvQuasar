#include "sgpu_program.h"
#ifdef __ANDROID__
#include "sgpu_submit.h"
#endif
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

int main(int argc, char **argv)
{
    setvbuf(stdout,NULL,_IONBF,0);
    bool relocated=argc>=2 && !strcmp(argv[1],"--run-rule-relocated");
    bool resource256=argc>=2 && (!strcmp(argv[1],"--run-rule-256k") || !strcmp(argv[1],"--emit-rule-256k"));
    bool large=resource256 || (argc>=2 && (!strcmp(argv[1],"--run-rule-128k") || !strcmp(argv[1],"--emit-rule-128k")));
    uint32_t resource_bytes=resource256 ? 262144u : large ? 131072u : 65536u;
    bool rule=large || relocated || (argc>=2 && (!strcmp(argv[1],"--run-rule") || !strcmp(argv[1],"--emit-rule")));
    if ((argc!=4 && argc!=5) || (!rule && strcmp(argv[1],"--emit") && strcmp(argv[1],"--run"))) return 2;
    uint32_t input_index=0;
    if (rule) {
        if (argc!=5 || !argv[4][0]) return 2;
        for (const char *p=argv[4];*p;p++) if (*p<'0' || *p>'9') return 2;
        char *end; errno=0;
        unsigned long value=strtoul(argv[4],&end,10);
        if (errno || *end || (value>(large ? 16386u : 16383u) && !(large && value==32767) &&
            !(resource256 && value>=32768 && value<=32770))) return 2;
        input_index=(uint32_t)value;
    } else if (argc==5) {
        if (!strcmp(argv[4],"1")) input_index=1;
        else if (!strcmp(argv[4],"2")) input_index=2;
        else if (!strcmp(argv[4],"4")) input_index=4;
        else if (!strcmp(argv[4],"63")) input_index=63;
        else if (!strcmp(argv[4],"64")) input_index=64;
        else if (!strcmp(argv[4],"1023")) input_index=1023;
        else if (!strcmp(argv[4],"1024")) input_index=1024;
        else if (!strcmp(argv[4],"1025")) input_index=1025;
        else if (strcmp(argv[4],"0")) return 2;
    }
    uint32_t constant;
    if (!strcmp(argv[2],"1")) constant=1;
    else if (!strcmp(argv[2],"2")) constant=2;
    else return 2;
    uint32_t program[SGPU_ADD_PROGRAM_BYTES/4];
    int rc=rule ? sgpu_program_emit_ssbo_add_resource(program,sizeof(program),constant,input_index*4,resource_bytes) :
        sgpu_program_emit_ssbo_add_index(program,sizeof(program),constant,input_index);
    printf("addressing_rule=%u byte_offset=%u\n",rule,input_index*4);
    printf("ssbo_input_index=%u\n",input_index);
    printf("ssbo_encoder_rc=%d constant=%u native_capture_files_opened=0\n",rc,constant);
    if (rc) return 1;
    if (!strcmp(argv[1],"--emit") || !strcmp(argv[1],"--emit-rule") || !strcmp(argv[1],"--emit-rule-128k") || !strcmp(argv[1],"--emit-rule-256k")) {
        FILE *f=fopen(argv[3],"wbx");
        if (!f) { printf("exclusive_output_errno=%d\n",errno);return 1; }
        size_t n=fwrite(program,1,sizeof(program),f);
        int close_rc=fclose(f);
        return n==sizeof(program) && !close_rc ? 0:1;
    }
#ifdef __ANDROID__
    if (strlen(argv[3])!=1 || argv[3][0]<'0' || argv[3][0]>'3') return 2;
    unsigned test=(unsigned)(argv[3][0]-'0');
    const uint32_t inputs[]={0x13579bdf,0x2468ace0,UINT32_MAX,0x13579bdf};
    struct sgpu_submit_request request={
        .program=program,.program_bytes=sizeof(program),
        .output_va=relocated ? 0x400180000ULL : 0x300080000ULL,
        .program_va=0x100240000ULL,.descriptor_va=0x100050000ULL,
        .target_index=16,.input=inputs[test],.expected=inputs[test]+constant,
        .submit=true,.skip_dispatch=test==3,.ssbo_read=true,.log=stdout,
        .ssbo_input_index=input_index,
        .ssbo_rule=rule,
        .output_bytes=resource_bytes,
    };
    struct sgpu_submit_result result;
    rc=sgpu_submit_run(&request,&result);
    bool pass=!rc && result.cs.called && result.cs.raw==0 && result.wait.called &&
        result.wait.raw==0 && result.fence_completed && result.readback_valid &&
        !result.bad_guards && result.changed_words==(test==3 ? 0u:1u) &&
        result.memory_effect_verified==(test!=3) && result.after.state_valid &&
        result.after.state2_valid && result.after.faults_valid &&
        !result.after.hangs && !result.after.reset && !result.after.flags &&
        !result.after.state2_flags && !result.after.fault_count;
    printf("SSBO_RESULT constant=%u case=%u rc=%d pass=%u fence=%u readback=%08x guards=%u\n",
        constant,test,rc,pass,result.fence_completed,result.readback,result.bad_guards);
    return pass ? 0:1;
#else
    fputs("host cannot submit\n",stderr);
    return 2;
#endif
}
