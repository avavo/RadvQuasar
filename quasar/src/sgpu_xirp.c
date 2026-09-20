#include "sgpu_xir_prog.h"
#include "sgpu_config.h"
#include "sgpu_program.h"
#include "sgpu_shader.h"
#include <errno.h>
#include <stdbool.h>
#include <string.h>

static bool ranges_overlap(uint8_t a0, uint8_t a1, uint8_t b0, uint8_t b1)
{
    /* A value whose last use is instruction N may share its register with
     * the destination written by instruction N: all operands are read before
     * the destination is committed.  An unused definition still occupies
     * its instruction, hence the one-instruction interval. */
    if (a1 == a0) a1++;
    if (b1 == b0) b1++;
    return a0 < b1 && b0 < a1;
}

int sgpu_xirp_allocate(const struct sgpu_xirp_program *program,
                       uint8_t max_vgprs,
                       struct sgpu_xirp_allocation *out)
{
    struct sgpu_xirp_allocation a;
    bool defined[SGPU_XIRP_MAX_VALUE_ID + 1u] = {false};
    bool fixed[SGPU_XIRP_MAX_VALUE_ID + 1u] = {false};
    unsigned i, v, other;

    if (!program || !out || !max_vgprs || max_vgprs > SGPU_XIRP_MAX_VGPRS ||
        !program->count || program->count > SGPU_XIRP_MAX_INSTRS)
        return -EINVAL;
    memset(&a, 0xff, sizeof(a));
    a.num_vgprs = 0;

    /* Build SSA live ranges and reject a use before its single definition. */
    for (i = 0; i < program->count; i++) {
        const struct sgpu_xirp_instr *in = &program->instr[i];
        uint8_t uses[2] = {0, 0};
        unsigned use_count = 0;
        bool has_dst = false;

        switch (in->opcode) {
        case SGPU_XIRP_CONST:
        case SGPU_XIRP_LOAD_PUSH:
        case SGPU_XIRP_LOAD_SSBO:
        case SGPU_XIRP_LOAD_LOCAL_ID_X:
            has_dst = true;
            if (in->opcode == SGPU_XIRP_LOAD_SSBO && in->src1)
                uses[use_count++] = in->src1;
            break;
        case SGPU_XIRP_ADD:
            has_dst = true;
            uses[use_count++] = in->src0;
            if (in->src1) uses[use_count++] = in->src1;
            break;
        case SGPU_XIRP_SCALE:
        case SGPU_XIRP_LSHR_IMM:
        case SGPU_XIRP_AND_IMM:
            has_dst = true;
            uses[use_count++] = in->src0;
            break;
        case SGPU_XIRP_LSHL_ADD:
            has_dst = true;
            uses[use_count++] = in->src0;
            uses[use_count++] = in->src1;
            break;
        case SGPU_XIRP_STORE_SSBO:
            uses[use_count++] = in->src0;
            if (in->src1) uses[use_count++] = in->src1;
            if (in->dst) return -EINVAL;
            break;
        case SGPU_XIRP_END:
            if (in->dst || in->src0 || in->src1 || i + 1u != program->count)
                return -EINVAL;
            break;
        default:
            return -EINVAL;
        }

        for (unsigned u = 0; u < use_count; u++) {
            v = uses[u];
            if (!v || v > SGPU_XIRP_MAX_VALUE_ID || !defined[v]) return -EINVAL;
            a.live_end[v] = (uint8_t)i;
        }
        if (has_dst) {
            v = in->dst;
            if (!v || v > SGPU_XIRP_MAX_VALUE_ID || defined[v]) return -EINVAL;
            defined[v] = true;
            a.live_start[v] = a.live_end[v] = (uint8_t)i;
            if (in->opcode == SGPU_XIRP_LOAD_LOCAL_ID_X) fixed[v] = true;
        } else if (in->dst) {
            return -EINVAL;
        }
    }
    if (program->instr[program->count - 1u].opcode != SGPU_XIRP_END) return -EINVAL;

