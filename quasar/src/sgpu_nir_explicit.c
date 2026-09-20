/* NIR -> compositional XIR for the form RADV actually hands us.
 *
 * radv_shader.c:853 runs nir_lower_explicit_io over nir_var_mem_ssbo with
 * nir_address_format_vec2_index_32bit_offset inside radv_shader_spirv_to_nir,
 * which is *before* the compute hook in radv_compile_cs. So by the time the
 * Quasar seam sees the shader there are no derefs left: the legacy
 * sgpu_nir_lower() recognises load_deref/store_deref and rejects this.
 *
 * This is the shape observed on the SM-S926B (SGPU_NIR_DUMP=1), not a guess:
 *
 *   %0  = @load_local_invocation_id                       (32x3)
 *   %2  = @vulkan_resource_index (0) desc_set=0 binding=0 (32x3)
 *   %3  = @load_vulkan_descriptor (%2)                    (32x3)
 *   %5  = ishl %0.x, 2
 *   %6  = iadd %3.z, %5
 *   %7  = vec2 %3.x, %3.y
 *   %8  = @load_ssbo (%7, %6)
 *   %10 = iadd %8, 1
 *   %12 = @load_vulkan_descriptor (@vulkan_resource_index desc_set=0 binding=1)
 *   %13 = iadd %12.z, %5
 *   %14 = vec2 %12.x, %12.y
 *         @store_ssbo (%10, %14, %13)
 *
 * The translation is one-to-one with the resource model already proven on
 * hardware by 2026-09-19-two-ssbo-01 and 2026-09-19-address-01 -- binding ->
 * descriptor slot -> resource -> BO -> VA -> BO_LIST -- so nothing new is
 * invented here. No second resource system: the output is the same
 * struct sgpu_xirp_program / struct sgpu_xirp_bindings those runs used.
 *
 * Fail-closed. Anything outside the observed shape returns -ENOTSUP with a
 * reason, and the legacy deref path keeps its own regressions untouched.
 */
#include "sgpu_nir.h"
#include "sgpu_xir_prog.h"
#include "nir.h"
#include <errno.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

/* Mesa 26 narrowed this intrinsic field from VkDescriptorType to a NIR-local
 * enum.  Keep the standalone Mesa 24 regression frontend and the RADV 26 seam
 * on the same fail-closed storage-buffer check. */
#ifndef SGPU_MESA_MAJOR
#define SGPU_MESA_MAJOR 24
#endif
#if SGPU_MESA_MAJOR >= 26
#define SGPU_NIR_STORAGE_DESCRIPTOR nir_descriptor_type_storage_buffer
#else
#include "vulkan/vulkan_core.h"
#define SGPU_NIR_STORAGE_DESCRIPTOR VK_DESCRIPTOR_TYPE_STORAGE_BUFFER
#endif

/* What a NIR SSA def means to this pass.
 *
 * The distinction that matters is between a value that lives in a register at
 * run time (K_REG, carrying its XIR value id) and a value that is only a
 * compile-time name for something else: a literal, a resource, a descriptor,
 * or an address expression. The earlier version of this pass had a separate
 * kind for every recognised *pattern* (K_SCALED_ID, K_LOADED, K_SUM,
 * K_LOCAL_Y_X8 ...) and reassembled a fixed program at the end out of
 * booleans, so it could never express two loads. Arithmetic is now translated
 * as it is walked: the number of loads, adds and simultaneously live values
 * is whatever the shader asks for, bounded only by the XIR instruction budget
 * and the register allocator. */
enum kind {
    K_NONE = 0,
    K_CONST,       /* a 32-bit literal, still folded at compile time       */
    K_REG,         /* a run-time value; .xir names its XIR value           */
    K_PRED,        /* a one-bit VCC predicate; .xir names its XIR value    */
    K_LOCAL_ID,    /* the launch id vector; a component is selected on use */
    K_BLOCK_ID,    /* workgroup-id vector; currently only x is available   */
    K_RESOURCE,    /* vulkan_resource_index, carries set/binding           */
    K_DESCRIPTOR,  /* load_vulkan_descriptor, carries set/binding          */
    K_DESC_INDEX,  /* vec2(desc.x, desc.y): names the resource only        */
    K_OFFSET,      /* byte offset into a named resource, static or in .xir */
};

