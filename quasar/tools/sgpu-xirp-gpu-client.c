/* Objective 1: run the compositional XIR -> own ISA encoder path on the GPU.
 *
 * Until now sgpu_xirp_encode() was only proven on the host against the golden
 * emitters (xir_prog_unit). This client closes that gap: for every case it
 *   1. builds the semantic IR,
 *   2. lowers it to the compositional XIR program,
 *   3. encodes it with the own ISA encoder,
 *   4. compares the result byte for byte against the golden emitter,
 *   5. submits exactly those encoder bytes to the SM-S926B and checks
 *      fence + readback + guards.
 * A host-only match is reported separately from the GPU result: "golden=" and
 * "gpu=" never collapse into one verdict.
 */
#include "sgpu_program.h"
#include "sgpu_shader.h"
#include "sgpu_submit.h"
#include "sgpu_xir_prog.h"
#include <errno.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { WORDS = SGPU_ADD_PROGRAM_BYTES / 4 };

struct kase {
    const char *name;
    enum sgpu_shader_input kind;
    uint32_t constant;
    uint32_t index;   /* dword index of the SSBO load; unused for PUSH */
    bool control;     /* negative control: no dispatch, memory must not move */
    bool wrap;        /* force the uint32 wrap seed instead of the argument */
};

static const struct kase cases[] = {
    {"push_add1",      SGPU_SHADER_INPUT_PUSH,  1u,         0, false, false},
    {"push_add2",      SGPU_SHADER_INPUT_PUSH,  2u,         0, false, false},
    {"push_add64",     SGPU_SHADER_INPUT_PUSH,  64u,        0, false, false},
    {"push_add65",     SGPU_SHADER_INPUT_PUSH,  65u,        0, false, false},
    {"push_add66",     SGPU_SHADER_INPUT_PUSH,  66u,        0, false, false},
    {"push_literal",   SGPU_SHADER_INPUT_PUSH,  0x12345678u,0, false, false},
    {"push_wrap",      SGPU_SHADER_INPUT_PUSH,  1u,         0, false, true},
    {"push_control",   SGPU_SHADER_INPUT_PUSH,  1u,         0, true,  false},
    {"ssbo0_add1",     SGPU_SHADER_INPUT_SSBO0, 1u,         0, false, false},
    {"ssbo0_add2",     SGPU_SHADER_INPUT_SSBO0, 2u,         0, false, false},
    {"ssbo1_add1",     SGPU_SHADER_INPUT_SSBO0, 1u,         1, false, false},
    {"ssbo2_add1",     SGPU_SHADER_INPUT_SSBO0, 1u,         2, false, false},
    {"ssbo0_wrap",     SGPU_SHADER_INPUT_SSBO0, 1u,         0, false, true},
    {"ssbo0_control",  SGPU_SHADER_INPUT_SSBO0, 1u,         0, true,  false},
};

/* Stable content hash so the device log can be diffed against the host run. */
static uint64_t digest(const uint32_t *words)
{
    uint64_t h = 1469598103934665603ull;
    for (unsigned i = 0; i < WORDS; i++)
        for (unsigned b = 0; b < 4; b++) {
            h ^= (words[i] >> (b * 8)) & 0xffu;
            h *= 1099511628211ull;
        }
    return h;
}

static int golden(const struct kase *c, uint32_t *out)
{
    if (c->kind == SGPU_SHADER_INPUT_PUSH)
        return sgpu_program_emit_add(out, SGPU_ADD_PROGRAM_BYTES, c->constant);
    return sgpu_program_emit_ssbo_add_index(out, SGPU_ADD_PROGRAM_BYTES,
                                            c->constant, c->index);
}

/* Fail-closed checks repeated on the device, so the negative domain is proven
 * by the same binary that produced the positive programs. */
