#include "sgpu_xir_prog.h"
#include "sgpu_program.h"
#include "sgpu_shader.h"
#include <errno.h>
#include <stdbool.h>
#include <string.h>

/* Instruction selection + encoding for the compositional XIR.
 *
 * The SSBO path is no longer a patched template: it rebuilds the program
 * instruction by instruction from field-level emitters, and still reproduces
 * the captured single-resource image byte for byte (test_xir_prog,
 * test_xirp_multi, plus 2026-09-19-xirp-gpu-01 on the device).
 *
 * The words are decoded as GFX11/RDNA3 in isa/xclipse-940-decode.md, which
 * carries the field tables and the evidence for each one. The PUSH path below
 * is still a verbatim capture template; it has no compositional users yet.
 *
 * Domain, and what backs each part of it:
 *   prefix {b080400a,bf840003,be804780} = s_version / s_cbranch_scc0 /
 *     s_getpc_b64 s[0:1]; identical in every captured kernel. The getpc is
 *     what supplies the high half of the descriptor-table address.
 *   descriptor load: slot i at table offset i*16 into s[4i:4i+3]. Slots 0
 *     and 1 executed; slot 0 is emitted last because it clobbers s[0:1].
 *   buffer load form A (offset < 0x1000): MUBUF offset field. Offsets
 *     0/4/8/252/4092 executed.
 *   buffer load form B (offset >= 0x1000): verbatim capture, single resource
 *     only. Offsets 0x1000/0x1004/0xfffc/0x1fffc/0x20000/4/8 executed.
 *   v_add_nc_u32 immediate: inline constant 128+imm. Only +1, and +2 at load
 *     offset 0, have run; wider constants stay rejected.
 *   buffer store: MUBUF offset field plus srsrc slot select. Bytes 0 and 64
 *     executed, against slots 0 and 1.
 *   64x bf9f0000 padding and metadata @0x140..0x14c: identical across
 *     captures, and confirmed at two different instruction counts.
 */

/* PUSH shape proven by GPU execution; anything else stays -ENOTSUP. */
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

/* General SSBO shape walk: LOAD_SSBO -> [ADD] -> STORE_SSBO -> END, SSA
 * checked. Returns the STORE index, or -1. The ADD is optional so a pure
 * copy needs no separate code path. */
static int walk(const struct sgpu_xirp_program *p, bool *has_add, uint8_t *load_op)
{
    unsigned i;
    if (p->count < 3 || p->count > SGPU_XIRP_MAX_INSTRS) return -1;
    if (p->instr[0].opcode != SGPU_XIRP_LOAD_SSBO &&
        p->instr[0].opcode != SGPU_XIRP_LOAD_LOCAL_ID_X &&
        p->instr[0].opcode != SGPU_XIRP_CONST) return -1;
    if (p->instr[0].dst != 1 || p->instr[0].src0 || p->instr[0].src1) return -1;
    /* A launch-provided value and a literal both have no resource and no
     * address of their own. */
    if (p->instr[0].opcode != SGPU_XIRP_LOAD_SSBO &&
        (p->instr[0].set || p->instr[0].binding || p->instr[0].byte_offset)) return -1;
    if (p->instr[0].opcode == SGPU_XIRP_LOAD_LOCAL_ID_X && p->instr[0].imm) return -1;
    *load_op = p->instr[0].opcode;
    i = 1;
    *has_add = p->instr[i].opcode == SGPU_XIRP_ADD;
    if (*has_add) {
        if (p->instr[i].dst != 2 || p->instr[i].src0 != 1 || p->instr[i].src1) return -1;
        i++;
    }
    if (p->instr[i].opcode != SGPU_XIRP_STORE_SSBO) return -1;
    if (p->instr[i].src0 != (*has_add ? 2u : 1u) || p->instr[i].dst) return -1;
    if (i + 2u != p->count || p->instr[i + 1].opcode != SGPU_XIRP_END) return -1;
    return (int)i;
}

/* Resolve (set, binding) to a descriptor-table slot. Slot i sits at table
 * byte offset i * SGPU_XIRP_DESCRIPTOR_STRIDE and occupies SGPRs s[4i:4i+3]. */