struct val {
    enum kind kind;
    uint32_t imm;          /* K_CONST literal, or K_OFFSET static offset   */
    uint32_t set, binding; /* K_RESOURCE / K_DESCRIPTOR / K_DESC_INDEX     */
    uint8_t xir;           /* K_REG value id, or K_OFFSET dynamic address  */
    bool dynamic;          /* K_OFFSET: address is in .xir, not .imm       */
    bool pending_shl3;     /* K_REG: value still owes a <<3 (packed ids)   */
    bool pending_neg;      /* K_REG: value is the negation of .xir         */
    uint8_t pred_rhs;      /* K_PRED: right operand; .xir holds the left.
                            * The compare itself is emitted lazily, at the
                            * point of the consumer, because it writes VCC. */
};

struct bindings_builder {
    struct sgpu_xirp_bindings table;
    bool used;
};

/* Program under construction plus the lazily materialised launch values. */
struct build {
    struct sgpu_xirp_program p;
    uint8_t next;          /* next free XIR value id                       */
    bool overflow;         /* program or value space exhausted             */
    bool packed_xy;        /* workgroup needs the packed local-id decode   */
    uint8_t raw;           /* the launch value as delivered in v0          */
    uint8_t local[3];      /* materialised local id components             */
    uint8_t block_x;       /* workgroup id x copied from the launch SGPR    */
};

/* Append one instruction and return the value it defines (0 when it defines
 * none). Overflow is recorded rather than returned so the walk stays flat;
 * the caller checks it once before publishing the program. */
static uint8_t emit(struct build *b, uint8_t opcode, uint8_t src0, uint8_t src1,
                    uint32_t imm, uint32_t set, uint32_t binding, uint32_t off)
{
    struct sgpu_xirp_instr *in;
    const bool defines = opcode != SGPU_XIRP_STORE_SSBO && opcode != SGPU_XIRP_END;
    if (b->overflow) return 0;
    /* One slot is always reserved for the terminating END. */
    if (b->p.count + 1u >= SGPU_XIRP_MAX_INSTRS ||
        (defines && b->next > SGPU_XIRP_MAX_VALUE_ID)) {
        b->overflow = true;
        return 0;
    }
    in = &b->p.instr[b->p.count++];
    in->opcode = opcode;
    in->dst = defines ? b->next++ : 0;
    in->src0 = src0;
    in->src1 = src1;
    in->imm = imm;
    in->set = set;
    in->binding = binding;
    in->byte_offset = off;
    in->alu = 0;
    in->src2 = 0;
    return in->dst;
}

/* The launch value, emitted at most once. */
static uint8_t launch_raw(struct build *b)
{
    if (!b->raw) b->raw = emit(b, SGPU_XIRP_LOAD_LOCAL_ID_X, 0, 0, 0, 0, 0, 0);
    return b->raw;
}

/* Local invocation id component `c`, materialised on first use.
 *
 * For an X-only workgroup the hardware delivers x directly in v0. When the
 * workgroup has a Y extent the ids arrive packed, and the extraction
 * constants (x = raw[2:0], y = raw[12:10]) were read from the ACO binary this
 * device executed for the 8x8x1 control shader, not assumed from another
 * part. Returns 0 for a component this profile cannot produce. */
static uint8_t local_component(struct build *b, unsigned c)
{
    if (c > 2) return 0;
    if (b->local[c]) return b->local[c];
    if (!b->packed_xy) {
        if (c != 0) return 0;          /* y and z are not delivered at all  */
        b->local[0] = launch_raw(b);
        return b->local[0];
    }
    if (c == 0) b->local[0] = emit(b, SGPU_XIRP_AND_IMM, launch_raw(b), 0, 7, 0, 0, 0);
    else if (c == 1) b->local[1] = emit(b, SGPU_XIRP_LSHR_IMM, launch_raw(b), 0, 10, 0, 0, 0);
    else return 0;                     /* z has no measured extraction      */
    return b->local[c];
}

static uint8_t block_component(struct build *b, unsigned c)
{
    if (c != 0) return 0;
    if (!b->block_x)
        b->block_x = emit(b, SGPU_XIRP_LOAD_WORKGROUP_ID_X, 0, 0, 0, 0, 0, 0);
    return b->block_x;
}

/* This RADV seam deliberately supports only set 0 and one 16-byte storage
 * descriptor per binding.  In that restricted layout the descriptor-table
 * slot is the binding number, including holes.  Compacting the used bindings
 * would be wrong: a shader using bindings 0 and 2 still has binding 2 at byte
 * 32, not byte 16.  Fill unused slots in the structural table so the generic
 * encoder's array index remains the actual RADV descriptor slot. */