static bool rejects(void)
{
    struct sgpu_xirp_program p;
    struct sgpu_xirp_resource r = {0, 0, 65536};
    uint32_t scratch[WORDS];
    struct sgpu_shader_ir ir = {.add_constant = 1, .output_index = 16,
                                .local_size = {1, 1, 1},
                                .input_kind = SGPU_SHADER_INPUT_SSBO0,
                                .input_index = 0};
    unsigned bad = 0;
    if (sgpu_xirp_lower(&ir, &p)) return false;
    /* Unproven ADD constant on the SSBO path. */
    p.instr[1].imm = 3;
    if (sgpu_xirp_encode(&p, &r, scratch, sizeof(scratch)) != -ENOTSUP) bad++;
    /* CONST without a preceding load has no captured encoding. */
    if (sgpu_xirp_lower(&ir, &p)) return false;
    p.instr[0].opcode = SGPU_XIRP_CONST;
    if (sgpu_xirp_encode(&p, &r, scratch, sizeof(scratch)) != -ENOTSUP) bad++;
    /* Store offset other than the only proven slot. */
    if (sgpu_xirp_lower(&ir, &p)) return false;
    p.instr[2].byte_offset = 128;
    if (sgpu_xirp_encode(&p, &r, scratch, sizeof(scratch)) != -ENOTSUP) bad++;
    /* Load aliasing the store slot. */
    if (sgpu_xirp_lower(&ir, &p)) return false;
    p.instr[0].byte_offset = 64;
    if (sgpu_xirp_encode(&p, &r, scratch, sizeof(scratch)) != -ENOTSUP) bad++;
    /* Unaligned load offset. */
    if (sgpu_xirp_lower(&ir, &p)) return false;
    p.instr[0].byte_offset = 6;
    if (sgpu_xirp_encode(&p, &r, scratch, sizeof(scratch)) != -EINVAL) bad++;
    /* Load past the bound resource. */
    if (sgpu_xirp_lower(&ir, &p)) return false;
    p.instr[0].byte_offset = 65536;
    if (sgpu_xirp_encode(&p, &r, scratch, sizeof(scratch)) != -EINVAL) bad++;
    /* Resource contract outside the declared profile. */
    if (sgpu_xirp_lower(&ir, &p)) return false;
    r.binding = 1;
    if (sgpu_xirp_encode(&p, &r, scratch, sizeof(scratch)) != -ENOTSUP) bad++;
    r.binding = 0;
    r.bytes = 131072;
    if (sgpu_xirp_encode(&p, &r, scratch, sizeof(scratch)) != -ENOTSUP) bad++;
    printf("xirp_fail_closed=%s violations=%u checks=8\n", bad ? "FAIL" : "PASS", bad);
    return bad == 0;
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc != 2) return 2;
    errno = 0;
    char *end = NULL;
    unsigned long parsed = strtoul(argv[1], &end, 0);
    if (errno || !end || *end || parsed > UINT32_MAX) return 2;
    const uint32_t seed = (uint32_t)parsed;
    if (!rejects()) return 1;

    unsigned passed = 0, failed = 0, gpu_passed = 0;
    for (unsigned k = 0; k < sizeof(cases) / sizeof(cases[0]); k++) {
        const struct kase *c = &cases[k];
        struct sgpu_shader_ir ir = {.add_constant = c->constant, .output_index = 16,
                                    .local_size = {1, 1, 1}, .input_kind = c->kind,
                                    .input_index = c->index};
        struct sgpu_xirp_program program;
        struct sgpu_xirp_resource resource = {0, 0, 65536};
        static uint32_t encoded[WORDS], reference[WORDS];
        int rc = sgpu_xirp_lower(&ir, &program);
        if (rc) { printf("case=%s stage=lower rc=%d\n", c->name, rc); failed++; continue; }
        rc = sgpu_xirp_encode(&program, &resource, encoded, sizeof(encoded));
        if (rc) { printf("case=%s stage=encode rc=%d\n", c->name, rc); failed++; continue; }
        rc = golden(c, reference);
        if (rc) { printf("case=%s stage=golden rc=%d\n", c->name, rc); failed++; continue; }
        unsigned diff = 0;
        for (unsigned i = 0; i < WORDS; i++)
            if (encoded[i] != reference[i]) {
                if (diff < 4)
                    printf("case=%s golden_diff offset=0x%x encoder=0x%08x golden=0x%08x\n",
                           c->name, i * 4, encoded[i], reference[i]);
                diff++;
            }
        sgpu_xirp_dump(&program, &resource, stdout);
        printf("case=%s golden=%s diff_words=%u digest=0x%016" PRIx64
               " w0c=0x%08x w10=0x%08x w1c=0x%08x w28=0x%08x\n",
               c->name, diff ? "FAIL" : "PASS", diff, digest(encoded),
               encoded[0x0c / 4], encoded[0x10 / 4], encoded[0x1c / 4], encoded[0x28 / 4]);
        if (diff) { failed++; continue; }

        const bool ssbo = c->kind == SGPU_SHADER_INPUT_SSBO0;
        const uint32_t input = c->wrap ? 0xffffffffu : seed;
        const uint32_t expected = input + c->constant;
        struct sgpu_submit_request request = {
            .program = encoded, .program_bytes = sizeof(encoded),
            .output_va = 0x300080000ull, .program_va = 0x100240000ull,
            .descriptor_va = 0x100050000ull,
            .input = input, .expected = expected, .target_index = 16,
            .submit = true, .skip_dispatch = c->control, .log = stdout,
            .ssbo_read = ssbo, .ssbo_input_index = ssbo ? c->index : 0u,
        };
        struct sgpu_submit_result result;
        rc = sgpu_submit_run(&request, &result);
        const bool pass = !rc && result.prepared && result.cs.called && !result.cs.raw &&
            !result.cs.error && result.wait.called && !result.wait.raw && !result.wait.error &&
            !result.wait_status && result.fence_completed && result.readback_valid &&
            !result.bad_guards && result.fd_closed &&
            result.changed_words == (c->control ? 0u : 1u) &&
            result.memory_effect_verified == !c->control &&
            (c->control || result.readback == expected) &&
            result.after.state_valid && result.after.state2_valid && result.after.faults_valid &&
            !result.after.hangs && !result.after.reset && !result.after.flags &&
            !result.after.state2_flags && !result.after.fault_count;
        printf("case=%s gpu=%s rc=%d input=0x%08x expected=0x%08x readback=0x%08x"
               " changed=%u guards=%u control=%u fence=%u faults=%u\n",
               c->name, pass ? "PASS" : "FAIL", rc, input, expected, result.readback,
               result.changed_words, result.bad_guards, c->control, result.fence_completed,
               result.after.fault_count);
        if (pass) { passed++; gpu_passed++; } else failed++;
    }
    printf("xirp_gpu_summary cases=%zu gpu_pass=%u fail=%u\n",
           sizeof(cases) / sizeof(cases[0]), gpu_passed, failed);
    if (failed || !passed) return 1;
    puts("xirp_gpu=PASS");
    return 0;
}
