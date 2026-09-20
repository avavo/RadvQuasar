#include "sgpu_xir_prog.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "CHECK failed line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static void op(struct sgpu_xirp_program *p, unsigned i, uint8_t opcode,
               uint8_t dst, uint8_t src0, uint8_t src1)
{
    p->instr[i].opcode = opcode;
    p->instr[i].dst = dst;
    p->instr[i].src0 = src0;
    p->instr[i].src1 = src1;
}

int main(void)
{
    struct sgpu_xirp_program p;
    struct sgpu_xirp_allocation a, saved;
    unsigned positives = 0, negatives = 0;
    int rc;

    /* One value. */
    memset(&p, 0, sizeof(p));
    op(&p, 0, SGPU_XIRP_CONST, 1, 0, 0);
    op(&p, 1, SGPU_XIRP_STORE_SSBO, 0, 1, 0);
    op(&p, 2, SGPU_XIRP_END, 0, 0, 0);
    p.count = 3;
    CHECK(sgpu_xirp_allocate(&p, 4, &a) == 0);
    CHECK(a.physical[1] == 0 && a.num_vgprs == 1);
    positives++;

    /* Two overlapping values; the ADD destination reuses a dying source. */
    memset(&p, 0, sizeof(p));
    op(&p, 0, SGPU_XIRP_CONST, 1, 0, 0);
    op(&p, 1, SGPU_XIRP_CONST, 2, 0, 0);
    op(&p, 2, SGPU_XIRP_ADD, 3, 1, 2);
    op(&p, 3, SGPU_XIRP_STORE_SSBO, 0, 3, 0);
    op(&p, 4, SGPU_XIRP_END, 0, 0, 0);
    p.count = 5;
    CHECK(sgpu_xirp_allocate(&p, 4, &a) == 0);
    CHECK(a.physical[1] == 0 && a.physical[2] == 1);
    CHECK(a.physical[3] == 0 && a.num_vgprs == 2);
    positives++;

    /* Three simultaneously live values and subsequent reuse. */
    memset(&p, 0, sizeof(p));
    op(&p, 0, SGPU_XIRP_CONST, 1, 0, 0);
    op(&p, 1, SGPU_XIRP_CONST, 2, 0, 0);
    op(&p, 2, SGPU_XIRP_CONST, 3, 0, 0);
    op(&p, 3, SGPU_XIRP_ADD, 4, 1, 2);
    op(&p, 4, SGPU_XIRP_ADD, 5, 4, 3);
    op(&p, 5, SGPU_XIRP_STORE_SSBO, 0, 5, 0);
    op(&p, 6, SGPU_XIRP_END, 0, 0, 0);
    p.count = 7;
    CHECK(sgpu_xirp_allocate(&p, 4, &a) == 0);
    CHECK(a.physical[1] == 0 && a.physical[2] == 1 && a.physical[3] == 2);
    CHECK(a.num_vgprs == 3);
    positives++;

    /* Spilling is intentionally unsupported and must not mutate output. */
    memset(&a, 0xa5, sizeof(a));
    saved = a;
    rc = sgpu_xirp_allocate(&p, 2, &a);
    CHECK(rc == -ENOTSUP && memcmp(&a, &saved, sizeof(a)) == 0);
    negatives++;

    /* Disjoint lifetimes reuse v0. */
    memset(&p, 0, sizeof(p));
    op(&p, 0, SGPU_XIRP_CONST, 1, 0, 0);
    op(&p, 1, SGPU_XIRP_STORE_SSBO, 0, 1, 0);
    op(&p, 2, SGPU_XIRP_CONST, 2, 0, 0);
    op(&p, 3, SGPU_XIRP_STORE_SSBO, 0, 2, 0);
    op(&p, 4, SGPU_XIRP_END, 0, 0, 0);
    p.count = 5;
    CHECK(sgpu_xirp_allocate(&p, 4, &a) == 0);
    CHECK(a.physical[1] == 0 && a.physical[2] == 0 && a.num_vgprs == 1);
    positives++;

    /* The launch input is explicitly pre-coloured, not an implicit scratch. */
    memset(&p, 0, sizeof(p));
    op(&p, 0, SGPU_XIRP_LOAD_LOCAL_ID_X, 1, 0, 0);
    op(&p, 1, SGPU_XIRP_CONST, 2, 0, 0);
    op(&p, 2, SGPU_XIRP_ADD, 3, 1, 2);
    op(&p, 3, SGPU_XIRP_STORE_SSBO, 0, 3, 0);
    op(&p, 4, SGPU_XIRP_END, 0, 0, 0);
    p.count = 5;
    CHECK(sgpu_xirp_allocate(&p, 4, &a) == 0);
    CHECK(a.physical[1] == 0 && a.physical[2] == 1 && a.num_vgprs == 2);
    positives++;

    /* Address is a normal value: lane-add puts it in v0 and data in v1;
     * lane-index keeps data in v0 and therefore puts the address in v1. */
    CHECK(sgpu_xirp_build_lane_add(0, 0, 1, 0, 1, &p) == 0);
    CHECK(sgpu_xirp_allocate(&p, 4, &a) == 0);
    CHECK(a.physical[2] == 0 && a.physical[3] == 1 && a.physical[4] == 1);
    CHECK(sgpu_xirp_build_lane_index(0, 1, &p) == 0);
    CHECK(sgpu_xirp_allocate(&p, 4, &a) == 0);
    CHECK(a.physical[SGPU_XIRP_VALUE_MAIN] == 0);
    CHECK(a.physical[SGPU_XIRP_VALUE_ADDR] == 1);
    CHECK(sgpu_xirp_build_lane_add_xy8(0, 0, 1, 0, 1, &p) == 0);
    CHECK(sgpu_xirp_allocate(&p, 4, &a) == 0);
    CHECK(a.physical[1] == 0 && a.physical[2] == 1 && a.physical[3] == 0 &&
          a.physical[4] == 1 && a.physical[5] == 1 && a.num_vgprs == 2);
    positives += 3;

    /* Malformed SSA is a domain error, also without touching output. */
    CHECK(sgpu_xirp_build_lane_index(0, 1, &p) == 0);
    p.instr[1].src0 = SGPU_XIRP_VALUE_ADDR;
    memset(&a, 0xa5, sizeof(a));
    saved = a;
    CHECK(sgpu_xirp_allocate(&p, 4, &a) == -EINVAL);
    CHECK(memcmp(&a, &saved, sizeof(a)) == 0);
    negatives++;

    printf("xirp_ra_unit=PASS positives=%u negatives=%u spill=UNSUPPORTED address_fixed_v1=0\n",
           positives, negatives);
    return 0;
}