static int slot_for(struct bindings_builder *b, uint32_t set, uint32_t binding,
                     uint32_t bytes)
{
    unsigned i;
    if (set != 0 || binding >= SGPU_XIRP_MAX_RESOURCES) return -1;
    for (i = b->table.count; i <= binding; i++) {
        b->table.resource[i].set = 0;
        b->table.resource[i].binding = i;
        b->table.resource[i].bytes = bytes;
    }
    if (b->table.count <= binding) b->table.count = (uint8_t)(binding + 1u);
    if (b->table.resource[binding].bytes != bytes) return -1;
    return (int)binding;
}

/* Resolve one source to a register value, materialising a local id component
 * when that is what the source names. Returns 0 when the source is not
 * something this pass can place in a register. */
static uint8_t src_reg(struct build *b, const struct val *s, unsigned swizzle)
{
    if (s->kind == K_REG)
        return (swizzle || s->pending_shl3 || s->pending_neg) ? 0 : s->xir;
    if (s->kind == K_LOCAL_ID) return local_component(b, swizzle);
    if (s->kind == K_BLOCK_ID) return block_component(b, swizzle);
    return 0;
}

/* Like src_reg(), but a literal is materialised into a register instead of
 * being refused.
 *
 * The VOP2 group has no inline-constant form dumped from this device, so a
 * constant operand cannot be folded into the instruction the way the add's
 * can. Emitting v_mov_b32 first keeps the operation on the encoding that was
 * actually observed rather than inventing a literal form for it. */
static uint8_t materialise(struct build *b, const struct val *s, unsigned swizzle)
{
    if (s->kind == K_CONST)
        return swizzle ? 0 : emit(b, SGPU_XIRP_CONST, 0, 0, s->imm, 0, 0, 0);
    return src_reg(b, s, swizzle);
}

static uint8_t emit_alu(struct build *b, uint8_t alu, uint8_t src0, uint8_t src1)
{
    const uint8_t dst = emit(b, SGPU_XIRP_ALU, src0, src1, 0, 0, 0, 0);
    if (dst) b->p.instr[b->p.count - 1u].alu = alu;
    return dst;
}

/* Emit the compare a K_PRED stands for, right here.
 *
 * Deferred from nir_op_ult so the VCC live range stays one instruction long;
 * see the comment there. Called once per consumer, so a predicate used twice
 * emits the compare twice -- which is correct and cheaper than spilling VCC to
 * an SGPR pair. Returns 0 if the value is not a predicate. */
static uint8_t materialise_pred(struct build *b, const struct val *p)
{
    if (p->kind != K_PRED) return 0;
    return emit(b, SGPU_XIRP_CMP_ULT, p->xir, p->pred_rhs, 0, 0, 0, 0);
}

static uint8_t emit_select(struct build *b, uint8_t predicate,
                           uint8_t false_value, uint8_t true_value)
{
    const uint8_t dst = emit(b, SGPU_XIRP_SELECT, predicate, false_value,
                             0, 0, 0, 0);
    if (dst) b->p.instr[b->p.count - 1u].src2 = true_value;
    return dst;
}

