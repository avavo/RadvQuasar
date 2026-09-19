#include "sgpu_xir_prog.h"
#include "sgpu_program.h"
#include "sgpu_shader.h"
#include <errno.h>
#include <stdbool.h>
#include <string.h>

/* Instruction selection + encoding for the compositional XIR.
 * Not a frozen program template: the two captured kernel shapes are rebuilt
 * per opcode, parameterizing only the byte-offset field(s) and the constant.
 * Every non-parameterized word is preserved verbatim from captures without
 * assigning AMD/GFX opcode semantics.
 *
 * Evidence and confidence per field:
 *   prefix {b080400a,bf840003,be804780}: identical in every captured
 *     arithmetic kernel. High confidence (5+ captures). Semantics: unknown.
 *   ADD reg+imm compact {1:0x80008102,2:0x80008202,64:0x8000c002}: GPU-proven
 *     with readback. High confidence for these three values. Field meaning: unknown.
 *   ADD reg+imm literal 0x8000ff02 + DWORD: Samsung 0x12345678 capture differs
 *     from +66 only by the literal. High confidence for >=65. Past cases ran.
 *   SSBO load form A (offset < 0x1000): word @0x1c = 0xe0500000|offset.
 *     Offsets 0,4,8,252,4092/4096 executed. High confidence.
 *   SSBO load form B (offset >= 0x1000): literal word @0x1c = offset plus
 *     fixed sequence {7e0002ff,...,80400000,...}. Offsets 0x1000/0x1004/
 *     0xfffc/0x1fffc/0x20000/0x20004/0x20008 executed. High confidence, shape.
 *   ADD selector 0x4a000081/0x4a000082 (@0x28 A, @0x30 B): +1 and +2 at offset
 *     0 only proven; +1 elsewhere.
 *   SSBO store (e0684040 sequence): only ever observed targeting byte 64;
 *     never varied, stays fixed. Medium confidence.
 *   suffix, 64x bf9f0000 padding, metadata @0x140..0x14c: identical across
 *     captures. High confidence.
 */

/* Shape proven by GPU execution; anything else stays -ENOTSUP. */
static int shape(const struct sgpu_xirp_program *p, uint8_t load_op)
{
    if (p->count != 4 || p->instr[0].opcode != load_op || p->instr[1].opcode != SGPU_XIRP_ADD ||
        p->instr[2].opcode != SGPU_XIRP_STORE_SSBO || p->instr[3].opcode != SGPU_XIRP_END)
        return -1;
    if (p->instr[0].dst != 1 || p->instr[1].dst != 2 || p->instr[1].src0 != 1 ||
        p->instr[1].src1 || p->instr[2].src0 != 2 || p->instr[0].set || p->instr[0].binding ||
        p->instr[2].set || p->instr[2].binding)
        return -1;
    return 0;
}

static void finish(uint32_t *out, unsigned n)
{
    unsigned i;
    for (i = 0; i < 64; i++) out[n++] = 0xbf9f0000;
    out[0x140 / 4] = 0x00040140;
    out[0x144 / 4] = 0x00100001;
    out[0x148 / 4] = 0;
    out[0x14c / 4] = 0x0003dfac;
}

/* ADD reg+imm: compact encoding for the three proven constants, full-width
 * literal form for >=65. Other constants have no evidence: reject without
 * touching the destination (fail-closed golden equivalence). */
static bool add_imm_valid(uint32_t imm)
{
    return imm == 1 || imm == 2 || imm == 64 || imm >= 65;
}

static unsigned emit_add_imm(uint32_t *out, unsigned n, uint32_t imm, bool *ok)
{
    switch (imm) {
    case 1:  out[n++] = 0x80008102; return n;
    case 2:  out[n++] = 0x80008202; return n;
    case 64: out[n++] = 0x8000c002; return n;
    default:
        if (imm < 65) { *ok = false; return n; }
        out[n++] = 0x8000ff02;
        out[n++] = imm;
        return n;
    }
}

static int encode_push(const struct sgpu_xirp_program *p, uint32_t *out)
{
    static const uint32_t suffix[] = {
        0xbe820003, 0xbe830001, 0xf4080101, 0xf8000000, 0x7e000200,
        0xbf89fc07, 0xe0684040, 0x80010000, 0xbfb00000
    };
    bool ok = true;
    unsigned n = 0;
    if (!add_imm_valid(p->instr[1].imm)) return -ENOTSUP;
    /* The golden emitter clears the whole program BO first; without this the
     * compact form left the literal form's last padding word at 0x134 behind
     * on a reused buffer. Found by 2026-09-19-xirp-gpu-01 on the SM-S926B. */
    memset(out, 0, SGPU_ADD_PROGRAM_BYTES);
    out[n++] = 0xb080400a;
    out[n++] = 0xbf840003;
    out[n++] = 0xbe804780;
    n = emit_add_imm(out, n, p->instr[1].imm, &ok);
    if (!ok) return -ENOTSUP;
    for (unsigned i = 0; i < sizeof(suffix) / sizeof(suffix[0]); i++)
        out[n++] = suffix[i];
    finish(out, n);
    return 0;
}

