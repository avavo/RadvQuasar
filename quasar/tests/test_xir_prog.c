#include "sgpu_xir_prog.h"
#include "sgpu_program.h"
#include "sgpu_shader.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Equivalence bridge: the compositional XIR path must produce byte-identical
 * programs to the legacy golden emitters for every case proven on hardware.
 * Until this runs clean on the build host, sgpu_xir_emit keeps its template
 * routing; the new encoder is additive and cannot break the harness. */
static uint32_t actual[16385], expected[16385];
static struct sgpu_xirp_resource binding;
static unsigned positives, negatives;

static struct sgpu_xirp_program lower_prog(enum sgpu_shader_input kind,
                                             uint32_t index, uint32_t constant)
{
    struct sgpu_shader_ir semantic;
    struct sgpu_xirp_program prog;
    memset(&semantic, 0, sizeof(semantic));
    semantic.add_constant = constant;
    semantic.output_index = 16;
    semantic.local_size[0] = 1;
    semantic.local_size[1] = 1;
    semantic.local_size[2] = 1;
    semantic.input_kind = kind;
    semantic.input_index = index;
    memset(&prog, 0x5a, sizeof(prog));
    if (sgpu_xirp_lower(&semantic, &prog)) prog.count = 0;
    return prog;
}

/* Golden emitters clear the whole 64KiB themselves, so the compositional
 * encoder must too. Poison the destination instead of zeroing it: a clean
 * buffer hid encode_push() leaving the literal form's last padding word
 * behind, which only surfaced on the SM-S926B (2026-09-19-xirp-gpu-01). */
static int compare_prog(struct sgpu_xirp_program *prog)
{
    unsigned i;
    memset(actual, 0xa5, sizeof(actual));
    if (sgpu_xirp_encode(prog, &binding, actual, sizeof(actual))) { fprintf(stderr, "encode FAILED\n"); fflush(stderr); return 1; }
    for (i = 0; i < SGPU_ADD_PROGRAM_BYTES / 4; i++) {
        if (actual[i] != expected[i]) {
            fprintf(stderr, "diff word[%u/0x%x]: xirp=0x%08x golden=0x%08x\n",
                    i, i * 4, actual[i], expected[i]);
            return 1;
        }
    }
    /* Trailing canary: the encoder must not write past the program image. */
    for (i = SGPU_ADD_PROGRAM_BYTES / 4; i < sizeof(actual) / sizeof(actual[0]); i++)
        if (actual[i] != 0xa5a5a5a5u) {
            fprintf(stderr, "overrun word[%u/0x%x]=0x%08x\n", i, i * 4, actual[i]);
            return 1;
        }
    positives++;
    return 0;
}

static int ssbo_case(uint32_t byte_offset, uint32_t constant)
{
    uint32_t index = byte_offset / 4;
    struct sgpu_xirp_program prog = lower_prog(SGPU_SHADER_INPUT_SSBO0, index, constant);
    int rc;
    fprintf(stderr, "ssbo enter off=0x%x idx=%u\n", byte_offset, index); fflush(stderr);
    if (!prog.count) return 1;
    for (;;) { fprintf(stderr, "lowered alive\n"); fflush(stderr); break; }
    memset(expected, 0, sizeof(expected));
    rc = sgpu_program_emit_ssbo_add_offset(expected, sizeof(expected), constant,
                                           byte_offset);
    if (rc) { fprintf(stderr, "golden FAIL off=0x%x const=%u\n", byte_offset, constant); return 1; }
    if (compare_prog(&prog)) { fprintf(stderr, "xirp FAIL off=0x%x const=%u\n",
                                       byte_offset, constant); return 1; }
    return 0;
}

