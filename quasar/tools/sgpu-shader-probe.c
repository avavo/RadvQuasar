#include <errno.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sgpu_program.h"
#include "sgpu_shader.h"
#include "sgpu_submit.h"

enum { BO_BYTES=65536, TARGET=16 };
static const uint32_t sentinel=0xcafedead;
static int load_reference(const char *variable,volatile uint32_t *dst)
{
    const char *path=getenv(variable);if(!path) return -EINVAL;
    FILE *f=fopen(path,"rb");if(!f) return -errno;
    size_t n=fread((void*)dst,1,BO_BYTES,f);int r=fclose(f);
    printf("reference=%s file=%s bytes=%zu close=%d\n",variable,path,n,r);
    return n==BO_BYTES && !r ? 0:-EIO;
}

static int parse_spirv_file(const char *path, struct sgpu_shader_ir *ir)
{
    uint32_t words[16384];
    errno=0;FILE *file=fopen(path,"rb");int error=errno;
    printf("spirv_open=%u errno=%d file=%s\n",file!=NULL,error,path);
    if (!file) return error ? -error:-EIO;
    errno=0;size_t size=fread(words,1,sizeof(words),file);error=errno;
    int rc=ferror(file) ? (error ? -error:-EIO):0;
    int extra=fgetc(file);
    if (extra!=EOF) rc=-EFBIG;
    printf("spirv_read_bytes=%zu errno=%d\n",size,error);
    errno=0;int closed=fclose(file);error=errno;
    printf("spirv_close=%d errno=%d\n",closed,error);
    if (closed && !rc) rc=error ? -error:-EIO;
    if (!rc) rc=sgpu_shader_parse_spirv(words,size,ir);
    printf("spirv_parse_rc=%d gpu_opened=0\n",rc);
    return rc;
}
int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    bool submit = argc >= 2 && !strcmp(argv[1], "--submit");
    if (argc < 2 || argc > 3 || (!submit && strcmp(argv[1], "--prepare"))) {
        fprintf(stderr, "usage: %s --prepare|--submit [expected-u32]\n", argv[0]); return 2;
    }
    uint32_t value=0xdeadbeef;
    unsigned target_index=TARGET;
    const char *target_option=getenv("SGPU_TARGET_INDEX");
    if (target_option) {
        if (!strcmp(target_option,"17")) target_index=17;
        else if (!strcmp(target_option,"32")) target_index=32;
        else return 2;
    }
    printf("target_index=%u\n",target_index);
    const char *metadata_mode=getenv("SGPU_METADATA_MODE");
    bool split_metadata=metadata_mode!=NULL;
    bool clear_original=metadata_mode && !strcmp(metadata_mode,"split-zero-original");
    if (metadata_mode && strcmp(metadata_mode,"split") && !clear_original) {
        fprintf(stderr,"unsupported SGPU_METADATA_MODE\n");return 2;
    }
    if (split_metadata && !getenv("SGPU_SYNTH_DESCRIPTOR")) {
        fprintf(stderr,"metadata split requires constructed descriptor pool\n");return 2;
    }
    /* Bounded address-encoding experiments; not a general relocation API. */
    uint64_t output_va=0x300080000ull;
    uint64_t descriptor_va=0x100050000ull;
    uint64_t program_va=0x100040000ull;
    const char *program_option=getenv("SGPU_PROGRAM_VA");
    if (program_option) {
        if (!strcmp(program_option,"0x100240000")) program_va=0x100240000ull;
        else {fprintf(stderr,"unsupported SGPU_PROGRAM_VA\n");return 2;}
    }
    const char *descriptor_option=getenv("SGPU_DESCRIPTOR_VA");
    if (descriptor_option) {
        if (!strcmp(descriptor_option,"0x100150000")) descriptor_va=0x100150000ull;
        else {fprintf(stderr,"unsupported SGPU_DESCRIPTOR_VA\n");return 2;}
    }
    const char *output_option=getenv("SGPU_OUTPUT_VA");
    if (output_option) {
        if (!strcmp(output_option,"0x300180000")) output_va=0x300180000ull;
        else if (!strcmp(output_option,"0x400180000")) output_va=0x400180000ull;
        else {fprintf(stderr,"unsupported SGPU_OUTPUT_VA\n");return 2;}
    }
    if (argc == 3) {
        char *end; errno=0; unsigned long long n=strtoull(argv[2], &end, 0);
        if (errno || !*argv[2] || *end || n>UINT32_MAX || n==sentinel) return 2;
        value=(uint32_t)n;
    }
    const char *add_one=getenv("SGPU_EXPECT_ADD_ONE");
    const char *add_two=getenv("SGPU_EXPECT_ADD_TWO");
    if (add_two && (strcmp(add_two,"1") || add_one)) return 2;
    if (add_one && strcmp(add_one,"1")) return 2;
    uint32_t addend=add_two ? 2u:add_one ? 1u:0u;
    const char *add_constant=getenv("SGPU_EXPECT_ADD_CONSTANT");
    if (add_constant) {
        if (add_one || add_two) return 2;
        if (!strcmp(add_constant,"64")) addend=64;
        else if (!strcmp(add_constant,"65")) addend=65;
        else if (!strcmp(add_constant,"66")) addend=66;
        else return 2;
    }
    const char *add_literal=getenv("SGPU_EXPECT_ADD_LITERAL");
    if (add_literal) {
        if (add_one || add_two || add_constant) return 2;
        errno=0; char *literal_end;
        unsigned long long literal=strtoull(add_literal,&literal_end,0);
        if (errno || !*add_literal || *literal_end || literal>UINT32_MAX) return 2;
        addend=(uint32_t)literal;
    }
    uint32_t expected=value+addend;
    printf("expected_addend=%u\n",addend);
    const char *emit_option=getenv("SGPU_EMIT_PROGRAM");
    if (emit_option && (strcmp(emit_option,"1") || target_index!=16)) return 2;
    const char *spirv_path=getenv("SGPU_SPIRV");
    struct sgpu_shader_ir shader_ir={0};
    if (spirv_path) {
        if (emit_option) {fprintf(stderr,"SPIR-V and manual emitter modes are exclusive\n");return 2;}
        int parsed=parse_spirv_file(spirv_path,&shader_ir);
        if (parsed) return 1;
        printf("shader_ir=push_u32_add_store constant=%u index=%u local=%u,%u,%u\n",
            shader_ir.add_constant,shader_ir.output_index,shader_ir.local_size[0],shader_ir.local_size[1],shader_ir.local_size[2]);
        if (shader_ir.add_constant!=addend || shader_ir.output_index!=target_index) {
            fprintf(stderr,"SPIR-V contract differs from independent CPU expectation\n");return 2;
        }
    }
    if (expected==sentinel) return 2;
    printf("input=0x%08x expected=0x%08x add_one=%u\n",value,expected,add_one!=NULL);
    printf("add_two=%u\n",add_two!=NULL);
    printf("mode=%s expected=0x%08x sentinel=0x%08x timeout_ns=2000000000\n",
        submit ? "submit" : "prepare", expected, sentinel);
    uint32_t program[BO_BYTES/4], descriptor[BO_BYTES/4];
    int rc=0;
    if (spirv_path || emit_option) {
        uint32_t constant=spirv_path ? shader_ir.add_constant:addend;
        rc=sgpu_program_emit_add(program,sizeof(program),constant);
        printf("program_source=%s constant=%u bytes=%u emitter_rc=%d capture_file_opened=0\n",
            spirv_path ? "spirv":"emitted",constant,BO_BYTES,rc);
    } else rc=load_reference("SGPU_SHADER_BO",program);
    if (rc) return 1;
    const char *dump_path=getenv("SGPU_PROGRAM_DUMP");
    if (dump_path) {
        errno=0;FILE *dump=fopen(dump_path,"wbx");int error=errno;
        printf("program_dump_open=%u errno=%d file=%s\n",dump!=NULL,error,dump_path);
        if (!dump) return 1;
        errno=0;size_t written=fwrite(program,1,sizeof(program),dump);error=errno;
        printf("program_dump_bytes=%zu errno=%d before_relocation=1\n",written,error);
        if (written!=sizeof(program)) rc=error ? -error:-EIO;
        errno=0;int closed=fclose(dump);error=errno;
        printf("program_dump_close=%d errno=%d\n",closed,error);
        if (closed && !rc) rc=error ? -error:-EIO;
        if (rc) return 1;
    }
    bool constructed=getenv("SGPU_SYNTH_DESCRIPTOR")!=NULL;
    if (!constructed && (rc=load_reference("SGPU_DESCRIPTOR_BO",descriptor))) return 1;
    struct sgpu_submit_request request={
        .program=program,.program_bytes=sizeof(program),
        .descriptor=constructed ? NULL:descriptor,.descriptor_bytes=constructed ? 0:sizeof(descriptor),
        .output_va=output_va,.program_va=program_va,.descriptor_va=descriptor_va,
        .input=value,.expected=expected,.target_index=target_index,.submit=submit,
        .skip_dispatch=getenv("SGPU_SKIP_DISPATCH")!=NULL,
        .split_metadata=split_metadata,.clear_original=clear_original,.log=stdout
    };
    struct sgpu_submit_result result;
    rc=sgpu_submit_run(&request,&result);
    printf("backend_rc=%d result_status=%d cs_called=%u cs_raw=%d cs_errno=%d wait_called=%u wait_raw=%d wait_errno=%d "
           "seqno=%" PRIu64 " fence=%u readback_valid=%u readback=0x%08x fd_closed=%u retirement_deferred=%u\n",
        rc,result.status,result.cs.called,result.cs.raw,result.cs.error,result.wait.called,result.wait.raw,
        result.wait.error,result.seqno,result.fence_completed,result.readback_valid,result.readback,
        result.fd_closed,result.retirement_deferred);
    return rc ? 1:0;
}