static int encode_ssbo(const struct sgpu_xirp_program *p,
                       const struct sgpu_xirp_resource *r, uint32_t *out)
{
    const uint32_t offset = p->instr[0].byte_offset;
    const uint32_t constant = p->instr[1].imm;
    if (constant != 1 && !(constant == 2 && offset == 0)) return -ENOTSUP;
    if (offset >= r->bytes || (offset & 3)) return -EINVAL;
    if (p->instr[2].byte_offset != 64) return -ENOTSUP;
    if (offset == p->instr[2].byte_offset) return -ENOTSUP;
    memset(out, 0, SGPU_ADD_PROGRAM_BYTES);
    if (offset < 0x1000) {
        static const uint32_t shape_a[] = {
            0xb080400a, 0xbf840003, 0xbe804780, 0xbe800002,
            0xf4080000, 0xf8000000, 0xbf89fc07, 0, 0x80000000,
            0xbf8903f7, 0, 0xe0684040, 0x80000000, 0xbfb00000
        };
        for (unsigned i = 0; i < sizeof(shape_a) / sizeof(shape_a[0]); i++)
            out[i] = shape_a[i];
        out[0x1c / 4] = 0xe0500000 | offset;
        out[0x28 / 4] = constant == 1 ? 0x4a000081 : 0x4a000082;
        finish(out, sizeof(shape_a) / sizeof(shape_a[0]));
        return 0;
    }
    static const uint32_t shape_b[] = {
        0xb080400a, 0xbf840003, 0xbe804780, 0xbe800002,
        0xf4080000, 0xf8000000, 0x7e0002ff, 0, 0xbf89fc07, 0xe0500000,
        0x80400000, 0xbf8903f7, 0x4a000081, 0xe0684040, 0x80000000, 0xbfb00000
    };
    for (unsigned i = 0; i < sizeof(shape_b) / sizeof(shape_b[0]); i++)
        out[i] = shape_b[i];
    out[0x1c / 4] = offset;
    finish(out, sizeof(shape_b) / sizeof(shape_b[0]));
    return 0;
}

int sgpu_xirp_lower(const struct sgpu_shader_ir *semantic, struct sgpu_xirp_program *out)
{
    if (!semantic || !out) return -EINVAL;
    struct sgpu_xirp_program p;
    memset(&p, 0, sizeof(p));
    p.count = 4;
    p.instr[1].opcode = SGPU_XIRP_ADD;
    p.instr[1].dst = 2;
    p.instr[1].src0 = 1;
    p.instr[1].imm = semantic->add_constant;
    p.instr[2].opcode = SGPU_XIRP_STORE_SSBO;
    p.instr[2].src0 = 2;
    p.instr[2].byte_offset = 64;
    p.instr[3].opcode = SGPU_XIRP_END;
    switch (semantic->input_kind) {
    case SGPU_SHADER_INPUT_PUSH:
        p.instr[0].opcode = SGPU_XIRP_LOAD_PUSH;
        p.instr[0].dst = 1;
        break;
    case SGPU_SHADER_INPUT_SSBO0:
        p.instr[0].opcode = SGPU_XIRP_LOAD_SSBO;
        p.instr[0].dst = 1;
        p.instr[0].byte_offset = semantic->input_index * 4;
        break;
    default:
        return -ENOTSUP;
    }
    *out = p;
    return 0;
}

int sgpu_xirp_encode(const struct sgpu_xirp_program *program,
                     const struct sgpu_xirp_resource *resource,
                     uint32_t *destination, size_t bytes)
{
    if (!program || !resource || !destination || bytes < SGPU_ADD_PROGRAM_BYTES) return -EINVAL;
    if (resource->set || resource->binding || resource->bytes != 65536) return -ENOTSUP;
    if (!shape(program, SGPU_XIRP_LOAD_PUSH)) {
        if (program->instr[0].byte_offset) return -EINVAL;
        return encode_push(program, destination);
    }
    if (shape(program, SGPU_XIRP_LOAD_SSBO)) return -ENOTSUP;
    if (program->instr[0].byte_offset >= resource->bytes) return -EINVAL;
    return encode_ssbo(program, resource, destination);
}

void sgpu_xirp_dump(const struct sgpu_xirp_program *program,
                    const struct sgpu_xirp_resource *resource, FILE *log)
{
    static const char *names[] = {"?", "const", "load_push", "load_ssbo", "add",
                                  "store_ssbo", "end"};
    unsigned i;
    if (!program || !resource || !log) return;
    fprintf(log, "XCLIPSE_XIR_PROG resource=set%u.binding%u bytes=%u count=%u\n",
            resource->set, resource->binding, resource->bytes, program->count);
    for (i = 0; i < program->count; i++) {
        const struct sgpu_xirp_instr *in = &program->instr[i];
        const char *name = in->opcode >= 1 && in->opcode <= SGPU_XIRP_END ?
            names[in->opcode] : "?";
        fprintf(log, "  [%u] %s dst=%u src0=%u src1=%u imm=0x%08x set=%u binding=%u off=0x%x\n",
                i, name, in->dst, in->src0, in->src1, in->imm, in->set, in->binding,
                in->byte_offset);
    }
}