static int push_case(uint32_t constant)
{
    struct sgpu_xirp_program prog = lower_prog(SGPU_SHADER_INPUT_PUSH, 0, constant);
    if (!prog.count) return 1;
    memset(expected, 0, sizeof(expected));
    if (sgpu_program_emit_add(expected, sizeof(expected), constant)) {
        fprintf(stderr, "golden FAIL const=0x%x\n", constant); return 1;
    }
    if (compare_prog(&prog)) { fprintf(stderr, "xirp FAIL const=0x%x\n", constant); return 1; }
    return 0;
}

static int reject(struct sgpu_xirp_program prog, struct sgpu_xirp_resource resource,
                  size_t bytes)
{
    /* Heap buffers: two full 64KiB images exceed comfortable stack frames. */
    static uint32_t *pool;
    uint32_t *saved, *buffer;
    int rc;
    if (!pool) pool = calloc(2 * 16385, 4);
    if (!pool) return 1;
    saved = pool; buffer = pool + 16385;
    memset(buffer, 0xa5, sizeof(uint32_t) * 16385);
    memcpy(saved, buffer, sizeof(uint32_t) * 16385);
    rc = sgpu_xirp_encode(&prog, &resource, buffer, bytes);
    if (!rc || memcmp(buffer, saved, sizeof(uint32_t) * 16385)) { rc = 1; }
    else { rc = 0; negatives++; }
    return rc;
}

