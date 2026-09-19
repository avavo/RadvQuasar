/* Host coverage for the generalised XIR resource table.
 *
 * Two things are checked here and nothing else is claimed:
 *   1. A one-entry table is byte-identical to the golden emitters, so the
 *      generalisation cannot have moved any already proven case.
 *   2. The two-entry table produces exactly the words the decode predicts,
 *      and is refused without the explicit profile opt-in.
 * Whether the hardware accepts the two-entry program is a device question;
 * this file never claims it does.
 */
#include "sgpu_program.h"
#include "sgpu_shader.h"
#include "sgpu_xir_prog.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { WORDS = SGPU_ADD_PROGRAM_BYTES / 4 };
static uint32_t actual[WORDS + 1], expected[WORDS + 1];
static unsigned positives, negatives;

static struct sgpu_xirp_bindings table(unsigned count)
{
    struct sgpu_xirp_bindings b;
    unsigned i;
    memset(&b, 0, sizeof(b));
    for (i = 0; i < count; i++) {
        b.resource[i].set = 0;
        b.resource[i].binding = i;
        b.resource[i].bytes = SGPU_XIRP_PROFILE_RESOURCE_BYTES;
    }
    b.count = (uint8_t)count;
    return b;
}

/* Encoding must not depend on the destination's previous contents. */
static int encode(const struct sgpu_xirp_program *p, const struct sgpu_xirp_bindings *b,
                  const struct sgpu_xirp_profile *prof)
{
    memset(actual, 0xa5, sizeof(actual));
    return sgpu_xirp_encode_profile(p, b, prof, actual, SGPU_ADD_PROGRAM_BYTES);
}

static int reject(const struct sgpu_xirp_program *p, const struct sgpu_xirp_bindings *b,
                  const struct sgpu_xirp_profile *prof, const char *what)
{
    static uint32_t saved[WORDS + 1];
    int rc;
    memset(actual, 0xa5, sizeof(actual));
    memcpy(saved, actual, sizeof(saved));
    rc = sgpu_xirp_encode_profile(p, b, prof, actual, SGPU_ADD_PROGRAM_BYTES);
    if (!rc) { fprintf(stderr, "accepted but must reject: %s\n", what); return 1; }
    if (memcmp(actual, saved, sizeof(saved))) {
        fprintf(stderr, "destination touched on error: %s\n", what); return 1;
    }
    negatives++;
    return 0;
}

/* One resource must stay byte-identical to the golden template emitters. */
static int golden_case(uint32_t load_offset, uint32_t constant)
{
    struct sgpu_xirp_bindings b = table(1);
    struct sgpu_xirp_program p;
    unsigned i;
    if (sgpu_xirp_build(0, 0, load_offset, true, constant, 0, 0,
                        SGPU_XIRP_PROVEN_STORE_BYTE, &p)) return 1;
    memset(expected, 0, sizeof(expected));
    if (sgpu_program_emit_ssbo_add_offset(expected, SGPU_ADD_PROGRAM_BYTES, constant,
                                          load_offset)) return 1;
    if (encode(&p, &b, NULL)) { fprintf(stderr, "encode failed off=0x%x\n", load_offset); return 1; }
    for (i = 0; i < WORDS; i++)
        if (actual[i] != expected[i]) {
            fprintf(stderr, "one-resource diff word[%u/0x%x] new=0x%08x golden=0x%08x\n",
                    i, i * 4, actual[i], expected[i]);
            return 1;
        }
    if (actual[WORDS] != 0xa5a5a5a5u) { fprintf(stderr, "overrun\n"); return 1; }
    positives++;
    return 0;
}