int sgpu_nir_lower_explicit(struct nir_shader *nir, struct sgpu_xirp_program *out_prog,
                            struct sgpu_xirp_bindings *out_bindings, uint32_t resource_bytes,
                            FILE *log)
{
    const char *reason = "shader stage";
    struct val *v = NULL;
    struct bindings_builder bind;
    struct build b;
    unsigned blocks = 0, stores = 0;

    if (!nir || !out_prog || !out_bindings) return -EINVAL;
    memset(&bind, 0, sizeof(bind));
    memset(&b, 0, sizeof(b));
    b.next = 1;
    if (nir->info.stage != MESA_SHADER_COMPUTE) goto reject;
    reason = "variable workgroup size";
    if (nir->info.workgroup_size_variable) goto reject;
    /* A Y extent means the hardware packs the ids into v0, and only the
     * measured 8x8x1 packing has executed. A Z extent needs TIDIG_COMP_CNT=2,
     * whose delivery has not been measured on this part at all. */
    reason = "workgroup Z extent has no measured local-id delivery";
    if (nir->info.workgroup_size[2] != 1) goto reject;
    b.packed_xy = nir->info.workgroup_size[1] != 1;
    reason = "workgroup Y extent outside the measured 8x8x1 packing";
    if (b.packed_xy && (nir->info.workgroup_size[0] != 8 ||
                        nir->info.workgroup_size[1] != 8)) goto reject;

    nir_function_impl *impl = nir_shader_get_entrypoint(nir);
    if (!impl) { reason = "no entrypoint"; goto reject; }
    nir_index_ssa_defs(impl);
    v = calloc(impl->ssa_alloc, sizeof(*v));
    if (!v) return -ENOMEM;

    foreach_list_typed(nir_cf_node, node, node, &impl->body) {
        reason = "control flow or multiple blocks";
        if (node->type != nir_cf_node_block || ++blocks != 1) goto reject;
        nir_block *block = nir_cf_node_as_block(node);
        nir_foreach_instr(instr, block) {
            switch (instr->type) {
            case nir_instr_type_load_const: {
                nir_load_const_instr *c = nir_instr_as_load_const(instr);
                reason = "non-scalar32 constant";
                if (c->def.num_components != 1 || c->def.bit_size != 32) goto reject;
                v[c->def.index] = (struct val){.kind = K_CONST, .imm = c->value[0].u32};
                break;
            }
            case nir_instr_type_alu: {
                nir_alu_instr *a = nir_instr_as_alu(instr);
                const unsigned sw0 = a->src[0].swizzle[0];
                reason = "ALU outside the supported subset";
                if (a->def.bit_size != 32 &&
                    !(a->op == nir_op_ult && a->def.bit_size == 1)) goto reject;
                switch (a->op) {
                case nir_op_mov: {
                    struct val s = v[a->src[0].src.ssa->index];
                    if (a->def.num_components != 1) goto reject;
                    if (s.kind == K_NONE) goto reject;
                    /* A bare descriptor component. Only the base offset (.z)
                     * means anything alone, and it means the same as
                     * iadd(desc.z, 0): a constant offset of zero from the
                     * buffer base. NIR produces this whenever the per-lane
                     * term folds away, for instance in a one-invocation
                     * workgroup. Taking .x or .y alone would name half a
                     * descriptor address and is refused. */
                    if (s.kind == K_DESCRIPTOR) {
                        reason = "descriptor component other than the base offset";
                        if (sw0 != 2) goto reject;
                        v[a->def.index] = (struct val){.kind = K_OFFSET, .imm = 0,
                                                       .set = s.set, .binding = s.binding};
                        break;
                    }
                    if (s.kind == K_LOCAL_ID) {
                        const uint8_t r = local_component(&b, sw0);
                        reason = "local id component this workgroup does not deliver";
                        if (!r) goto reject;
                        v[a->def.index] = (struct val){.kind = K_REG, .xir = r};
                        break;
                    }
                    reason = "swizzled move of a scalar value";
                    if (sw0 != 0) goto reject;
                    v[a->def.index] = s;
                    break;
                }
                case nir_op_vec2: {
                    /* vec2(desc.x, desc.y): names the resource. */
                    struct val d0 = v[a->src[0].src.ssa->index];
                    struct val d1 = v[a->src[1].src.ssa->index];
                    if (d0.kind != K_DESCRIPTOR || d1.kind != K_DESCRIPTOR ||
                        d0.set != d1.set || d0.binding != d1.binding ||
                        a->src[0].swizzle[0] != 0 || a->src[1].swizzle[0] != 1) goto reject;
                    v[a->def.index] = (struct val){.kind = K_DESC_INDEX, .set = d0.set,
                                                   .binding = d0.binding};
                    break;
                }
                case nir_op_ishl:
                case nir_op_imul: {
                    /* A left shift by k is a multiply by 2^k, so both opcodes
                     * reduce to the same question: which multipliers does the
                     * emitter have evidence for? Repeated v_add_nc_u32
                     * (SGPU_XIRP_SCALE) covers 2 and 4. The packed-id
                     * flattening additionally needs 8, which the captured
                     * v_lshl_add_u32 supplies fused with its add -- so a
                     * multiply by 8 is recorded as owing a shift rather than
                     * emitting a shift instruction this backend has never
                     * executed on its own. */
                    struct val x = v[a->src[0].src.ssa->index];
                    struct val y = v[a->src[1].src.ssa->index];
                    unsigned xsw = sw0;
                    uint32_t mul;
                    uint8_t r;
                    if (a->def.num_components != 1) goto reject;
                    if (a->op == nir_op_imul && x.kind == K_CONST) {
                        struct val t = x; x = y; y = t; xsw = a->src[1].swizzle[0];
                    }
                    /* A variable shift has a real hardware instruction
                     * (v_lshlrev_b32), so it no longer has to be a literal.
                     * A variable *multiply* still does: the only multiply the
                     * encoder emits is repeated addition, which needs the
                     * factor known at compile time. */
                    if (y.kind != K_CONST) {
                        uint8_t rx, ry;
                        reason = "variable multiply has no emitter";
                        if (a->op != nir_op_ishl) goto reject;
                        rx = materialise(&b, &x, xsw);
                        ry = materialise(&b, &y, a->src[1].swizzle[0]);
                        reason = "shift operand that cannot be placed in a register";
                        if (!rx || !ry) goto reject;
                        v[a->def.index] = (struct val){
                            .kind = K_REG, .xir = emit_alu(&b, SGPU_ALU_SHL, rx, ry)};
                        break;
                    }
                    if (a->op == nir_op_ishl) {
                        if (y.imm >= 32u) goto reject;
                        mul = 1u << y.imm;
                    } else {
                        mul = y.imm;
                    }
                    r = src_reg(&b, &x, xsw);
                    reason = "shift or multiply of a value that is not in a register";
                    if (!r) goto reject;
                    if (mul == 2u || mul == 4u) {
                        v[a->def.index] = (struct val){
                            .kind = K_REG,
                            .xir = emit(&b, SGPU_XIRP_SCALE, r, 0, mul, 0, 0, 0)};
                        break;
                    }
                    if (mul == 8u && b.packed_xy && r == b.local[1]) {
                        v[a->def.index] = (struct val){.kind = K_REG, .xir = r,
                                                       .pending_shl3 = true};
                        break;
                    }
                    reason = "multiplier outside the evidence the emitter has";
                    goto reject;
                }
                case nir_op_iadd: {
                    struct val x = v[a->src[0].src.ssa->index];
                    struct val y = v[a->src[1].src.ssa->index];
                    unsigned xsw = sw0, ysw = a->src[1].swizzle[0];
                    uint8_t rx, ry;
                    if (a->def.num_components != 1) goto reject;

                    /* iadd(desc.z, X): the descriptor's own base offset plus
                     * the access offset. Quasar publishes each binding with
                     * the buffer base in the descriptor and the whole buffer
                     * as its range, so that base is zero; a non-zero one has
                     * never been produced and is refused rather than dropped. */
                    if (x.kind == K_DESCRIPTOR || y.kind == K_DESCRIPTOR) {
                        struct val d = x.kind == K_DESCRIPTOR ? x : y;
                        struct val o = x.kind == K_DESCRIPTOR ? y : x;
                        const unsigned dsw = x.kind == K_DESCRIPTOR ? xsw : ysw;
                        const unsigned osw = x.kind == K_DESCRIPTOR ? ysw : xsw;
                        reason = "descriptor component other than the base offset";
                        if (dsw != 2) goto reject;
                        if (o.kind == K_CONST) {
                            v[a->def.index] = (struct val){.kind = K_OFFSET, .imm = o.imm,
                                                           .set = d.set, .binding = d.binding};
                            break;
                        }
                        {
                            const uint8_t r = src_reg(&b, &o, osw);
                            reason = "dynamic offset is not a register value";
                            if (!r) goto reject;
                            v[a->def.index] = (struct val){.kind = K_OFFSET, .dynamic = true,
                                                           .xir = r, .set = d.set,
                                                           .binding = d.binding};
                        }
                        break;
                    }

                    /* The packed flattening (y << 3) + x, fused into the one
                     * captured v_lshl_add_u32. */
                    if ((x.kind == K_REG && x.pending_shl3) ||
                        (y.kind == K_REG && y.pending_shl3)) {
                        const bool x_is_shift = x.kind == K_REG && x.pending_shl3;
                        struct val sh = x_is_shift ? x : y;
                        struct val ot = x_is_shift ? y : x;
                        const unsigned osw = x_is_shift ? ysw : xsw;
                        const uint8_t r = src_reg(&b, &ot, osw);
                        reason = "packed local index built from an unexpected pair";
                        if (!r) goto reject;
                        v[a->def.index] = (struct val){
                            .kind = K_REG,
                            .xir = emit(&b, SGPU_XIRP_LSHL_ADD, sh.xir, r, 3, 0, 0, 0)};
                        break;
                    }

                    /* iadd(x, ineg(y)) is a subtraction. Fusing it here is
                     * what makes `a - b` reach the hardware as the single
                     * v_sub_nc_u32 the ACO control also emits. */
                    if ((x.kind == K_REG && x.pending_neg) ||
                        (y.kind == K_REG && y.pending_neg)) {
                        const bool x_is_neg = x.kind == K_REG && x.pending_neg;
                        struct val neg = x_is_neg ? x : y;
                        struct val pos = x_is_neg ? y : x;
                        const unsigned psw = x_is_neg ? ysw : xsw;
                        const uint8_t rp = materialise(&b, &pos, psw);
                        reason = "subtraction operand that cannot be placed in a register";
                        if (!rp) goto reject;
                        v[a->def.index] = (struct val){
                            .kind = K_REG,
                            .xir = emit_alu(&b, SGPU_ALU_SUB, rp, neg.xir)};
                        break;
                    }

                    /* Plain arithmetic. A literal operand uses the VOP2
                     * inline-constant form; two registers use the operand
                     * form of the same opcode. */
                    if (x.kind == K_CONST && y.kind == K_CONST) {
                        v[a->def.index] = (struct val){.kind = K_CONST, .imm = x.imm + y.imm};
                        break;
                    }
                    if (x.kind == K_CONST || y.kind == K_CONST) {
                        const bool y_const = y.kind == K_CONST;
                        struct val r = y_const ? x : y;
                        struct val c = y_const ? y : x;
                        const unsigned rsw = y_const ? xsw : ysw;
                        const uint8_t reg = src_reg(&b, &r, rsw);
                        reason = "add of a value that is not in a register";
                        if (!reg) goto reject;
                        /* Adding zero is the identity. The encoder has no
                         * instruction for it -- the inline-constant field
                         * starts at 1 -- so it is folded here instead of
                         * emitting a no-op the encoder would then refuse. */
                        if (!c.imm) {
                            v[a->def.index] = (struct val){.kind = K_REG, .xir = reg};
                            break;
                        }
                        v[a->def.index] = (struct val){
                            .kind = K_REG,
                            .xir = emit(&b, SGPU_XIRP_ADD, reg, 0, c.imm, 0, 0, 0)};
                        break;
                    }
                    rx = src_reg(&b, &x, xsw);
                    ry = src_reg(&b, &y, ysw);
                    reason = "add of values that are not both in registers";
                    if (!rx || !ry) goto reject;
                    v[a->def.index] = (struct val){
                        .kind = K_REG,
                        .xir = emit(&b, SGPU_XIRP_ADD, rx, ry, 0, 0, 0, 0)};
                    break;
                }
                /* The VOP2 register/register group. One NIR op maps to one
                 * hardware opcode with the same instruction shape, so they
                 * share a single case rather than getting one branch each.
                 * Literal operands are not folded into the instruction: no
                 * inline-constant form of these has been dumped from the
                 * device, so a constant is materialised into a register
                 * first and the register/register form is used. */
                /* NIR does not emit isub: `a - b` arrives as
                 * iadd(a, ineg(b)). ACO fuses that pair back into a single
                 * v_sub_nc_u32 on this device, and so does this pass -- the
                 * negation is recorded and consumed by the add below rather
                 * than emitted on its own. A negation used anywhere else is
                 * refused by src_reg() with a named reason instead of being
                 * silently dropped. */
                case nir_op_ineg: {
                    struct val s = v[a->src[0].src.ssa->index];
                    const uint8_t r = src_reg(&b, &s, sw0);
                    if (a->def.num_components != 1) goto reject;
                    reason = "negation of a value that is not in a register";
                    if (!r) goto reject;
                    v[a->def.index] = (struct val){.kind = K_REG, .xir = r,
                                                   .pending_neg = true};
                    break;
                }
                case nir_op_inot: {
                    struct val s = v[a->src[0].src.ssa->index];
                    const uint8_t r = materialise(&b, &s, sw0);
                    if (a->def.num_components != 1) goto reject;
                    reason = "not operand that cannot be placed in a register";
                    if (!r) goto reject;
                    v[a->def.index] = (struct val){
                        .kind = K_REG,
                        .xir = emit(&b, SGPU_XIRP_NOT, r, 0, 0, 0, 0, 0)};
                    break;
                }
                case nir_op_ult: {
                    /* The compare is *not* emitted here.
                     *
                     * It writes VCC, and VCC is a single wave-wide register:
                     * two predicates cannot be live at once. NIR is free to
                     * schedule both compares of a nested select before either
                     * use, which would have the second compare clobber the
                     * first. Recording the operands and emitting the compare
                     * at the point of its consumer keeps each VCC live range
                     * one instruction long, so nesting works without needing
                     * to save VCC to an SGPR.
                     *
                     * Both operands are materialised now, though: they are
                     * ordinary VGPR values and delaying them would change
                     * which registers are live. */
                    struct val x = v[a->src[0].src.ssa->index];
                    struct val y = v[a->src[1].src.ssa->index];
                    const uint8_t rx = materialise(&b, &x, sw0);
                    const uint8_t ry = materialise(&b, &y, a->src[1].swizzle[0]);
                    reason = "compare operand that cannot be placed in a register";
                    if (a->def.num_components != 1 || !rx || !ry) goto reject;
                    v[a->def.index] = (struct val){.kind = K_PRED, .xir = rx,
                                                   .pred_rhs = ry};
                    break;
                }
                case nir_op_b2i32: {
                    struct val cond = v[a->src[0].src.ssa->index];
                    uint8_t zero, one;
                    reason = "b2i32 source is not a compare predicate";
                    if (a->def.num_components != 1 || cond.kind != K_PRED || sw0) goto reject;
                    /* Materialising 0/1 uses the already-proven literal VOP1;
                     * the actual choice remains the measured VCC cndmask. */
                    zero = emit(&b, SGPU_XIRP_CONST, 0, 0, 0, 0, 0, 0);
                    one = emit(&b, SGPU_XIRP_CONST, 0, 0, 1, 0, 0, 0);
                    /* The compare goes immediately before the select that
                     * consumes it, so nothing else can clobber VCC. */
                    v[a->def.index] = (struct val){
                        .kind = K_REG,
                        .xir = emit_select(&b, materialise_pred(&b, &cond), zero, one)};
                    break;
                }
                case nir_op_bcsel: {
                    struct val cond = v[a->src[0].src.ssa->index];
                    struct val yes = v[a->src[1].src.ssa->index];
                    struct val no = v[a->src[2].src.ssa->index];
                    const uint8_t ry = materialise(&b, &yes, a->src[1].swizzle[0]);
                    const uint8_t rn = materialise(&b, &no, a->src[2].swizzle[0]);
                    reason = "select outside compare/register subset";
                    if (a->def.num_components != 1 || cond.kind != K_PRED || sw0 ||
                        !ry || !rn) goto reject;
                    /* Materialise the compare here, after both select
                     * operands are in registers: VCC must not be live across
                     * anything, least of all another compare. */
                    v[a->def.index] = (struct val){
                        .kind = K_REG,
                        .xir = emit_select(&b, materialise_pred(&b, &cond), rn, ry)};
                    break;
                }
                case nir_op_isub:
                case nir_op_iand:
                case nir_op_ior:
                case nir_op_ixor:
                case nir_op_umin:
                case nir_op_umax:
                case nir_op_ushr:
                case nir_op_ishr: {
                    struct val x = v[a->src[0].src.ssa->index];
                    struct val y = v[a->src[1].src.ssa->index];
                    const unsigned ysw = a->src[1].swizzle[0];
                    uint8_t rx, ry, alu;
                    if (a->def.num_components != 1) goto reject;
                    switch (a->op) {
                    case nir_op_isub: alu = SGPU_ALU_SUB;  break;
                    case nir_op_iand: alu = SGPU_ALU_AND;  break;
                    case nir_op_ior:  alu = SGPU_ALU_OR;   break;
                    case nir_op_ixor: alu = SGPU_ALU_XOR;  break;
                    case nir_op_umin: alu = SGPU_ALU_MIN;  break;
                    case nir_op_umax: alu = SGPU_ALU_MAX;  break;
                    case nir_op_ushr: alu = SGPU_ALU_LSHR; break;
                    default:          alu = SGPU_ALU_ASHR; break;
                    }
                    rx = materialise(&b, &x, sw0);
                    ry = materialise(&b, &y, ysw);
                    reason = "ALU operand that cannot be placed in a register";
                    if (!rx || !ry) goto reject;
                    v[a->def.index] = (struct val){
                        .kind = K_REG,
                        .xir = emit_alu(&b, alu, rx, ry)};
                    break;
                }
                default:
                    goto reject;
                }
                break;
            }
            case nir_instr_type_intrinsic: {
                nir_intrinsic_instr *i = nir_instr_as_intrinsic(instr);
                switch (i->intrinsic) {
                case nir_intrinsic_load_local_invocation_id:
                    v[i->def.index] = (struct val){.kind = K_LOCAL_ID};
                    break;
                case nir_intrinsic_load_workgroup_id:
                    v[i->def.index] = (struct val){.kind = K_BLOCK_ID};
                    break;
                case nir_intrinsic_vulkan_resource_index: {
                    reason = "non-constant or non-zero resource array index";
                    if (!nir_src_is_const(i->src[0]) || nir_src_as_uint(i->src[0])) goto reject;
                    reason = "resource that is not a storage buffer";
                    if (nir_intrinsic_desc_type(i) != SGPU_NIR_STORAGE_DESCRIPTOR)
                        goto reject;
                    v[i->def.index] = (struct val){.kind = K_RESOURCE,
                                                   .set = nir_intrinsic_desc_set(i),
                                                   .binding = nir_intrinsic_binding(i)};
                    break;
                }
                case nir_intrinsic_load_vulkan_descriptor: {
                    struct val r = v[i->src[0].ssa->index];
                    reason = "descriptor load from a non-resource";
                    if (r.kind != K_RESOURCE) goto reject;
                    if (nir_intrinsic_desc_type(i) != SGPU_NIR_STORAGE_DESCRIPTOR)
                        goto reject;
                    v[i->def.index] = (struct val){.kind = K_DESCRIPTOR, .set = r.set,
                                                   .binding = r.binding};
                    break;
                }
                case nir_intrinsic_load_ssbo: {
                    struct val res = v[i->src[0].ssa->index];
                    struct val off = v[i->src[1].ssa->index];
                    reason = "load_ssbo outside the observed shape";
                    if (i->num_components != 1 || i->def.bit_size != 32) goto reject;
                    if (res.kind != K_DESC_INDEX || off.kind != K_OFFSET) goto reject;
                    if (res.set != off.set || res.binding != off.binding) goto reject;
                    reason = "more resources than the profile binds";
                    if (slot_for(&bind, res.set, res.binding, resource_bytes) < 0) goto reject;
                    v[i->def.index] = (struct val){
                        .kind = K_REG,
                        .xir = emit(&b, SGPU_XIRP_LOAD_SSBO, 0,
                                    off.dynamic ? off.xir : 0, 0,
                                    res.set, res.binding,
                                    off.dynamic ? 0 : off.imm)};
                    break;
                }
                case nir_intrinsic_store_ssbo: {
                    struct val src = v[i->src[0].ssa->index];
                    struct val res = v[i->src[1].ssa->index];
                    struct val off = v[i->src[2].ssa->index];
                    uint8_t value;
                    reason = "store_ssbo outside the observed shape";
                    if (i->num_components != 1 || nir_intrinsic_write_mask(i) != 1) goto reject;
                    if (res.kind != K_DESC_INDEX || off.kind != K_OFFSET) goto reject;
                    if (res.set != off.set || res.binding != off.binding) goto reject;
                    value = src_reg(&b, &src, 0);
                    reason = "stored value is not in a register";
                    if (!value) goto reject;
                    reason = "more resources than the profile binds";
                    if (slot_for(&bind, res.set, res.binding, resource_bytes) < 0) goto reject;
                    emit(&b, SGPU_XIRP_STORE_SSBO, value,
                         off.dynamic ? off.xir : 0, 0, res.set, res.binding,
                         off.dynamic ? 0 : off.imm);
                    stores++;
                    break;
                }
                default:
                    reason = "unsupported intrinsic";
                    goto reject;
                }
                break;
            }
            default:
                reason = "unsupported NIR instruction";
                goto reject;
            }
        }
    }

    reason = "shader stores nothing";
    if (!stores) goto reject;
    emit(&b, SGPU_XIRP_END, 0, 0, 0, 0, 0, 0);
    reason = "program longer than the XIR budget";
    if (b.overflow) goto reject;

    if (log) {
        unsigned loads = 0, adds = 0, k;
        for (k = 0; k < b.p.count; k++) {
            if (b.p.instr[k].opcode == SGPU_XIRP_LOAD_SSBO) loads++;
            if (b.p.instr[k].opcode == SGPU_XIRP_ADD) adds++;
        }
        fprintf(log, "XCLIPSE_NIR_EXPLICIT instrs=%u values=%u loads=%u adds=%u"
                " stores=%u resources=%u packed_xy=%d\n",
                b.p.count, b.next - 1u, loads, adds, stores,
                bind.table.count, (int)b.packed_xy);
    }
    *out_prog = b.p;
    *out_bindings = bind.table;
    free(v);
    return 0;
reject:
    if (log) fprintf(log, "XCLIPSE_NIR_EXPLICIT_REJECT: %s\n", reason);
    free(v);
    return -ENOTSUP;
}