int main(void)
{
    unsigned i;
    static const uint32_t form_a[] = {0, 4, 8, 12, 16, 60, 252, 256, 1020, 4092, 4096};
    static const uint32_t form_b[] = {0x1000, 0x1004, 0x1234, 0x2000, 0x7ff8, 0xfff8, 0xfffc};
    static const uint32_t constants[] = {1, 2, 64, 65, 66, 0x12345678, 0xffffffff};
    struct sgpu_xirp_program prog, shape_bad;
    struct sgpu_xirp_resource big, tagged;
    struct sgpu_shader_ir semantic;
    struct sgpu_xirp_program saved_prog;
    binding.bytes = 65536;
    for (i = 0; i < sizeof(form_a) / sizeof(form_a[0]); i++) {
        fprintf(stderr, "running form_a[%u]=0x%x\n", i, form_a[i]); fflush(stderr);
        if (ssbo_case(form_a[i], 1)) return 1;
    }
    if (ssbo_case(0, 2)) return 1;
    for (i = 0; i < sizeof(form_b) / sizeof(form_b[0]); i++) {
        fprintf(stderr, "running form_b[%u]=0x%x\n", i, form_b[i]); fflush(stderr);
        if (ssbo_case(form_b[i], 1)) return 1;
    }
    for (i = 0; i < sizeof(constants) / sizeof(constants[0]); i++) {
        fprintf(stderr, "running const[%u]=0x%x\n", i, constants[i]); fflush(stderr);
        if (push_case(constants[i])) return 1;
    }
    prog = lower_prog(SGPU_SHADER_INPUT_SSBO0, 16, 1);
    fprintf(stderr, "running negatives alias count=%u\n", prog.count); fflush(stderr);
    prog = lower_prog(SGPU_SHADER_INPUT_SSBO0, 16, 1);
    {
        char *probe = calloc(1, 8);
        if (!probe) { fprintf(stderr, "heap probe failed\n"); fflush(stderr); return 1; }
        fprintf(stderr, "heap probe ok\n"); fflush(stderr);
        free(probe);
    }
    if (reject(prog, binding, sizeof(actual))) return 1;
    prog = lower_prog(SGPU_SHADER_INPUT_SSBO0, 0x10008 / 4, 1);
    if (reject(prog, binding, sizeof(actual))) return 1;
    /* An SSBO add of 3 used to be refused, and a PUSH add of 63 with it.
     * Neither was a hardware limit: the domain was {1}, plus {2} over a load
     * at byte 0, because those were the only operands that had executed.
     *
     * An ACO constant sweep on this device (k = 0..100, one shader per value)
     * then showed v_add_nc_u32 taking 1..64 as the inline constant 0x80+k --
     * the same word this encoder already emitted -- and switching to a
     * trailing literal DWORD at 65 and above. Both forms were then run on the
     * SM-S926B, so the SSBO case moves from negative to positive: the refusal
     * was an evidence boundary, and the evidence now exists. */
    prog = lower_prog(SGPU_SHADER_INPUT_SSBO0, 0, 3);
    if (sgpu_xirp_encode(&prog, &binding, actual, sizeof(actual))) {
        fprintf(stderr, "ssbo add of 3 must now be accepted\n"); return 1;
    }
    positives++;
    /* The PUSH path is a *different* instruction: it adds with SOP2
     * s_add_u32 on the scalar unit, not VOP2 v_add_nc_u32. The sweep measured
     * the vector form only, so its result does not carry over -- 63 stays
     * refused here until the scalar form is swept too. Extending evidence from
     * one encoding to another is exactly the mistake this project avoids. */
    shape_bad = lower_prog(SGPU_SHADER_INPUT_PUSH, 0, 63);
    if (shape_bad.count != 4) { fprintf(stderr, "bad frozen\n"); fflush(stderr); return 1; }
    fprintf(stderr, "bad63 ready\n"); fflush(stderr);
    if (reject(shape_bad, binding, sizeof(actual))) return 1;
    fprintf(stderr, "bad63 ok\n"); fflush(stderr);
    fprintf(stderr, "calloc probe enter\n"); fflush(stderr);
    big = binding; big.bytes = 131072;
    prog = lower_prog(SGPU_SHADER_INPUT_SSBO0, 0, 1);
    if (reject(prog, big, sizeof(actual))) return 1;
    fprintf(stderr, "after big negatives=%u\n", negatives); fflush(stderr);
    tagged = binding; tagged.set = 1;
    if (reject(prog, tagged, sizeof(actual))) return 1;
    fprintf(stderr, "after tagged negatives=%u\n", negatives); fflush(stderr);
    shape_bad = prog;
    shape_bad.count = 3;
    if (reject(shape_bad, binding, sizeof(actual))) return 1;
    fprintf(stderr, "after count3 negatives=%u\n", negatives); fflush(stderr);
    shape_bad = prog; shape_bad.instr[1].src1 = 1;
    if (reject(shape_bad, binding, sizeof(actual))) return 1;
    fprintf(stderr, "after src1 negatives=%u\n", negatives); fflush(stderr);
    shape_bad = prog; shape_bad.instr[0].opcode = SGPU_XIRP_CONST;
    if (reject(shape_bad, binding, sizeof(actual))) return 1;
    fprintf(stderr, "after const negatives=%u\n", negatives); fflush(stderr);
    memset(&semantic, 0, sizeof(semantic));
    semantic.add_constant = 1;
    semantic.output_index = 16;
    semantic.local_size[0] = 1; semantic.local_size[1] = 1; semantic.local_size[2] = 1;
    semantic.input_kind = (enum sgpu_shader_input)99;
    saved_prog = prog;
    if (!sgpu_xirp_lower(&semantic, &prog) ||
        memcmp(&prog, &saved_prog, sizeof(prog))) return 1;
    negatives++;
    if (!sgpu_xirp_encode(NULL, &binding, actual, sizeof(actual)) ||
        !sgpu_xirp_encode(&prog, NULL, actual, sizeof(actual)) ||
        !sgpu_xirp_encode(&prog, &binding, NULL, sizeof(actual)) ||
        !sgpu_xirp_encode(&prog, &binding, actual, SGPU_ADD_PROGRAM_BYTES - 4) ||
        !sgpu_xirp_lower(NULL, &prog) || !sgpu_xirp_lower(&semantic, NULL)) return 1;
    negatives += 6;
    printf("xir_prog_unit=PASS positives=%u negatives=%u golden_equivalence=1 gpu_tested=0\n",
           positives, negatives);
    return 0;
}