/* Two resources: check the predicted words field by field, not a blob. */
static int two_case(uint32_t load_offset, int constant, uint32_t store_offset)
{
    struct sgpu_xirp_bindings b = table(2);
    struct sgpu_xirp_profile prof = {.store_byte_offset = true, .second_descriptor = true};
    struct sgpu_xirp_program p;
    const int has_add = constant >= 0;
    unsigned n = 0, i;
    if (sgpu_xirp_build(0, 0, load_offset, has_add, (uint32_t)(has_add ? constant : 0),
                        0, 1, store_offset, &p)) return 1;
    if (encode(&p, &b, &prof)) {
        fprintf(stderr, "two-resource encode failed off=0x%x store=0x%x\n",
                load_offset, store_offset);
        return 1;
    }
    memset(expected, 0, sizeof(expected));
    expected[n++] = 0xb080400a;                    /* s_version                        */
    expected[n++] = 0xbf840003;                    /* s_cbranch_scc0 +3                */
    expected[n++] = 0xbe804780;                    /* s_getpc_b64 s[0:1]               */
    expected[n++] = 0xbe800002;                    /* s_mov_b32 s0, s2                 */
    expected[n++] = 0xf4080100;                    /* s_load_dwordx4 s[4:7], s[0:1]    */
    expected[n++] = 0xf8000010;                    /*   ... table offset 0x10          */
    expected[n++] = 0xf4080000;                    /* s_load_dwordx4 s[0:3], s[0:1]    */
    expected[n++] = 0xf8000000;                    /*   ... table offset 0x00          */
    expected[n++] = 0xbf89fc07;                    /* s_waitcnt lgkmcnt(0)             */
    expected[n++] = 0xe0500000u | load_offset;     /* buffer_load_dword v0, s[0:3]     */
    expected[n++] = 0x80000000u;                   /*   ... srsrc slot 0               */
    expected[n++] = 0xbf8903f7;                    /* s_waitcnt vmcnt(0)               */
    if (has_add) expected[n++] = 0x4a000000u | (128u + (uint32_t)constant);
    expected[n++] = 0xe0684000u | store_offset;    /* buffer_store_dword v0, s[4:7]    */
    expected[n++] = 0x80010000u;                   /*   ... srsrc slot 1               */
    expected[n++] = 0xbfb00000;                    /* s_endpgm                         */
    for (i = 0; i < 64; i++) expected[n++] = 0xbf9f0000;
    expected[0x140 / 4] = 0x00040140;
    expected[0x144 / 4] = 0x00100001;
    expected[0x148 / 4] = 0;
    expected[0x14c / 4] = 0x0003dfac;
    for (i = 0; i < WORDS; i++)
        if (actual[i] != expected[i]) {
            fprintf(stderr, "two-resource diff word[%u/0x%x] got=0x%08x want=0x%08x\n",
                    i, i * 4, actual[i], expected[i]);
            return 1;
        }
    if (actual[WORDS] != 0xa5a5a5a5u) { fprintf(stderr, "overrun\n"); return 1; }
    positives++;
    return 0;
}

