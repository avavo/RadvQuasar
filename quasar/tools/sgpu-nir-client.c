#include "sgpu_nir.h"
#include "sgpu_program.h"
#include "sgpu_xir.h"
#ifdef __ANDROID__
#include "sgpu_submit.h"
#endif
#include <errno.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    bool emit_program = argc == 4 && !strcmp(argv[2], "--emit-program");
    bool external_reference = argc == 4 &&
        (!strcmp(argv[2], "--submit-reference") || !strcmp(argv[2], "--compare-reference"));
    if (argc < 2 || argc > 4 || (argc == 4 && !external_reference && !emit_program) ||
        (argc == 3 && strcmp(argv[2], "--submit") && strcmp(argv[2], "--nir-only"))) {
        fprintf(stderr, "usage: sgpu-nir-client shader.spv [--submit|--nir-only|--submit-reference reference.spv|--compare-reference reference.spv|--emit-program new.bin]\n");
        return 2;
    }
#ifndef __ANDROID__
    if ((argc == 3 && !strcmp(argv[2], "--submit")) ||
        (external_reference && !strcmp(argv[2], "--submit-reference"))) {
        fputs("host build cannot submit\n", stderr); return 2;
    }
#endif
    uint32_t words[16384], program[16384], old_program[16384];
    FILE *f = fopen(argv[1], "rb");
    if (!f) { printf("open_errno=%d\n", errno); return 1; }
    size_t bytes = fread(words, 1, sizeof(words), f);
    bool bad = ferror(f) || fgetc(f) != EOF;
    if (fclose(f) || bad) return 1;
    struct nir_shader *nir = NULL;
    int rc = sgpu_nir_frontend(words, bytes, &nir, stdout);
    printf("nir_frontend_rc=%d gpu_opened=0\n", rc);
    if (rc) return 1;
    struct sgpu_shader_ir ir = {0}, old_ir = {0};
    rc = sgpu_nir_lower(nir, &ir, stdout);
    sgpu_nir_destroy(nir);
    printf("nir_lower_rc=%d gpu_opened=0\n", rc);
    if (rc) return 1;
    struct sgpu_xir xir;
    const struct sgpu_xir_resource resource={.set=0,.binding=0,.bytes=65536};
    rc=sgpu_xir_lower(&ir,&xir);
    printf("xir_lower_rc=%d gpu_opened=0\n",rc);
    if (rc) return 1;
    sgpu_xir_dump(&xir,&resource,stdout);
    bool ssbo = xir.input == SGPU_XIR_SSBO_U32;
    rc = sgpu_xir_emit(&xir,&resource,program,sizeof(program));
    if (rc) { printf("emitter_rc=%d\n", rc); return 1; }
    uint64_t checksum = UINT64_C(14695981039346656037);
    const unsigned char *program_bytes = (const unsigned char *)program;
    for (size_t i = 0; i < sizeof(program); i++)
        checksum = (checksum ^ program_bytes[i]) * UINT64_C(1099511628211);
    printf("program_fnv1a64=%016" PRIx64 " bytes=%zu\n", checksum, sizeof(program));
    /* Differential check only: the old parser has no role in NIR lowering. */
    int old_rc = sgpu_shader_parse_spirv(words, bytes, &old_ir);
    printf("primary_legacy_rc=%d gpu_opened=0\n", old_rc);
    if (external_reference) {
        /* Independent, caller-selected SPIR-V oracle. Never native code input. */
        f = fopen(argv[3], "rb");
        if (!f) { printf("reference_open_errno=%d\n", errno); return 1; }
        bytes = fread(words, 1, sizeof(words), f);
        bad = ferror(f) || fgetc(f) != EOF;
        if (fclose(f) || bad) return 1;
        old_ir = (struct sgpu_shader_ir){0};
        old_rc = sgpu_shader_parse_spirv(words, bytes, &old_ir);
        printf("external_reference_legacy_rc=%d gpu_opened=0\n", old_rc);
    }
    bool same = !old_rc && !memcmp(&ir, &old_ir, sizeof(ir)) &&
        !sgpu_program_emit_add(old_program, sizeof(old_program), old_ir.add_constant) &&
        !memcmp(program, old_program, sizeof(program));
    printf("old_frontend_rc=%d equivalent_ir_and_program=%u native_capture_files_opened=0\n",
           old_rc, same);
    /* SSBO and push use different calling conventions/programs. Compare their
     * observable semantics only against an explicitly supplied legacy shader. */
    bool semantic_reference=false;
    if (ssbo && external_reference && !old_rc) {
        struct sgpu_shader_ir expected_ir=ir;
        expected_ir.input_kind=SGPU_SHADER_INPUT_PUSH;
        expected_ir.input_index=0;
        semantic_reference=!memcmp(&expected_ir,&old_ir,sizeof(old_ir)) &&
            !sgpu_program_emit_add(old_program,sizeof(old_program),old_ir.add_constant);
        printf("semantic_reference=%s mode=ssbo_vs_push programs_identical=0 gpu_opened=0\n",
               semantic_reference ? "PASS":"FAIL");
    }
    bool nir_only = emit_program || (argc == 3 && !strcmp(argv[2], "--nir-only"));
    if (!same && !semantic_reference && (!nir_only || !old_rc)) return 1;
    printf("frontend_compare=%s GPU_execution_tested=0\n",
           same ? "PASS" : semantic_reference ? "SEMANTIC_REFERENCE" : "UNAVAILABLE_LEGACY_REJECTED");
    printf("nir_compile=PASS add_constant=0x%08x\n", ir.add_constant);
    if (emit_program) {
        f = fopen(argv[3], "wbx");
        if (!f) { printf("exclusive_output_errno=%d\n", errno); return 1; }
        size_t written = fwrite(program, 1, sizeof(program), f);
        int write_error = ferror(f) ? errno : 0;
        int close_rc = fclose(f);
        int close_error = close_rc ? errno : 0;
        printf("program_export bytes=%zu write_errno=%d close_raw=%d close_errno=%d gpu_opened=0\n",
               written, write_error, close_rc, close_error);
        return written == sizeof(program) && !write_error && !close_rc ? 0 : 1;
    }