    /* Launch values are explicit pre-coloured intervals, currently X=v0. */
    for (v = 1; v <= SGPU_XIRP_MAX_VALUE_ID; v++) {
        if (!fixed[v]) continue;
        for (other = 1; other < v; other++) {
            if (fixed[other] &&
                ranges_overlap(a.live_start[v], a.live_end[v],
                               a.live_start[other], a.live_end[other]))
                return -ENOTSUP;
        }
        a.physical[v] = 0;
        a.num_vgprs = 1;
    }

    /* Linear scan in definition order.  Testing every assigned interval is
     * tiny here (<=32 values) and makes reuse/conflict behaviour auditable. */
    for (i = 0; i < program->count; i++) {
        for (v = 1; v <= SGPU_XIRP_MAX_VALUE_ID; v++) {
            uint8_t reg, preferred = 0xff;
            bool found = false;
            if (!defined[v] || fixed[v] || a.live_start[v] != i) continue;
            /* Prefer a dying src0. This naturally produces two-address code,
             * reduces moves, and matches the measured GFX11 ALU sequences. */
            if (program->instr[i].src0 &&
                a.live_end[program->instr[i].src0] == i)
                preferred = a.physical[program->instr[i].src0];
            for (unsigned attempt = 0; attempt <= max_vgprs; attempt++) {
                bool conflict = false;
                if (!attempt && preferred < max_vgprs)
                    reg = preferred;
                else {
                    reg = (uint8_t)(attempt - 1u);
                    if (reg >= max_vgprs) continue;
                    if (reg == preferred) continue;
                }
                for (other = 1; other <= SGPU_XIRP_MAX_VALUE_ID; other++) {
                    if (other == v || !defined[other] || a.physical[other] != reg)
                        continue;
                    if (ranges_overlap(a.live_start[v], a.live_end[v],
                                       a.live_start[other], a.live_end[other])) {
                        conflict = true;
                        break;
                    }
                }
                if (!conflict) {
                    a.physical[v] = reg;
                    if (a.num_vgprs < reg + 1u) a.num_vgprs = reg + 1u;
                    found = true;
                    break;
                }
            }
            if (!found) return -ENOTSUP; /* spilling is not implemented */
        }
    }
    *out = a;
    return 0;
}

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

/* Everything the encoder needs, extracted by one linear pass. */
struct plan {
    uint8_t source;        /* CONST | LOAD_LOCAL_ID_X | LOAD_SSBO */
    uint8_t source_value;
    uint32_t const_imm;
    bool local_xy_8x8;
    uint8_t xy_shift_dst, xy_mask_dst, xy_index_dst;
    bool has_scale, scale_to_addr;
    uint8_t scale_src, scale_dst;
    uint32_t scale;        /* 2 or 4 */
    bool has_buffer_load, load_vaddr;
    uint8_t load_dst, load_addr;
    uint32_t load_set, load_binding, load_off;
    bool has_add;
    uint8_t add_src, add_dst;
    uint32_t add_imm;
    bool store_vaddr;
    uint8_t store_value, store_addr;
    uint32_t store_set, store_binding, store_off;
};

/* Linear grammar, not a table of special cases:
 *
 *   source  [SCALE]  [LOAD_SSBO]  [ADD]  STORE_SSBO  END
 *
 * `cur` tracks data flow in virtual values. Physical registers are assigned
 * later; value ids never imply v0/v1. */