int main(void)
{
    static const uint32_t offsets[] = {0, 4, 8, 64, 252, 4092};
    struct sgpu_xirp_bindings one = table(1), two = table(2), bad;
    struct sgpu_xirp_profile all = {.store_byte_offset = true, .second_descriptor = true};
    struct sgpu_xirp_program p, q;
    unsigned i;

    /* 1. Generalisation preserves every proven single-resource case. */
    for (i = 0; i < sizeof(offsets) / sizeof(offsets[0]); i++) {
        if (offsets[i] == SGPU_XIRP_PROVEN_STORE_BYTE) continue;
        if (golden_case(offsets[i], 1)) return 1;
    }
    if (golden_case(0, 2)) return 1;

    /* 2. Two resources produce the predicted image, with and without ADD. */
    if (two_case(0, 1, SGPU_XIRP_PROVEN_STORE_BYTE)) return 1;
    if (two_case(0, -1, SGPU_XIRP_PROVEN_STORE_BYTE)) return 1;
    if (two_case(0, -1, 0)) return 1;
    if (two_case(0, 1, 0)) return 1;
    if (two_case(4, 1, SGPU_XIRP_PROVEN_STORE_BYTE)) return 1;
    if (two_case(64, 1, 0)) return 1;
    if (two_case(4092, 1, 4088)) return 1;

    /* 3. Fail closed without the explicit opt-in. */
    if (sgpu_xirp_build(0, 0, 0, true, 1, 0, 1, SGPU_XIRP_PROVEN_STORE_BYTE, &p)) return 1;
    if (reject(&p, &two, NULL, "slot 1 without profile")) return 1;
    {
        struct sgpu_xirp_profile only_store = {.store_byte_offset = true};
        if (reject(&p, &two, &only_store, "slot 1 with wrong opt-in")) return 1;
    }
    if (sgpu_xirp_build(0, 0, 0, true, 1, 0, 0, 128, &q)) return 1;
    if (reject(&q, &one, NULL, "store offset without profile")) return 1;
    {
        struct sgpu_xirp_profile only_desc = {.second_descriptor = true};
        if (reject(&q, &one, &only_desc, "store offset with wrong opt-in")) return 1;
    }

    /* 4. Resource-table domain. */
    bad = two; bad.count = 0;
    if (reject(&p, &bad, &all, "empty table")) return 1;
    bad = two; bad.count = SGPU_XIRP_MAX_RESOURCES + 1;
    if (reject(&p, &bad, &all, "table too large")) return 1;
    bad = two; bad.resource[1].binding = 0;
    if (reject(&p, &bad, &all, "duplicate (set,binding)")) return 1;
    bad = two; bad.resource[1].bytes = 131072;
    if (reject(&p, &bad, &all, "resource size outside profile")) return 1;
    if (reject(&p, &one, &all, "binding 1 not in table")) return 1;

    /* 5. Offset and shape domain, with every opt-in enabled. */
    if (sgpu_xirp_build(0, 0, 6, true, 1, 0, 1, 64, &q)) return 1;
    if (reject(&q, &two, &all, "unaligned load")) return 1;
    if (sgpu_xirp_build(0, 0, 0, true, 1, 0, 1, 66, &q)) return 1;
    if (reject(&q, &two, &all, "unaligned store")) return 1;
    if (sgpu_xirp_build(0, 0, 65536, true, 1, 0, 1, 64, &q)) return 1;
    if (reject(&q, &two, &all, "load past resource")) return 1;
    if (sgpu_xirp_build(0, 0, 0, true, 1, 0, 1, 65536, &q)) return 1;
    if (reject(&q, &two, &all, "store past resource")) return 1;
    if (sgpu_xirp_build(0, 0, 0, true, 3, 0, 1, 64, &q)) return 1;
    if (reject(&q, &two, &all, "unproven add constant")) return 1;
    if (sgpu_xirp_build(0, 0, 4, true, 2, 0, 1, 64, &q)) return 1;
    if (reject(&q, &two, &all, "+2 away from offset 0")) return 1;
    if (sgpu_xirp_build(0, 0, 64, true, 1, 0, 0, 64, &q)) return 1;
    if (reject(&q, &one, &all, "load aliases store in one resource")) return 1;
    /* The literal load form was only ever captured with a single resource. */
    if (sgpu_xirp_build(0, 0, 0x1000, true, 1, 0, 1, 64, &q)) return 1;
    if (reject(&q, &two, &all, "form B with two resources")) return 1;
    /* Store beyond the 12-bit MUBUF offset field has no encoding here. */
    if (sgpu_xirp_build(0, 0, 0, true, 1, 0, 1, 0x1000, &q)) return 1;
    if (reject(&q, &two, &all, "store offset past form A")) return 1;
    /* Shape: a bare END, and a store reading an undefined value. */
    q = p; q.count = 1; q.instr[0].opcode = SGPU_XIRP_END;
    if (reject(&q, &two, &all, "empty program")) return 1;
    q = p; q.instr[2].src0 = 1;
    if (reject(&q, &two, &all, "store reads the pre-ADD value")) return 1;
    q = p; q.instr[0].opcode = SGPU_XIRP_CONST;
    if (reject(&q, &two, &all, "CONST source")) return 1;

    /* 5b. The launch-value shape: no load, no ALU, store only. */
    {
        struct sgpu_xirp_profile full = {.store_byte_offset = true,
                                         .second_descriptor = true, .local_id_x = true};
        struct sgpu_xirp_profile no_id = {.store_byte_offset = true,
                                          .second_descriptor = true};
        unsigned n = 0;
        if (sgpu_xirp_build_local_id_x(0, 1, 0, &p)) return 1;
        if (encode(&p, &two, &full)) { fprintf(stderr, "local_id encode failed\n"); return 1; }
        memset(expected, 0, sizeof(expected));
        expected[n++] = 0xb080400a;  /* s_version                     */
        expected[n++] = 0xbf840003;  /* s_cbranch_scc0 +3             */
        expected[n++] = 0xbe804780;  /* s_getpc_b64 s[0:1]            */
        expected[n++] = 0xbe800002;  /* s_mov_b32 s0, s2              */
        expected[n++] = 0xf4080100;  /* s_load_dwordx4 s[4:7], +0x10  */
        expected[n++] = 0xf8000010;
        expected[n++] = 0xf4080000;  /* s_load_dwordx4 s[0:3], +0x00  */
        expected[n++] = 0xf8000000;
        expected[n++] = 0xbf89fc07;  /* s_waitcnt lgkmcnt(0)          */
        expected[n++] = 0xe0684000;  /* buffer_store_dword v0, s[4:7] */
        expected[n++] = 0x80010000;
        expected[n++] = 0xbfb00000;  /* s_endpgm                      */
        for (i = 0; i < 64; i++) expected[n++] = 0xbf9f0000;
        expected[0x140 / 4] = 0x00040140;
        expected[0x144 / 4] = 0x00100001;
        expected[0x148 / 4] = 0;
        expected[0x14c / 4] = 0x0003dfac;
        for (i = 0; i < WORDS; i++)
            if (actual[i] != expected[i]) {
                fprintf(stderr, "local_id diff word[%u/0x%x] got=0x%08x want=0x%08x\n",
                        i, i * 4, actual[i], expected[i]);
                return 1;
            }
        positives++;
        /* Refused without its own opt-in, even with every other flag set. */
        if (reject(&p, &two, &no_id, "local_id without opt-in")) return 1;
        if (reject(&p, &two, NULL, "local_id with no profile")) return 1;
        /* A launch value has no resource and no address of its own. */
        q = p; q.instr[0].byte_offset = 4;
        if (reject(&q, &two, &full, "local_id with a byte offset")) return 1;
        q = p; q.instr[0].binding = 1;
        if (reject(&q, &two, &full, "local_id bound to a resource")) return 1;
        q = p; q.instr[0].set = 1;
        if (reject(&q, &two, &full, "local_id with a descriptor set")) return 1;
        /* Nothing to add a constant to. */
        q = p;
        q.instr[2] = q.instr[1];
        q.instr[1].opcode = SGPU_XIRP_ADD;
        q.instr[1].dst = 2; q.instr[1].src0 = 1; q.instr[1].src1 = 0; q.instr[1].imm = 1;
        q.instr[2].src0 = 2;
        q.instr[3].opcode = SGPU_XIRP_END;
        q.count = 4;
        if (reject(&q, &two, &full, "ADD on a launch value")) return 1;
    }

    /* 5c. Literal materialisation: CONST -> STORE, no load, no ALU. */
    {
        struct sgpu_xirp_profile full = {.store_byte_offset = true,
                                         .second_descriptor = true, .const_value = true};
        struct sgpu_xirp_profile no_const = {.store_byte_offset = true,
                                             .second_descriptor = true, .local_id_x = true};
        static const uint32_t values[] = {0u, 1u, 0x12345678u, 0xffffffffu};
        unsigned v;
        for (v = 0; v < sizeof(values) / sizeof(values[0]); v++) {
            unsigned n = 0;
            if (sgpu_xirp_build_const(values[v], 0, 1, 64, &p)) return 1;
            if (encode(&p, &two, &full)) { fprintf(stderr, "const encode failed\n"); return 1; }
            memset(expected, 0, sizeof(expected));
            expected[n++] = 0xb080400a;  /* s_version                     */
            expected[n++] = 0xbf840003;  /* s_cbranch_scc0 +3             */
            expected[n++] = 0xbe804780;  /* s_getpc_b64 s[0:1]            */
            expected[n++] = 0xbe800002;  /* s_mov_b32 s0, s2              */
            expected[n++] = 0xf4080100;  /* s_load_dwordx4 s[4:7], +0x10  */
            expected[n++] = 0xf8000010;
            expected[n++] = 0xf4080000;  /* s_load_dwordx4 s[0:3], +0x00  */
            expected[n++] = 0xf8000000;
            expected[n++] = 0x7e0002ff;  /* v_mov_b32 v0, literal         */
            expected[n++] = values[v];
            expected[n++] = 0xbf89fc07;  /* s_waitcnt lgkmcnt(0)          */
            expected[n++] = 0xe0684040;  /* buffer_store_dword v0, s[4:7] */
            expected[n++] = 0x80010000;
            expected[n++] = 0xbfb00000;  /* s_endpgm                      */
            for (i = 0; i < 64; i++) expected[n++] = 0xbf9f0000;
            expected[0x140 / 4] = 0x00040140;
            expected[0x144 / 4] = 0x00100001;
            expected[0x148 / 4] = 0;
            expected[0x14c / 4] = 0x0003dfac;
            for (i = 0; i < WORDS; i++)
                if (actual[i] != expected[i]) {
                    fprintf(stderr, "const diff value=0x%08x word[%u/0x%x] got=0x%08x want=0x%08x\n",
                            values[v], i, i * 4, actual[i], expected[i]);
                    return 1;
                }
            positives++;
        }
        if (sgpu_xirp_build_const(7, 0, 1, 64, &p)) return 1;
        if (reject(&p, &two, &no_const, "const without its opt-in")) return 1;
        if (reject(&p, &two, NULL, "const with no profile")) return 1;
        q = p; q.instr[0].binding = 1;
        if (reject(&q, &two, &full, "const bound to a resource")) return 1;
        q = p; q.instr[0].byte_offset = 4;
        if (reject(&q, &two, &full, "const with a byte offset")) return 1;
        /* Folding an ADD onto a literal has no encoding here: constant-fold
         * it in the caller instead of emitting a second instruction. */
        q = p;
        q.instr[2] = q.instr[1];
        q.instr[1].opcode = SGPU_XIRP_ADD;
        q.instr[1].dst = 2; q.instr[1].src0 = 1; q.instr[1].src1 = 0; q.instr[1].imm = 1;
        q.instr[2].src0 = 2;
        q.instr[3].opcode = SGPU_XIRP_END;
        q.count = 4;
        if (reject(&q, &two, &full, "ADD on a literal")) return 1;
        if (!sgpu_xirp_build_const(1, 0, 1, 64, NULL)) return 1;
        negatives++;
    }

    /* 6. Argument checks. */
    if (!sgpu_xirp_encode_profile(NULL, &two, &all, actual, SGPU_ADD_PROGRAM_BYTES) ||
        !sgpu_xirp_encode_profile(&p, NULL, &all, actual, SGPU_ADD_PROGRAM_BYTES) ||
        !sgpu_xirp_encode_profile(&p, &two, &all, NULL, SGPU_ADD_PROGRAM_BYTES) ||
        !sgpu_xirp_encode_profile(&p, &two, &all, actual, SGPU_ADD_PROGRAM_BYTES - 4) ||
        !sgpu_xirp_build(0, 0, 0, true, 1, 0, 1, 64, NULL)) return 1;
    negatives += 5;

    /* 7. encode_bindings must equal encode_profile(NULL). */
    if (sgpu_xirp_build(0, 0, 0, true, 1, 0, 0, SGPU_XIRP_PROVEN_STORE_BYTE, &p)) return 1;
    if (encode(&p, &one, NULL)) return 1;
    memcpy(expected, actual, sizeof(expected));
    memset(actual, 0xa5, sizeof(actual));
    if (sgpu_xirp_encode_bindings(&p, &one, actual, SGPU_ADD_PROGRAM_BYTES)) return 1;
    if (memcmp(actual, expected, sizeof(uint32_t) * WORDS)) return 1;
    positives++;

    printf("xirp_multi_unit=PASS positives=%u negatives=%u golden_equivalence=1 gpu_tested=0\n",
           positives, negatives);
    return 0;
}