static int resolve(const struct sgpu_xirp_bindings *b, uint32_t set, uint32_t binding)
{
    unsigned i;
    for (i = 0; i < b->count; i++)
        if (b->resource[i].set == set && b->resource[i].binding == binding) return (int)i;
    return -1;
}

static int bindings_valid(const struct sgpu_xirp_bindings *b)
{
    unsigned i, j;
    if (!b || !b->count || b->count > SGPU_XIRP_MAX_RESOURCES) return -EINVAL;
    for (i = 0; i < b->count; i++) {
        if (b->resource[i].bytes != SGPU_XIRP_PROFILE_RESOURCE_BYTES) return -ENOTSUP;
        for (j = 0; j < i; j++)
            if (b->resource[j].set == b->resource[i].set &&
                b->resource[j].binding == b->resource[i].binding) return -EINVAL;
    }
    return 0;
}

/* Field-level emitters. Encodings decoded in isa/xclipse-940-decode.md; each
 * one reproduces words the SM-S926B has executed for the already proven
 * operands, so the single-resource output stays byte-identical to golden. */

/* s_load_dwordx4 s[sdata:sdata+3], s[0:1], table_offset */
static unsigned emit_descriptor_load(uint32_t *out, unsigned n, unsigned sdata,
                                     uint32_t table_offset)
{
    out[n++] = 0xf4080000u | ((sdata & 0x7fu) << 6);
    out[n++] = 0xf8000000u | (table_offset & 0x1fffffu);
    return n;
}

/* buffer_load_dword v0, off, s[4*slot:4*slot+3], 0 offset:byte */
static unsigned emit_buffer_load(uint32_t *out, unsigned n, unsigned slot, uint32_t byte)
{
    out[n++] = 0xe0500000u | (byte & 0xfffu);
    out[n++] = 0x80000000u | ((slot & 0x1fu) << 16);
    return n;
}

/* buffer_store_dword v0, off, s[4*slot:4*slot+3], 0 offset:byte */
static unsigned emit_buffer_store(uint32_t *out, unsigned n, unsigned slot, uint32_t byte)
{
    out[n++] = 0xe0684000u | (byte & 0xfffu);
    out[n++] = 0x80000000u | ((slot & 0x1fu) << 16);
    return n;
}

/* v_mov_b32 v0, literal — VOP1 op 1, src0 255 selects the trailing DWORD.
 * The word 0x7e0002ff is not a new encoding: it is already executed by the
 * captured form-B load kernel, which uses it to materialise a byte offset. */
static unsigned emit_vmov_literal(uint32_t *out, unsigned n, uint32_t value)
{
    out[n++] = 0x7e0002ffu;
    out[n++] = value;
    return n;
}

