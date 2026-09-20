#include "sgpu_program.h"
#include "sgpu_xir_prog.h"
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL line=%d: %s\n", __LINE__, #x); return 1; } } while (0)

static unsigned count_word(const uint32_t *words, uint32_t needle)
{
    unsigned count = 0;
    for (unsigned i = 0; i < SGPU_ADD_PROGRAM_BYTES / 4; i++)
        if (words[i] == needle) count++;
    return count;
}

int main(void)
{
    const struct sgpu_xirp_bindings bindings = {
        .resource = {{0, 0, 65536}, {0, 1, 65536}, {0, 2, 65536}}, .count = 3};
    const struct sgpu_xirp_profile profile = {
        .store_byte_offset = true, .second_descriptor = true,
        .alu_vop2 = true, .alu_vop1 = true, .compare_select = true,
        .scale_address = true, .vaddr_addressing = true,
        .workgroup_id_x = true};
    struct sgpu_xirp_program p;
    uint32_t words[SGPU_ADD_PROGRAM_BYTES / 4];
    unsigned positives = 0, negatives = 0;

    /* VOP1: B[16] = ~A[0]. The dying input and destination intentionally
     * share v0, reproducing the measured field values without a move. */
    memset(&p, 0, sizeof(p));
    p.instr[0] = (struct sgpu_xirp_instr){.opcode=SGPU_XIRP_LOAD_SSBO, .dst=1,
                                          .set=0, .binding=0};
    p.instr[1] = (struct sgpu_xirp_instr){.opcode=SGPU_XIRP_NOT, .dst=2, .src0=1};
    p.instr[2] = (struct sgpu_xirp_instr){.opcode=SGPU_XIRP_STORE_SSBO, .src0=2,
                                          .set=0, .binding=1, .byte_offset=64};
    p.instr[3] = (struct sgpu_xirp_instr){.opcode=SGPU_XIRP_END};
    p.count = 4;
    CHECK(sgpu_xirp_encode_profile(&p, &bindings, &profile, words, sizeof(words)) == 0);
    CHECK(count_word(words, 0x7e006f00u) == 1); /* v_not_b32 v0, v0 */
    positives++;

    /* TGID.x is copied from the measured launch SGPR s3 before descriptor
     * loads overwrite s[0:3].  The value then participates in ordinary RA:
     * C[group] = group + 1. */
    memset(&p, 0, sizeof(p));
    p.instr[0] = (struct sgpu_xirp_instr){.opcode=SGPU_XIRP_LOAD_WORKGROUP_ID_X,
                                          .dst=1};
    p.instr[1] = (struct sgpu_xirp_instr){.opcode=SGPU_XIRP_ADD,
                                          .dst=2, .src0=1, .imm=1};
    p.instr[2] = (struct sgpu_xirp_instr){.opcode=SGPU_XIRP_SCALE,
                                          .dst=3, .src0=1, .imm=4};
    p.instr[3] = (struct sgpu_xirp_instr){.opcode=SGPU_XIRP_STORE_SSBO,
                                          .src0=2, .src1=3,
                                          .set=0, .binding=2};
    p.instr[4] = (struct sgpu_xirp_instr){.opcode=SGPU_XIRP_END};
    p.count = 5;
    CHECK(sgpu_xirp_encode_profile(&p, &bindings, &profile, words, sizeof(words)) == 0);
    CHECK(count_word(words, 0x7e000203u) == 1); /* v_mov_b32 v0, s3 */
    positives++;

    {
        struct sgpu_xirp_profile missing = profile;
        missing.workgroup_id_x = false;
        CHECK(sgpu_xirp_encode_profile(&p, &bindings, &missing, words, sizeof(words)) == -ENOTSUP);
        negatives++;
    }

    /* VOPC + VCC select: C[16] = A[0] < B[0] ? B[0] : A[0]. */
    memset(&p, 0, sizeof(p));
    p.instr[0] = (struct sgpu_xirp_instr){.opcode=SGPU_XIRP_LOAD_SSBO, .dst=1,
                                          .set=0, .binding=0};
    p.instr[1] = (struct sgpu_xirp_instr){.opcode=SGPU_XIRP_LOAD_SSBO, .dst=2,
                                          .set=0, .binding=1};
    p.instr[2] = (struct sgpu_xirp_instr){.opcode=SGPU_XIRP_CMP_ULT, .dst=3,
                                          .src0=1, .src1=2};
    p.instr[3] = (struct sgpu_xirp_instr){.opcode=SGPU_XIRP_SELECT, .dst=4,
                                          .src0=3, .src1=1, .src2=2};
    p.instr[4] = (struct sgpu_xirp_instr){.opcode=SGPU_XIRP_STORE_SSBO, .src0=4,
                                          .set=0, .binding=2, .byte_offset=64};
    p.instr[5] = (struct sgpu_xirp_instr){.opcode=SGPU_XIRP_END};
    p.count = 6;
    CHECK(sgpu_xirp_encode_profile(&p, &bindings, &profile, words, sizeof(words)) == 0);
    CHECK(count_word(words, 0x7c920300u) == 1); /* v_cmp_lt_u32 vcc,v0,v1 */
    CHECK(count_word(words, 0x02000300u) == 1); /* v_cndmask v0,v0,v1,vcc */
    positives++;

    {
        struct sgpu_xirp_profile missing = profile;
        missing.compare_select = false;
        CHECK(sgpu_xirp_encode_profile(&p, &bindings, &missing, words, sizeof(words)) == -ENOTSUP);
        negatives++;
    }
    /* A second compare would overwrite a still-live VCC predicate. */
    p.instr[3] = p.instr[2];
    p.instr[3].dst = 4;
    p.instr[4] = (struct sgpu_xirp_instr){.opcode=SGPU_XIRP_END};
    p.count = 5;
    CHECK(sgpu_xirp_encode_profile(&p, &bindings, &profile, words, sizeof(words)) == -ENOTSUP);
    negatives++;

    printf("xirp_formats_unit=PASS positives=%u negatives=%u vop1=1 vopc_vcc=1 tgid_x=1\n",
           positives, negatives);
    return 0;
}