#ifdef __ANDROID__
    if ((argc == 3 && !strcmp(argv[2], "--submit")) ||
        (external_reference && !strcmp(argv[2], "--submit-reference"))) {
        const uint32_t inputs[] = {0x13579bdf, 0x2468ace0, UINT32_MAX, 0x13579bdf};
        uint32_t new_results[4] = {0};
        /* NIR and legacy each use the same API with fresh contexts/BOs. */
        for (unsigned path = 0; path < 2; path++) {
            for (unsigned test = 0; test < 4; test++) {
                struct sgpu_submit_request request = {
                    .program=path ? old_program : program, .program_bytes=sizeof(program),
                    .output_va=0x300080000ULL, .program_va=0x100240000ULL,
                    .descriptor_va=0x100050000ULL, .target_index=xir.store.byte_offset/4,
                    .input=inputs[test], .expected=inputs[test] + ir.add_constant,
                    .submit=true, .skip_dispatch=test == 3, .log=stdout,
                    .ssbo_read=ssbo && path==0,
                    /* Diagnostic seed API still uses DWORD indices; convert
                     * only at this boundary, after XIR validation/emission. */
                    .ssbo_input_index=ssbo && path==0 ? xir.load.byte_offset/4:0,
                    .output_bytes=resource.bytes,
                };
                struct sgpu_submit_result result;
                printf("NIR_TEST path=%s case=%u input=%08x expected=%08x control=%u\n",
                       path ? "legacy" : "nir", test, request.input,
                       request.expected, request.skip_dispatch);
                rc = sgpu_submit_run(&request, &result);
                bool pass = !rc && result.cs.called && result.cs.raw == 0 &&
                    result.wait.called && result.wait.raw == 0 && result.fence_completed &&
                    result.readback_valid && !result.bad_guards &&
                    result.before.state_valid && result.after.state_valid &&
                    result.before.state2_valid && result.after.state2_valid &&
                    result.before.faults_valid && result.after.faults_valid &&
                    !result.after.hangs && !result.after.reset && !result.after.fault_count &&
                    !result.after.flags && !result.after.state2_flags &&
                    result.changed_words == (test == 3 ? 0u : 1u) &&
                    result.memory_effect_verified == (test != 3);
                if (!path) new_results[test] = result.readback;
                else pass = pass && new_results[test] == result.readback;
                printf("NIR_TEST_RESULT path=%u case=%u rc=%d pass=%u readback=%08x fence=%u\n",
                       path, test, rc, pass, result.readback, result.fence_completed);
                if (!pass) return 1; /* Do not continue after a failed submit. */
            }
        }
        puts("nir_gpu_comparison=PASS");
    }
#endif
    return 0;
}