/* v_add_nc_u32 v0, imm, v0 — VOP2 src0 inline constant, imm 0..64. */
static unsigned emit_vadd_imm(uint32_t *out, unsigned n, uint32_t imm)
{
    out[n++] = 0x4a000000u | (128u + imm);
    return n;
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

/* Compositional SSBO encoder over the resource table. Emits, in order:
 *   s_version / s_cbranch_scc0 / s_getpc_b64 s[0:1] / s_mov_b32 s0, s2
 *   descriptor loads, slots > 0 first (slot 0 overwrites the table pointer)
 *   s_waitcnt lgkmcnt(0) / buffer_load / s_waitcnt vmcnt(0) / [v_add] /
 *   buffer_store / s_endpgm / 64 padding words / metadata
 * With one resource this reproduces the captured form-A image byte for byte.
 */
static int encode_ssbo(const struct sgpu_xirp_program *p,
                       const struct sgpu_xirp_bindings *b,
                       const struct sgpu_xirp_profile *prof, uint32_t *out)
{
    bool has_add = false;
    uint8_t load_op = 0;
    const int si = walk(p, &has_add, &load_op);
    if (si < 0) return -ENOTSUP;
    const bool from_buffer = load_op == SGPU_XIRP_LOAD_SSBO;
    const bool from_const = load_op == SGPU_XIRP_CONST;
    const struct sgpu_xirp_instr *ld = &p->instr[0], *st = &p->instr[si];
    const int ss = resolve(b, st->set, st->binding);
    const int ls = from_buffer ? resolve(b, ld->set, ld->binding) : ss;
    if (ls < 0 || ss < 0) return -EINVAL;
    const uint32_t load_off = ld->byte_offset, store_off = st->byte_offset;
    if ((load_off & 3) || (store_off & 3)) return -EINVAL;
    if (store_off + 4 > b->resource[ss].bytes) return -EINVAL;
    if (from_buffer && load_off + 4 > b->resource[ls].bytes) return -EINVAL;
    if (!from_buffer) {
        /* No buffer load, so no ALU source to fold a constant into either. */
        if (has_add) return -ENOTSUP;
        if (from_const ? !(prof && prof->const_value)
                       : !(prof && prof->local_id_x)) return -ENOTSUP;
    }
    /* ADD domain: only +1 anywhere, and +2 at load offset 0, ever executed. */
    if (has_add) {
        const uint32_t c = p->instr[1].imm;
        if (c != 1 && !(c == 2 && load_off == 0)) return -ENOTSUP;
    }
    /* Aliasing load and store inside one resource is a separate opt-in
     * experiment owned by the legacy emitter. */
    if (from_buffer && ls == ss && load_off == store_off) return -ENOTSUP;
    /* Not yet executed: store offsets other than byte 64, and slot 1. */
    if (store_off != SGPU_XIRP_PROVEN_STORE_BYTE && !(prof && prof->store_byte_offset))
        return -ENOTSUP;
    if (store_off >= SGPU_XIRP_FORM_A_LIMIT) return -ENOTSUP;
    if ((ls || ss) && !(prof && prof->second_descriptor)) return -ENOTSUP;

    if (from_buffer && load_off >= SGPU_XIRP_FORM_A_LIMIT) {
        /* Literal load form, reproduced verbatim from the capture. It has
         * only ever been observed with one resource and +1, so it is not
         * generalised over slots here. */
        static const uint32_t shape_b[] = {
            0xb080400a, 0xbf840003, 0xbe804780, 0xbe800002,
            0xf4080000, 0xf8000000, 0x7e0002ff, 0, 0xbf89fc07, 0xe0500000,
            0x80400000, 0xbf8903f7, 0x4a000081, 0xe0684040, 0x80000000, 0xbfb00000
        };
        if (b->count != 1 || ls || ss || !has_add || p->instr[1].imm != 1 ||
            store_off != SGPU_XIRP_PROVEN_STORE_BYTE) return -ENOTSUP;
        memset(out, 0, SGPU_ADD_PROGRAM_BYTES);
        for (unsigned i = 0; i < sizeof(shape_b) / sizeof(shape_b[0]); i++)
            out[i] = shape_b[i];
        out[0x1c / 4] = load_off;
        finish(out, sizeof(shape_b) / sizeof(shape_b[0]));
        return 0;
    }

    memset(out, 0, SGPU_ADD_PROGRAM_BYTES);
    unsigned n = 0;
    out[n++] = 0xb080400a; /* s_version 0x400a          */
    out[n++] = 0xbf840003; /* s_cbranch_scc0 +3         */
    out[n++] = 0xbe804780; /* s_getpc_b64 s[0:1]        */
    out[n++] = 0xbe800002; /* s_mov_b32 s0, s2          */
    for (unsigned slot = b->count; slot-- > 1;)
        n = emit_descriptor_load(out, n, slot * 4, slot * SGPU_XIRP_DESCRIPTOR_STRIDE);
    n = emit_descriptor_load(out, n, 0, 0);
    /* v_mov_b32 v0, literal. Placed before the wait exactly as the captured
     * form-B kernel places it; that capture is where this word comes from. */
    if (from_const) n = emit_vmov_literal(out, n, ld->imm);
    out[n++] = 0xbf89fc07; /* s_waitcnt lgkmcnt(0)      */
    if (from_buffer) {
        n = emit_buffer_load(out, n, (unsigned)ls, load_off);
        out[n++] = 0xbf8903f7; /* s_waitcnt vmcnt(0)    */
        if (has_add) n = emit_vadd_imm(out, n, p->instr[1].imm);
    }
    /* Otherwise v0 still holds what wave launch put there; nothing to emit
     * and nothing to wait for. */
    n = emit_buffer_store(out, n, (unsigned)ss, store_off);
    out[n++] = 0xbfb00000; /* s_endpgm                  */
    finish(out, n);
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

int sgpu_xirp_build(uint32_t load_set, uint32_t load_binding, uint32_t load_offset,
                    bool has_add, uint32_t add_constant,
                    uint32_t store_set, uint32_t store_binding, uint32_t store_offset,
                    struct sgpu_xirp_program *out)
{
    struct sgpu_xirp_program p;
    unsigned n = 0;
    if (!out) return -EINVAL;
    memset(&p, 0, sizeof(p));
    p.instr[n].opcode = SGPU_XIRP_LOAD_SSBO;
    p.instr[n].dst = 1;
    p.instr[n].set = load_set;
    p.instr[n].binding = load_binding;
    p.instr[n].byte_offset = load_offset;
    n++;
    if (has_add) {
        p.instr[n].opcode = SGPU_XIRP_ADD;
        p.instr[n].dst = 2;
        p.instr[n].src0 = 1;
        p.instr[n].imm = add_constant;
        n++;
    }
    p.instr[n].opcode = SGPU_XIRP_STORE_SSBO;
    p.instr[n].src0 = has_add ? 2 : 1;
    p.instr[n].set = store_set;
    p.instr[n].binding = store_binding;
    p.instr[n].byte_offset = store_offset;
    n++;
    p.instr[n].opcode = SGPU_XIRP_END;
    n++;
    p.count = (uint8_t)n;
    *out = p;
    return 0;
}

int sgpu_xirp_build_const(uint32_t value, uint32_t store_set, uint32_t store_binding,
                          uint32_t store_offset, struct sgpu_xirp_program *out)
{
    struct sgpu_xirp_program p;
    if (!out) return -EINVAL;
    memset(&p, 0, sizeof(p));
    p.instr[0].opcode = SGPU_XIRP_CONST;
    p.instr[0].dst = 1;
    p.instr[0].imm = value;
    p.instr[1].opcode = SGPU_XIRP_STORE_SSBO;
    p.instr[1].src0 = 1;
    p.instr[1].set = store_set;
    p.instr[1].binding = store_binding;
    p.instr[1].byte_offset = store_offset;
    p.instr[2].opcode = SGPU_XIRP_END;
    p.count = 3;
    *out = p;
    return 0;
}

int sgpu_xirp_build_local_id_x(uint32_t store_set, uint32_t store_binding,
                               uint32_t store_offset, struct sgpu_xirp_program *out)
{
    struct sgpu_xirp_program p;
    if (!out) return -EINVAL;
    memset(&p, 0, sizeof(p));
    p.instr[0].opcode = SGPU_XIRP_LOAD_LOCAL_ID_X;
    p.instr[0].dst = 1;
    p.instr[1].opcode = SGPU_XIRP_STORE_SSBO;
    p.instr[1].src0 = 1;
    p.instr[1].set = store_set;
    p.instr[1].binding = store_binding;
    p.instr[1].byte_offset = store_offset;
    p.instr[2].opcode = SGPU_XIRP_END;
    p.count = 3;
    *out = p;
    return 0;
}

int sgpu_xirp_encode_profile(const struct sgpu_xirp_program *program,
                             const struct sgpu_xirp_bindings *bindings,
                             const struct sgpu_xirp_profile *profile,
                             uint32_t *destination, size_t bytes)
{
    int rc;
    if (!program || !bindings || !destination || bytes < SGPU_ADD_PROGRAM_BYTES) return -EINVAL;
    if ((rc = bindings_valid(bindings))) return rc;
    if (!shape(program, SGPU_XIRP_LOAD_PUSH)) {
        /* PUSH reads user data, not a buffer, so it has no load resource and
         * is defined only for the single proven output binding. */
        if (program->instr[0].byte_offset) return -EINVAL;
        if (bindings->count != 1 || bindings->resource[0].set ||
            bindings->resource[0].binding) return -ENOTSUP;
        if (program->instr[2].set || program->instr[2].binding ||
            program->instr[2].byte_offset != SGPU_XIRP_PROVEN_STORE_BYTE) return -ENOTSUP;
        return encode_push(program, destination);
    }
    return encode_ssbo(program, bindings, profile, destination);
}

int sgpu_xirp_encode_bindings(const struct sgpu_xirp_program *program,
                              const struct sgpu_xirp_bindings *bindings,
                              uint32_t *destination, size_t bytes)
{
    return sgpu_xirp_encode_profile(program, bindings, NULL, destination, bytes);
}

int sgpu_xirp_encode(const struct sgpu_xirp_program *program,
                     const struct sgpu_xirp_resource *resource,
                     uint32_t *destination, size_t bytes)
{
    struct sgpu_xirp_bindings bindings;
    if (!program || !resource || !destination || bytes < SGPU_ADD_PROGRAM_BYTES) return -EINVAL;
    /* Legacy contract preserved verbatim: exactly set0/binding0 at 64KiB,
     * so every existing caller and regression keeps its behaviour. */
    if (resource->set || resource->binding ||
        resource->bytes != SGPU_XIRP_PROFILE_RESOURCE_BYTES) return -ENOTSUP;
    memset(&bindings, 0, sizeof(bindings));
    bindings.resource[0] = *resource;
    bindings.count = 1;
    return sgpu_xirp_encode_profile(program, &bindings, NULL, destination, bytes);
}

void sgpu_xirp_dump_bindings(const struct sgpu_xirp_program *program,
                             const struct sgpu_xirp_bindings *bindings, FILE *log)
{
    static const char *names[] = {"?", "const", "load_push", "load_ssbo", "add",
                                  "store_ssbo", "end", "local_id_x"};
    unsigned i;
    if (!program || !bindings || !log) return;
    fprintf(log, "XCLIPSE_XIR_PROG resources=%u count=%u\n",
            bindings->count, program->count);
    for (i = 0; i < bindings->count && i < SGPU_XIRP_MAX_RESOURCES; i++)
        fprintf(log, "  resource[%u] slot=%u table_offset=0x%x set=%u binding=%u bytes=%u\n",
                i, i, i * SGPU_XIRP_DESCRIPTOR_STRIDE, bindings->resource[i].set,
                bindings->resource[i].binding, bindings->resource[i].bytes);
    for (i = 0; i < program->count; i++) {
        const struct sgpu_xirp_instr *in = &program->instr[i];
        const char *name = in->opcode >= 1 && in->opcode <= SGPU_XIRP_OPCODE_LAST ?
            names[in->opcode] : "?";
        fprintf(log, "  [%u] %s dst=%u src0=%u src1=%u imm=0x%08x set=%u binding=%u off=0x%x\n",
                i, name, in->dst, in->src0, in->src1, in->imm, in->set, in->binding,
                in->byte_offset);
    }
}

void sgpu_xirp_dump(const struct sgpu_xirp_program *program,
                    const struct sgpu_xirp_resource *resource, FILE *log)
{
    static const char *names[] = {"?", "const", "load_push", "load_ssbo", "add",
                                  "store_ssbo", "end", "local_id_x"};
    unsigned i;
    if (!program || !resource || !log) return;
    fprintf(log, "XCLIPSE_XIR_PROG resource=set%u.binding%u bytes=%u count=%u\n",
            resource->set, resource->binding, resource->bytes, program->count);
    for (i = 0; i < program->count; i++) {
        const struct sgpu_xirp_instr *in = &program->instr[i];
        const char *name = in->opcode >= 1 && in->opcode <= SGPU_XIRP_OPCODE_LAST ?
            names[in->opcode] : "?";
        fprintf(log, "  [%u] %s dst=%u src0=%u src1=%u imm=0x%08x set=%u binding=%u off=0x%x\n",
                i, name, in->dst, in->src0, in->src1, in->imm, in->set, in->binding,
                in->byte_offset);
    }
}