static int plan_program(const struct sgpu_xirp_program *p, struct plan *out)
{
    struct plan pl;
    unsigned i = 0;
    uint8_t cur;
    const struct sgpu_xirp_instr *in;
    memset(&pl, 0, sizeof(pl));
    if (p->count < 3 || p->count > SGPU_XIRP_MAX_INSTRS) return -1;

    in = &p->instr[i];
    if (!in->dst || in->src0 || in->src1) return -1;
    switch (in->opcode) {
    case SGPU_XIRP_CONST:
    case SGPU_XIRP_LOAD_LOCAL_ID_X:
        if (in->opcode == SGPU_XIRP_CONST) pl.const_imm = in->imm;
        /* Neither a literal nor a launch value has a resource or address. */
        if (in->set || in->binding || in->byte_offset) return -1;
        if (in->opcode == SGPU_XIRP_LOAD_LOCAL_ID_X && in->imm) return -1;
        break;
    case SGPU_XIRP_LOAD_SSBO:
        /* No address register can exist yet at the first instruction. */
        if (in->src1 || in->imm) return -1;
        pl.has_buffer_load = true;
        pl.load_set = in->set; pl.load_binding = in->binding; pl.load_off = in->byte_offset;
        break;
    default:
        return -1;
    }
    pl.source = in->opcode;
    pl.source_value = in->dst;
    if (in->opcode == SGPU_XIRP_LOAD_SSBO) pl.load_dst = in->dst;
    cur = in->dst;
    i++;

    if (p->instr[i].opcode == SGPU_XIRP_LSHR_IMM) {
        const uint8_t packed = cur;
        if (i + 2u >= p->count) return -1;
        in = &p->instr[i++];
        if (pl.source != SGPU_XIRP_LOAD_LOCAL_ID_X || !in->dst ||
            in->src0 != packed || in->src1 || in->imm != 10 ||
            in->set || in->binding || in->byte_offset) return -1;
        pl.xy_shift_dst = in->dst;

        in = &p->instr[i++];
        if (in->opcode != SGPU_XIRP_AND_IMM || !in->dst ||
            in->src0 != packed || in->src1 || in->imm != 7 ||
            in->set || in->binding || in->byte_offset) return -1;
        pl.xy_mask_dst = in->dst;

        in = &p->instr[i++];
        if (in->opcode != SGPU_XIRP_LSHL_ADD || !in->dst ||
            in->src0 != pl.xy_shift_dst || in->src1 != pl.xy_mask_dst ||
            in->imm != 3 || in->set || in->binding || in->byte_offset) return -1;
        pl.xy_index_dst = in->dst;
        pl.local_xy_8x8 = true;
        cur = in->dst;
    }

    if (p->instr[i].opcode == SGPU_XIRP_SCALE) {
        in = &p->instr[i];
        if (!in->dst || in->src0 != cur || in->src1) return -1;
        if (in->set || in->binding || in->byte_offset) return -1;
        if (in->imm != 2 && in->imm != 4) return -1;
        pl.has_scale = true;
        pl.scale_src = in->src0;
        pl.scale_dst = in->dst;
        pl.scale = in->imm;
        i++;
    }

    if (p->instr[i].opcode == SGPU_XIRP_LOAD_SSBO) {
        if (pl.has_buffer_load) return -1; /* one buffer load per program */
        in = &p->instr[i];
        if (!in->dst || in->src0 || in->imm) return -1;
        if (in->src1) {
            if (!pl.has_scale || in->src1 != pl.scale_dst) return -1;
            pl.load_vaddr = true;
            pl.load_addr = in->src1;
            pl.scale_to_addr = true;
        }
        pl.has_buffer_load = true;
        pl.load_dst = in->dst;
        pl.load_set = in->set; pl.load_binding = in->binding; pl.load_off = in->byte_offset;
        cur = in->dst;
        i++;
    } else if (pl.has_scale) {
        /* With no following load, STORE src1 makes the scale an address and
         * leaves the original source as data (lane-index kernel). Otherwise
         * the scale result is the data flowing forward. */
        if (p->instr[i].opcode == SGPU_XIRP_STORE_SSBO &&
            p->instr[i].src1 == pl.scale_dst)
            cur = pl.source_value;
        else
            cur = pl.scale_dst;
    }

    if (p->instr[i].opcode == SGPU_XIRP_ADD) {
        in = &p->instr[i];
        if (!in->dst || in->src0 != cur || in->src1) return -1;
        if (in->set || in->binding || in->byte_offset) return -1;
        pl.has_add = true;
        pl.add_src = in->src0;
        pl.add_dst = in->dst;
        pl.add_imm = in->imm;
        cur = in->dst;
        i++;
    }

    in = &p->instr[i];
    if (in->opcode != SGPU_XIRP_STORE_SSBO || in->dst || in->imm) return -1;
    if (in->src0 != cur) return -1;
    pl.store_value = in->src0;
    if (in->src1) {
        if (!pl.has_scale || in->src1 != pl.scale_dst) return -1;
        pl.store_vaddr = true;
        pl.store_addr = in->src1;
        pl.scale_to_addr = true;
    }
    pl.store_set = in->set; pl.store_binding = in->binding; pl.store_off = in->byte_offset;
    i++;

    if (i + 1u != p->count || p->instr[i].opcode != SGPU_XIRP_END) return -1;
    /* A SCALE result is either data or an address, never both. */
    if (pl.scale_to_addr && cur == pl.scale_dst) return -1;
    *out = pl;
    return 0;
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

/* Address half of a MUBUF access.
 *   vaddr < 0: the immediate 12-bit offset field carries the byte address.
 *   vaddr >= 0: the offset field is zero and the address comes from that
 *     VGPR, with dword1 bit 22 set. That is exactly how the captured form-B
 *     load kernel reaches offsets past the 12-bit field, so the bit and the
 *     mode are hardware-evidenced; what this generalises is which register
 *     supplies the address, and using it on a store. */
static uint32_t mubuf_tail(unsigned slot, int vaddr, unsigned vdata)
{
    uint32_t w = 0x80000000u | ((slot & 0x1fu) << 16) |
                 ((vdata & 0xffu) << 8);
    if (vaddr >= 0) w |= 0x00400000u | ((uint32_t)vaddr & 0xffu);
    return w;
}

/* buffer_load_dword v0, <addr>, s[4*slot:4*slot+3], 0 */
static unsigned emit_buffer_load(uint32_t *out, unsigned n, unsigned slot, uint32_t byte,
                                 int vaddr, unsigned vdata)
{
    out[n++] = 0xe0500000u | (vaddr >= 0 ? 0u : (byte & 0xfffu));
    out[n++] = mubuf_tail(slot, vaddr, vdata);
    return n;
}

/* buffer_store_dword v0, <addr>, s[4*slot:4*slot+3], 0 */
static unsigned emit_buffer_store(uint32_t *out, unsigned n, unsigned slot, uint32_t byte,
                                  int vaddr, unsigned vdata)
{
    out[n++] = 0xe0684000u | (vaddr >= 0 ? 0u : (byte & 0xfffu));
    out[n++] = mubuf_tail(slot, vaddr, vdata);
    return n;
}

/* v_add_nc_u32 v<dst>, v<src>, v<src> — the same VOP2 opcode already proven
 * with an inline constant, now with the VGPR form of the src0 operand field
 * (0x100 + n). Doubling is the only multiply available without inventing a
 * shift opcode, so a scale of 4 is two of these. */
static unsigned emit_vadd_double(uint32_t *out, unsigned n, unsigned dst, unsigned src)
{
    out[n++] = 0x4a000000u | ((dst & 0xffu) << 17) | ((src & 0xffu) << 9) |
               (0x100u + (src & 0xffu));
    return n;
}

/* v_mov_b32 v0, literal — VOP1 op 1, src0 255 selects the trailing DWORD.
 * The word 0x7e0002ff is not a new encoding: it is already executed by the
 * captured form-B load kernel, which uses it to materialise a byte offset. */
static unsigned emit_vmov_literal(uint32_t *out, unsigned n, unsigned dst, uint32_t value)
{
    out[n++] = 0x7e0002ffu | ((dst & 0xffu) << 17);
    out[n++] = value;
    return n;
}

/* v_add_nc_u32 v0, imm, v0 — VOP2 src0 inline constant, imm 0..64. */
static unsigned emit_vadd_imm(uint32_t *out, unsigned n, unsigned dst,
                              unsigned src, uint32_t imm)
{
    out[n++] = 0x4a000000u | ((dst & 0xffu) << 17) |
               ((src & 0xffu) << 9) | (128u + imm);
    return n;
}

static unsigned emit_vop2_imm(uint32_t *out, unsigned n, uint32_t opcode,
                              unsigned dst, unsigned src, uint32_t imm)
{
    out[n++] = opcode | ((dst & 0xffu) << 17) | ((src & 0xffu) << 9) |
               (128u + imm);
    return n;
}

/* Register high-water marks for the program the encoder just emitted.
 *
 * This is the input the launch configuration is derived from, so it is
 * computed from the instructions that were emitted, never from the shape of
 * any one kernel.  The counts are exact for this encoder because it has no
 * register allocator: the SGPRs it touches are s0/s1 (s_getpc_b64), s2 (the
 * set pointer it reads) and the s[4i:4i+3] quad of every descriptor slot it
 * loads, and the VGPRs are v0 plus v1 when an address register is live. */
static void note_usage(struct sgpu_shader_usage *u, unsigned num_vgprs, unsigned max_sgpr,
                       unsigned exec_words, unsigned slots, bool reads_thread_id_x,
                       bool reads_thread_id_y)
{
    if (!u) return;
    memset(u, 0, sizeof(*u));
    u->num_vgprs = (uint16_t)num_vgprs;
    u->num_sgprs = (uint16_t)(max_sgpr + 1u);
    u->lds_bytes = 0;
    u->scratch_bytes_per_wave = 0;
    u->wave_size = 64u;
    u->reads_thread_id[0] = reads_thread_id_x;
    u->reads_thread_id[1] = reads_thread_id_y;
    u->exec_bytes = exec_words * (uint32_t)sizeof(uint32_t);
    u->descriptor_slots = (uint8_t)slots;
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

static int encode_push(const struct sgpu_xirp_program *p, uint32_t *out,
                       struct sgpu_shader_usage *usage)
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
    /* The suffix loads a descriptor into s[4:7] and moves through s2/s3, so
     * the push template occupies s0..s7; it only ever writes v0.  It reads no
     * launch value: the datum comes from user data, not from the thread id. */
    note_usage(usage, 1, 7, n, 1, false, false);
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
                       const struct sgpu_xirp_profile *prof, uint32_t *out,
                       struct sgpu_shader_usage *usage)
{
    struct plan pl;
    struct sgpu_xirp_allocation alloc;
    int rc;
    if (plan_program(p, &pl)) return -ENOTSUP;
    rc = sgpu_xirp_allocate(p, SGPU_XIRP_MAX_VGPRS, &alloc);
    if (rc) return rc;
    const bool from_buffer = pl.has_buffer_load;
    const bool from_const = pl.source == SGPU_XIRP_CONST;
    const bool has_add = pl.has_add;
    const int ss = resolve(b, pl.store_set, pl.store_binding);
    const int ls = from_buffer ? resolve(b, pl.load_set, pl.load_binding) : ss;
    if (ls < 0 || ss < 0) return -EINVAL;
    const uint32_t load_off = pl.load_off, store_off = pl.store_off;
    if ((load_off & 3) || (store_off & 3)) return -EINVAL;
    /* A register-supplied address is dynamic, so it cannot be bounds-checked
     * here; the descriptor's num_records is what bounds it on the hardware.
     * The immediate offset must then be zero: combining the two has not been
     * executed and is not guessed at. */
    if (pl.store_vaddr) { if (store_off) return -EINVAL; }
    else if (store_off + 4 > b->resource[ss].bytes) return -EINVAL;
    if (from_buffer) {
        if (pl.load_vaddr) { if (load_off) return -EINVAL; }
        else if (load_off + 4 > b->resource[ls].bytes) return -EINVAL;
    }
    if (pl.source == SGPU_XIRP_CONST || pl.source == SGPU_XIRP_LOAD_LOCAL_ID_X) {
        if (from_const ? !(prof && prof->const_value)
                       : !(prof && prof->local_id_x)) return -ENOTSUP;
        /* A literal is already known at compile time: fold, do not emit. */
        if (from_const && (has_add || pl.has_scale)) return -ENOTSUP;
    }
    if (pl.has_scale && !(prof && prof->scale_address)) return -ENOTSUP;
    if (pl.local_xy_8x8 && !(prof && prof->local_id_xy_8x8)) return -ENOTSUP;
    if ((pl.load_vaddr || pl.store_vaddr) && !(prof && prof->vaddr_addressing))
        return -ENOTSUP;
    /* ADD domain: only +1 anywhere, and +2 at load offset 0, ever executed. */
    if (has_add) {
        if (pl.add_imm != 1 && !(pl.add_imm == 2 && load_off == 0 && !pl.load_vaddr))
            return -ENOTSUP;
    }
    /* Aliasing load and store inside one resource is a separate opt-in
     * experiment owned by the legacy emitter. Two register-addressed accesses
     * to one resource alias by construction, so they stay refused too. */
    if (from_buffer && ls == ss) {
        if (pl.load_vaddr || pl.store_vaddr) return -ENOTSUP;
        if (load_off == store_off) return -ENOTSUP;
    }
    /* Not yet executed: store offsets other than byte 64, and slot 1. */
    if (!pl.store_vaddr && store_off != SGPU_XIRP_PROVEN_STORE_BYTE &&
        !(prof && prof->store_byte_offset)) return -ENOTSUP;
    if (store_off >= SGPU_XIRP_FORM_A_LIMIT) return -ENOTSUP;
    if ((ls || ss) && !(prof && prof->second_descriptor)) return -ENOTSUP;

    if (from_buffer && !pl.load_vaddr && load_off >= SGPU_XIRP_FORM_A_LIMIT) {
        /* Literal load form, reproduced verbatim from the capture. It has
         * only ever been observed with one resource and +1, so it is not
         * generalised over slots here. */
        static const uint32_t shape_b[] = {
            0xb080400a, 0xbf840003, 0xbe804780, 0xbe800002,
            0xf4080000, 0xf8000000, 0x7e0002ff, 0, 0xbf89fc07, 0xe0500000,
            0x80400000, 0xbf8903f7, 0x4a000081, 0xe0684040, 0x80000000, 0xbfb00000
        };
        if (b->count != 1 || ls || ss || !has_add || pl.add_imm != 1 || pl.has_scale ||
            pl.store_vaddr || store_off != SGPU_XIRP_PROVEN_STORE_BYTE) return -ENOTSUP;
        memset(out, 0, SGPU_ADD_PROGRAM_BYTES);
        for (unsigned i = 0; i < sizeof(shape_b) / sizeof(shape_b[0]); i++)
            out[i] = shape_b[i];
        out[0x1c / 4] = load_off;
        /* One descriptor slot (s0..s3), v0 only, and the literal it builds is
         * a byte offset rather than a launch value. */
        note_usage(usage, 1, 3, sizeof(shape_b) / sizeof(shape_b[0]), 1, false, false);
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
    if (from_const)
        n = emit_vmov_literal(out, n, alloc.physical[pl.source_value], pl.const_imm);
    if (pl.local_xy_8x8) {
        /* Exact VOP3 register assignment and words captured from the ACO
         * 8x8x1 control shader on the SM-S926B. */
        if (alloc.physical[pl.source_value] != 0 ||
            alloc.physical[pl.xy_shift_dst] != 1 ||
            alloc.physical[pl.xy_mask_dst] != 0 ||
            alloc.physical[pl.xy_index_dst] != 1)
            return -ENOTSUP;
        n = emit_vop2_imm(out, n, 0x32000000u, 1, 0, 10);
        n = emit_vop2_imm(out, n, 0x36000000u, 0, 0, 7);
        out[n++] = 0xbf870091u;
        out[n++] = 0xd6460001u;
        out[n++] = 0x04010701u;
    }
    /* Address arithmetic, also before the wait: it only reads VGPRs that are
     * live at wave launch, so it has nothing to wait for. The destination is
     * v1 when the value has to survive the load, v0 when it does not. */
    if (pl.has_scale) {
        const unsigned dst = alloc.physical[pl.scale_dst];
        const unsigned src = alloc.physical[pl.scale_src];
        n = emit_vadd_double(out, n, dst, src);
        if (pl.scale == 4) n = emit_vadd_double(out, n, dst, dst);
    }
    out[n++] = 0xbf89fc07; /* s_waitcnt lgkmcnt(0)      */
    if (from_buffer) {
        n = emit_buffer_load(out, n, (unsigned)ls, load_off,
                             pl.load_vaddr ? alloc.physical[pl.load_addr] : -1,
                             alloc.physical[pl.load_dst]);
        out[n++] = 0xbf8903f7; /* s_waitcnt vmcnt(0)    */
        if (has_add)
            n = emit_vadd_imm(out, n, alloc.physical[pl.add_dst],
                              alloc.physical[pl.add_src], pl.add_imm);
    }
    /* Otherwise v0 still holds what wave launch or the literal put there. */
    n = emit_buffer_store(out, n, (unsigned)ss, store_off,
                          pl.store_vaddr ? alloc.physical[pl.store_addr] : -1,
                          alloc.physical[pl.store_value]);
    out[n++] = 0xbfb00000; /* s_endpgm                  */
    /* SGPRs: s0/s1 from s_getpc_b64, s2 read for the set pointer, and
     * s[4*slot:4*slot+3] for the highest descriptor slot loaded.
     * VGPRs: v0 always; v1 additionally when SCALE produced an address. */
    {
        unsigned max_sgpr = 4u * (b->count - 1u) + 3u;
        if (max_sgpr < 2u) max_sgpr = 2u;
        note_usage(usage, alloc.num_vgprs, max_sgpr, n, b->count,
                   pl.source == SGPU_XIRP_LOAD_LOCAL_ID_X, pl.local_xy_8x8);
    }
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

int sgpu_xirp_build_scaled_id(uint32_t scale, uint32_t store_set, uint32_t store_binding,
                              uint32_t store_offset, struct sgpu_xirp_program *out)
{
    struct sgpu_xirp_program p;
    if (!out) return -EINVAL;
    memset(&p, 0, sizeof(p));
    p.instr[0].opcode = SGPU_XIRP_LOAD_LOCAL_ID_X;
    p.instr[0].dst = SGPU_XIRP_VALUE_MAIN;
    /* Scaled in place: nothing needs the unscaled value afterwards. */
    p.instr[1].opcode = SGPU_XIRP_SCALE;
    p.instr[1].dst = SGPU_XIRP_VALUE_ALU;
    p.instr[1].src0 = SGPU_XIRP_VALUE_MAIN;
    p.instr[1].imm = scale;
    p.instr[2].opcode = SGPU_XIRP_STORE_SSBO;
    p.instr[2].src0 = SGPU_XIRP_VALUE_ALU;
    p.instr[2].set = store_set;
    p.instr[2].binding = store_binding;
    p.instr[2].byte_offset = store_offset;
    p.instr[3].opcode = SGPU_XIRP_END;
    p.count = 4;
    *out = p;
    return 0;
}

int sgpu_xirp_build_lane_index(uint32_t store_set, uint32_t store_binding,
                               struct sgpu_xirp_program *out)
{
    struct sgpu_xirp_program p;
    if (!out) return -EINVAL;
    memset(&p, 0, sizeof(p));
    p.instr[0].opcode = SGPU_XIRP_LOAD_LOCAL_ID_X;
    p.instr[0].dst = SGPU_XIRP_VALUE_MAIN;
    /* Into the address register: v0 has to keep the index as the stored data. */
    p.instr[1].opcode = SGPU_XIRP_SCALE;
    p.instr[1].dst = SGPU_XIRP_VALUE_ADDR;
    p.instr[1].src0 = SGPU_XIRP_VALUE_MAIN;
    p.instr[1].imm = 4;
    p.instr[2].opcode = SGPU_XIRP_STORE_SSBO;
    p.instr[2].src0 = SGPU_XIRP_VALUE_MAIN;
    p.instr[2].src1 = SGPU_XIRP_VALUE_ADDR;
    p.instr[2].set = store_set;
    p.instr[2].binding = store_binding;
    p.instr[3].opcode = SGPU_XIRP_END;
    p.count = 4;
    *out = p;
    return 0;
}

int sgpu_xirp_build_lane_add(uint32_t load_set, uint32_t load_binding,
                             uint32_t add_constant, uint32_t store_set,
                             uint32_t store_binding, struct sgpu_xirp_program *out)
{
    struct sgpu_xirp_program p;
    const uint8_t local_id = 1, address = 2, loaded = 3, sum = 4;
    if (!out) return -EINVAL;
    memset(&p, 0, sizeof(p));
    p.instr[0].opcode = SGPU_XIRP_LOAD_LOCAL_ID_X;
    p.instr[0].dst = local_id;
    p.instr[1].opcode = SGPU_XIRP_SCALE;
    p.instr[1].dst = address;
    p.instr[1].src0 = local_id;
    p.instr[1].imm = 4;
    p.instr[2].opcode = SGPU_XIRP_LOAD_SSBO;
    p.instr[2].dst = loaded;
    p.instr[2].src1 = address;
    p.instr[2].set = load_set;
    p.instr[2].binding = load_binding;
    p.instr[3].opcode = SGPU_XIRP_ADD;
    p.instr[3].dst = sum;
    p.instr[3].src0 = loaded;
    p.instr[3].imm = add_constant;
    p.instr[4].opcode = SGPU_XIRP_STORE_SSBO;
    p.instr[4].src0 = sum;
    p.instr[4].src1 = address;
    p.instr[4].set = store_set;
    p.instr[4].binding = store_binding;
    p.instr[5].opcode = SGPU_XIRP_END;
    p.count = 6;
    *out = p;
    return 0;
}

int sgpu_xirp_build_lane_add_xy8(uint32_t load_set, uint32_t load_binding,
                                 uint32_t add_constant, uint32_t store_set,
                                 uint32_t store_binding, struct sgpu_xirp_program *out)
{
    struct sgpu_xirp_program p;
    const uint8_t packed = 1, y = 2, x = 3, index = 4;
    const uint8_t address = 5, loaded = 6, sum = 7;
    if (!out) return -EINVAL;
    memset(&p, 0, sizeof(p));
    p.instr[0] = (struct sgpu_xirp_instr){SGPU_XIRP_LOAD_LOCAL_ID_X, packed, 0, 0, 0, 0, 0, 0};
    p.instr[1] = (struct sgpu_xirp_instr){SGPU_XIRP_LSHR_IMM, y, packed, 0, 10, 0, 0, 0};
    p.instr[2] = (struct sgpu_xirp_instr){SGPU_XIRP_AND_IMM, x, packed, 0, 7, 0, 0, 0};
    p.instr[3] = (struct sgpu_xirp_instr){SGPU_XIRP_LSHL_ADD, index, y, x, 3, 0, 0, 0};
    p.instr[4] = (struct sgpu_xirp_instr){SGPU_XIRP_SCALE, address, index, 0, 4, 0, 0, 0};
    p.instr[5] = (struct sgpu_xirp_instr){SGPU_XIRP_LOAD_SSBO, loaded, 0, address, 0,
                                         load_set, load_binding, 0};
    p.instr[6] = (struct sgpu_xirp_instr){SGPU_XIRP_ADD, sum, loaded, 0, add_constant, 0, 0, 0};
    p.instr[7] = (struct sgpu_xirp_instr){SGPU_XIRP_STORE_SSBO, 0, sum, address, 0,
                                         store_set, store_binding, 0};
    p.instr[8].opcode = SGPU_XIRP_END;
    p.count = 9;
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

int sgpu_xirp_encode_usage(const struct sgpu_xirp_program *program,
                           const struct sgpu_xirp_bindings *bindings,
                           const struct sgpu_xirp_profile *profile,
                           uint32_t *destination, size_t bytes,
                           struct sgpu_shader_usage *usage)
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
        return encode_push(program, destination, usage);
    }
    return encode_ssbo(program, bindings, profile, destination, usage);
}

int sgpu_xirp_encode_profile(const struct sgpu_xirp_program *program,
                             const struct sgpu_xirp_bindings *bindings,
                             const struct sgpu_xirp_profile *profile,
                             uint32_t *destination, size_t bytes)
{
    return sgpu_xirp_encode_usage(program, bindings, profile, destination, bytes, NULL);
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
                                  "store_ssbo", "end", "local_id_x", "scale",
                                  "lshr_imm", "and_imm", "lshl_add"};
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
                                  "store_ssbo", "end", "local_id_x", "scale",
                                  "lshr_imm", "and_imm", "lshl_add"};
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
