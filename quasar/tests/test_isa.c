#include "sgpu_isa.h"
#include "sgpu_program.h"
#include <stdio.h>
#include <string.h>

/* Host-only ISA test (no ADB/GPU): predicates, field encoders and emit
 * equivalence with the golden emitters for every hardware-proven case.
 * Anything unproven must fail closed with destination untouched. */
static uint32_t actual[16385], expected[16385], saved[16385];
static unsigned positives, negatives;

static int check_emit_equiv_push(uint32_t constant)
{
    struct sgpu_isa_request req;
    memset(&req, 0, sizeof(req));
    req.shape = SGPU_ISA_SHAPE_PUSH_ADD;
    req.add_constant = constant;
    memset(actual, 0, sizeof(actual));
    memset(expected, 0, sizeof(expected));
    if (sgpu_program_emit_add(expected, sizeof(expected), constant)) return 1;
    if (sgpu_isa_emit_program(&req, actual, sizeof(actual))) return 1;
    if (memcmp(actual, expected, sizeof(actual))) return 1;
    positives++;
    return 0;
}

static int check_emit_equiv_ssbo(uint32_t byte_offset, uint32_t constant,
                                 uint32_t resource)
{
    struct sgpu_isa_request req;
    memset(&req, 0, sizeof(req));
    req.shape = SGPU_ISA_SHAPE_SSBO_ADD;
    req.add_constant = constant;
    req.load_byte_offset = byte_offset;
    req.resource_bytes = resource;
    memset(actual, 0, sizeof(actual));
    memset(expected, 0, sizeof(expected));
    if (sgpu_program_emit_ssbo_add_resource(expected, sizeof(expected),
                                            constant, byte_offset, resource))
        return 1;
    if (sgpu_isa_emit_program(&req, actual, sizeof(actual))) return 1;
    if (memcmp(actual, expected, sizeof(actual))) return 1;
    positives++;
    return 0;
}

static int check_reject_emit(struct sgpu_isa_request req)
{
    memset(saved, 0xa5, sizeof(saved));
    memcpy(actual, saved, sizeof(actual));
    int rc = sgpu_isa_emit_program(&req, actual, sizeof(actual));
    if (!rc || memcmp(actual, saved, sizeof(actual))) return 1;
    negatives++;
    return 0;
}

int main(void)
{
    static const uint32_t form_a[] = {0, 4, 8, 12, 16, 60, 252, 256, 1020, 4092};
    static const uint32_t form_b[] = {0x1000, 0x1004, 0x1234, 0x2000, 0x7ff8, 0xfff8, 0xfffc};
    static const uint32_t push_consts[] = {1, 2, 64, 65, 66, 0x12345678, 0xffffffffu};
    unsigned i;
    uint32_t w[2];
    struct sgpu_isa_request req;

    for (i = 0; i < sizeof(form_a) / sizeof(form_a[0]); i++) {
        if (!sgpu_isa_load_offset_valid(form_a[i], 65536)) return 1;
        if (sgpu_isa_load_form(form_a[i]) != 1) return 1;
        if (check_emit_equiv_ssbo(form_a[i], 1, 65536)) return 1;
    }
    if (check_emit_equiv_ssbo(0, 2, 65536)) return 1;
    for (i = 0; i < sizeof(form_b) / sizeof(form_b[0]); i++) {
        if (!sgpu_isa_load_offset_valid(form_b[i], 65536)) return 1;
        if (sgpu_isa_load_form(form_b[i]) != 2) return 1;
        if (check_emit_equiv_ssbo(form_b[i], 1, 65536)) return 1;
    }
    for (i = 0; i < sizeof(push_consts) / sizeof(push_consts[0]); i++) {
        if (!sgpu_isa_add_constant_valid(push_consts[i], 0)) return 1;
        if (check_emit_equiv_push(push_consts[i])) return 1;
    }
    /* Field encoders match golden words. */
    if (sgpu_isa_encode_load_ssbo(0x40, w) || w[0] != 0xe0500040u) return 1;
    if (sgpu_isa_encode_load_ssbo(0x2000, w) || w[0] != 0x2000u) return 1;
    if (sgpu_isa_encode_add_imm_ssbo(1, w) || w[0] != 0x4a000081u) return 1;
    if (sgpu_isa_encode_add_imm_ssbo(2, w) || w[0] != 0x4a000082u) return 1;
    if (sgpu_isa_encode_add_imm_push(1, w) != 1 || w[0] != 0x80008102u) return 1;
    if (sgpu_isa_encode_add_imm_push(0x12345678u, w) != 2 ||
        w[0] != 0x8000ff02u || w[1] != 0x12345678u) return 1;
    sgpu_isa_encode_store_ssbo(w);
    if (w[0] != 0xe0684040u || w[1] != 0x80000000u) return 1;
    positives += 7;
    /* Fail-closed negatives, destination untouched. */
    if (!sgpu_isa_load_offset_valid(64, 65536)) negatives++;
    else return 1;
    if (!sgpu_isa_load_offset_valid(3, 65536)) negatives++;
    else return 1;
    if (sgpu_isa_encode_load_imm(0, w) == 0) return 1;
    negatives++;
    if (sgpu_isa_encode_add_imm_ssbo(3, w) == 0) return 1;
    negatives++;
    if (sgpu_isa_encode_add_imm_push(3, w) == 0) return 1;
    negatives++;
    memset(&req, 0, sizeof(req));
    req.shape = SGPU_ISA_SHAPE_SSBO_ADD;
    req.add_constant = 1;
    req.load_byte_offset = 64;
    req.resource_bytes = 65536;
    if (check_reject_emit(req)) return 1;
    req.load_byte_offset = 0;
    req.add_constant = 3;
    if (check_reject_emit(req)) return 1;
    req.load_byte_offset = 0x10008;
    req.add_constant = 1;
    if (check_reject_emit(req)) return 1;
    memset(&req, 0, sizeof(req));
    req.shape = SGPU_ISA_SHAPE_PUSH_ADD;
    req.add_constant = 63;
    if (check_reject_emit(req)) return 1;
    memset(&req, 0, sizeof(req));
    req.shape = (enum sgpu_isa_shape)99;
    if (check_reject_emit(req)) return 1;
    if (sgpu_isa_emit_program(NULL, actual, sizeof(actual)) == 0) return 1;
    if (sgpu_isa_emit_program(&req, NULL, sizeof(actual)) == 0) return 1;
    if (sgpu_isa_emit_program(&req, actual, SGPU_ISA_PROGRAM_BYTES - 4) == 0)
        return 1;
    negatives += 3;
    printf("isa_unit=PASS positives=%u negatives=%u golden_equivalence=1 gpu_tested=0\n",
           positives, negatives);
    return 0;
}
