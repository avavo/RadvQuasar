#ifndef SGPU_XIR_PROG_H
#define SGPU_XIR_PROG_H
#include "sgpu_shader.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/* Compositional XIR: an SSA value-based instruction list, one level above the
 * legacy fixed-shape struct sgpu_xir. Hardware-facing but structure-only: no
 * ISA opcode names, registers or absolute VA appear at this level. Value id 0
 * is reserved as "none"; operands start at 1. */
enum sgpu_xirp_opcode {
    SGPU_XIRP_CONST       = 1, /* dst = imm                             */
    SGPU_XIRP_LOAD_PUSH   = 2, /* dst = push_u32[byte_offset]           */
    SGPU_XIRP_LOAD_SSBO   = 3, /* dst = u32 at set.binding+byte_offset  */
    SGPU_XIRP_ADD         = 4, /* dst = src0 + (src1 ? src1 : imm)      */
    SGPU_XIRP_STORE_SSBO  = 5, /* u32 at set.binding+byte_offset = src0 */
    SGPU_XIRP_END         = 6,
    /* dst = the per-lane value the hardware places in v0 at wave launch.
     * Named for what it is expected to be, not for what is proven: whether
     * that value is the local invocation index is exactly what the dispatch
     * geometry experiment measures. Costs no instruction to "read". */
    SGPU_XIRP_LOAD_LOCAL_ID_X = 7,
    /* dst = src0 * imm, imm in {2,4}. Emitted only as repeated
     * v_add_nc_u32 dst, src, src — the one ALU opcode this backend has
     * hardware evidence for — with the VGPR form of the src0 operand field.
     * No shift instruction is invented. */
    SGPU_XIRP_SCALE = 8,
    SGPU_XIRP_LSHR_IMM = 9, /* dst = src0 >> imm (logical)              */
    SGPU_XIRP_AND_IMM = 10, /* dst = src0 & imm                         */
    SGPU_XIRP_LSHL_ADD = 11,/* dst = (src0 << imm) + src1               */
    /* dst = alu(src0, src1), with the operation named by .alu. One opcode
     * rather than one per operation: every member of the group below is the
     * same instruction shape with a different opcode field, and the encodings
     * were all read from ACO binaries compiled for this SM-S926B. */
    SGPU_XIRP_ALU = 12,
    /* New instruction shapes measured on the SM-S926B.  CMP writes the
     * wave predicate (VCC), not a VGPR; SELECT consumes that predicate and
     * chooses src2 when true, src1 when false. */
    SGPU_XIRP_NOT = 13,       /* dst = ~src0, VOP1 v_not_b32             */
    SGPU_XIRP_CMP_ULT = 14,   /* predicate dst = src0 < src1, VOPC       */
    SGPU_XIRP_SELECT = 15,    /* dst = src0 ? src2 : src1, VOP2 cndmask */
    /* dst = workgroup_id.x, copied from the measured system SGPR s3 before
     * descriptor loads overwrite it. */
    SGPU_XIRP_LOAD_WORKGROUP_ID_X = 16,
};
#define SGPU_XIRP_OPCODE_LAST SGPU_XIRP_LOAD_WORKGROUP_ID_X

/* Operations SGPU_XIRP_ALU can name.
 *
 * Every encoding here came from `RADV_QUASAR_DUMP_ACO=1` on the SM-S926B:
 * one GLSL shader per operation, compiled by ACO in the same ICD, and the
 * operand fields read out of the emitted words. None of it is carried over
 * from a discrete AMD part or from the Xclipse 920.
 *
 * Note the shifts: the hardware instructions are the *reverse* forms
 * (v_lshlrev_b32 and friends), so the shift amount sits in src0 and the value
 * being shifted in vsrc1. The encoder swaps them explicitly rather than
 * assuming the operand order is symmetric with the add. */
enum sgpu_xirp_alu {
    SGPU_ALU_SUB = 1,  /* v_sub_nc_u32   VOP2 0x26 */
    SGPU_ALU_AND,      /* v_and_b32      VOP2 0x1b */
    SGPU_ALU_OR,       /* v_or_b32       VOP2 0x1c */
    SGPU_ALU_XOR,      /* v_xor_b32      VOP2 0x1d */
    SGPU_ALU_MIN,      /* v_min_u32      VOP2 0x13 */
    SGPU_ALU_MAX,      /* v_max_u32      VOP2 0x14 */
    SGPU_ALU_SHL,      /* v_lshlrev_b32  VOP2 0x18, operands reversed */
    SGPU_ALU_LSHR,     /* v_lshrrev_b32  VOP2 0x19, operands reversed */
    SGPU_ALU_ASHR,     /* v_ashrrev_i32  VOP2 0x1a, operands reversed */
    SGPU_ALU_LAST = SGPU_ALU_ASHR,
};

/* Virtual values.  These names remain for source compatibility with the
 * first builders, but they no longer imply a physical VGPR or a role.  In
 * particular VALUE_ADDR is not tied to v1.  A LOAD or STORE carries any
 * allocated address value in src1; 0 selects byte_offset instead. */
#define SGPU_XIRP_VALUE_MAIN 1u
#define SGPU_XIRP_VALUE_ALU  2u
#define SGPU_XIRP_VALUE_ADDR 3u

/* Program budget, not a hardware limit. It bounded the shaders the fixed-shape
 * encoder could express; with a sequential encoder the only reason to keep it
 * small is the fixed-size struct, so it is sized to let a shader actually
 * exercise the allocator past a handful of live values. A program that exceeds
 * it is refused with a named reason, never truncated. */
#define SGPU_XIRP_MAX_INSTRS 40
#define SGPU_XIRP_MAX_VALUE_ID 32u
#define SGPU_XIRP_MAX_VGPRS 16u

struct sgpu_xirp_instr {
    uint8_t opcode;            /* enum sgpu_xirp_opcode */
    uint8_t dst, src0, src1;   /* SSA value ids; 0 = unused/immediate   */
    uint32_t imm;              /* ADD immediate or CONST literal        */
    uint32_t set, binding;     /* resource contract of the op           */
    uint32_t byte_offset;      /* push/ssbo byte address of the access  */
    /* enum sgpu_xirp_alu, only for SGPU_XIRP_ALU. Deliberately last: several
     * builders still use positional initialisers, and appending keeps them
     * correct with this field defaulting to zero. */
    uint8_t alu;
    /* Third source, currently only SGPU_XIRP_SELECT's true value. Appended
     * after .alu so older positional initialisers keep their meaning. */
    uint8_t src2;
};

struct sgpu_xirp_program {
    struct sgpu_xirp_instr instr[SGPU_XIRP_MAX_INSTRS];
    uint8_t count; /* includes the final SGPU_XIRP_END */
};

/* Small linear-scan allocation result.  physical[v] is the VGPR assigned to
 * virtual value v, or 0xff when v does not exist.  LOAD_LOCAL_ID_X is an
 * explicit pre-coloured input in v0; all other values are allocated from
 * live ranges and may reuse a VGPR after its last use. */
struct sgpu_xirp_allocation {
    uint8_t physical[SGPU_XIRP_MAX_VALUE_ID + 1u];
    uint8_t live_start[SGPU_XIRP_MAX_VALUE_ID + 1u];
    uint8_t live_end[SGPU_XIRP_MAX_VALUE_ID + 1u];
    uint8_t num_vgprs;
};

/* Allocate virtual values over at most max_vgprs physical registers.
 * Returns -ENOTSUP when the live set does not fit (spilling is deliberately
 * not implemented), and -EINVAL for malformed/non-SSA programs.  Output is
 * unchanged on failure. */
int sgpu_xirp_allocate(const struct sgpu_xirp_program *program,
                       uint8_t max_vgprs,
                       struct sgpu_xirp_allocation *out);

/* Binding-time resource contract, identical rules to the legacy XIR layer. */
struct sgpu_xirp_resource { uint32_t set, binding, bytes; };

/* General resource table. Each entry is one descriptor the runtime publishes,
 * in table order: entry i lives at descriptor-table byte offset i*16. An
 * instruction names its resource by (set, binding); the encoder resolves that
 * to a table slot and fails closed when the pair is not bound. This replaces
 * the implicit "binding 0 only" contract without adding a second code path:
 * a one-entry table is exactly the previously proven configuration. */
/* Slot i occupies s[4i:4i+3], so four slots reach s15. The SGPR budget, not
 * the encoding, is what bounds this; the descriptor load is the same SMEM
 * instruction with a different sdata field. Slots 0 and 1 have executed. */
#define SGPU_XIRP_MAX_RESOURCES 4
#define SGPU_XIRP_DESCRIPTOR_STRIDE 16u
struct sgpu_xirp_bindings {
    struct sgpu_xirp_resource resource[SGPU_XIRP_MAX_RESOURCES];
    uint8_t count;
};

/* Profile limits, stated in one place rather than scattered through the
 * encoder. None of them is a claim about the hardware; they record what the
 * SM-S926B has executed. */
#define SGPU_XIRP_PROFILE_RESOURCE_BYTES 65536u
/* Default store slot. The MUBUF store offset field itself is confirmed:
 * 2026-09-19-two-ssbo-01 executed stores at byte 0 and byte 64. Offsets in
 * between are encodable but have not individually run, so they stay behind
 * the profile opt-in. */
#define SGPU_XIRP_PROVEN_STORE_BYTE 64u
/* MUBUF offsets are 12 bits; beyond this the load needs the literal form,
 * which is only reproduced for the single-resource configuration. */
#define SGPU_XIRP_FORM_A_LIMIT 0x1000u

/* Opt-in for encodings outside the default proven subset. A NULL profile
 * keeps the single-resource, store-at-byte-64 configuration that the whole
 * regression history rests on, so a caller cannot widen the domain by
 * accident. Both mechanisms below are now confirmed on the SM-S926B
 * (2026-09-19-two-ssbo-01); the flags remain because the confirmation covers
 * specific operands, not the whole field range. */
struct sgpu_xirp_profile {
    /* Store offsets other than SGPU_XIRP_PROVEN_STORE_BYTE.
     * Executed: byte 0 and byte 64. Field: MUBUF dword0 bits[11:0]. */
    bool store_byte_offset;
    /* Descriptor-table slot 1 (SMEM offset 0x10 into s[4:7], MUBUF srsrc=1).
     * Executed: load from slot 0 with store to slot 1, over four distinct
     * BOs, including rebinding either slot. */
    bool second_descriptor;
    /* SGPU_XIRP_LOAD_LOCAL_ID_X. Emits no new instruction word — it stores
     * whatever wave launch left in v0 — but the resulting program shape has
     * no buffer load at all. Confirmed by 2026-09-19-dispatch-01. */
    bool local_id_x;
    /* SGPU_XIRP_CONST. Materialises a literal with v_mov_b32 v0, imm. The
     * word 0x7e0002ff is not new — the captured form-B load kernel already
     * executes it to build a byte offset — but using it to feed a store,
     * with no buffer load in the program, is a shape that has not run. */
    bool const_value;
    /* SGPU_XIRP_SCALE. Uses v_add_nc_u32 with the VGPR form of src0
     * (0x100 + n) and, for the address register, a non-zero vdst. The opcode
     * is the already proven one; what is unproven is the operand encoding
     * and writing a VGPR other than v0. */
    bool scale_address;
    /* src1 on a LOAD or STORE: take the byte address from a register instead
     * of the immediate offset field. The captured form-B load kernel already
     * executes this addressing mode for loads (dword1 bit 22 set, address in
     * v0); using it on a store, and with v1, is the inference. */
    bool vaddr_addressing;
    /* Packed GFX11 local ids, currently only the measured 8x8x1 flattening
     * sequence (x = packed[2:0], y = packed[12:10]). */
    bool local_id_xy_8x8;
    /* SGPU_XIRP_ADD with src1 set: v_add_nc_u32 with two distinct VGPR
     * operands. The opcode has executed with an inline constant and with
     * src0 == src1 (the address doubling); two different registers is an
     * operand-field generalisation of those, and the flag stays separate
     * until the device has run it. */
    bool add_reg_reg;
    /* SGPU_XIRP_ALU: the VOP2 register/register group (sub, and, or, xor,
     * min, max and the three reverse shifts). Each opcode was read from an
     * ACO binary compiled for this device; the flag keeps them behind an
     * opt-in until the device has executed the Quasar-emitted form. */
    bool alu_vop2;
    /* SGPU_XIRP_ADD with an inline constant above 64: v_add_nc_u32 with
     * src0=255 and a trailing literal DWORD. Measured on this device by an
     * ACO constant sweep, and a second instruction word, so it carries its
     * own opt-in. */
    bool add_literal;
    /* VOP1 v_not_b32, opcode 0x37, measured by ACO on this device. */
    bool alu_vop1;
    /* VOPC v_cmp_lt_u32 into VCC followed by VOP2 v_cndmask_b32. */
    bool compare_select;
    /* TGID_X_EN with the x id delivered in s3 after three user SGPRs. */
    bool workgroup_id_x;
};

/* Fail-closed lowering of the legacy semantic IR into a compositional program:
 * [LOAD_PUSH|LOAD_SSBO] -> ADD -> STORE_SSBO -> END. Output unchanged on error. */
int sgpu_xirp_lower(const struct sgpu_shader_ir *semantic,
                    struct sgpu_xirp_program *out);

/* Build a general LOAD -> [ADD] -> STORE program over named resources.  The
 * ADD is omitted entirely when add_constant has no value (pure copy).  This
 * is the composition entry point: it hardcodes no binding, offset or slot. */
int sgpu_xirp_build(uint32_t load_set, uint32_t load_binding, uint32_t load_offset,
                    bool has_add, uint32_t add_constant,
                    uint32_t store_set, uint32_t store_binding, uint32_t store_offset,
                    struct sgpu_xirp_program *out);

/* Address-arithmetic builders, one per validation stage.
 *
 * 1. scale only: resource[binding][store_offset] = local_id_x * scale.
 *    Proves the VGPR operand form of v_add_nc_u32 without involving any new
 *    addressing mode: the store target is still a constant offset. */
int sgpu_xirp_build_scaled_id(uint32_t scale, uint32_t store_set, uint32_t store_binding,
                              uint32_t store_offset, struct sgpu_xirp_program *out);

/* 2. per-lane store: resource[binding][local_id_x * 4] = local_id_x.
 *    Each lane writes its own slot, so the guard scan can count the lanes
 *    and check every value instead of only the winner of a race. */
int sgpu_xirp_build_lane_index(uint32_t store_set, uint32_t store_binding,
                               struct sgpu_xirp_program *out);

/* 3. the whole thing: store[local_id_x*4] = load[local_id_x*4] + constant,
 *    across the two bindings already proven. */
int sgpu_xirp_build_lane_add(uint32_t load_set, uint32_t load_binding,
                             uint32_t add_constant, uint32_t store_set,
                             uint32_t store_binding, struct sgpu_xirp_program *out);

/* 8x8x1 packed-local-id variant of the same kernel.  It flattens
 * index=y*8+x from the measured GFX11 packed v0 launch value. */
int sgpu_xirp_build_lane_add_xy8(uint32_t load_set, uint32_t load_binding,
                                 uint32_t add_constant, uint32_t store_set,
                                 uint32_t store_binding, struct sgpu_xirp_program *out);

/* Build "resource[store_binding][store_offset] = value". No load and no ALU;
 * the literal is materialised into the value register directly. */
int sgpu_xirp_build_const(uint32_t value, uint32_t store_set, uint32_t store_binding,
                          uint32_t store_offset, struct sgpu_xirp_program *out);

/* Build "resource[store_binding][store_offset] = <v0 at wave launch>". No
 * load and no ALU: the only observable is the dispatch geometry. */
int sgpu_xirp_build_local_id_x(uint32_t store_set, uint32_t store_binding,
                               uint32_t store_offset, struct sgpu_xirp_program *out);

/* Instruction selection + encoding against a resource table. Destination is
 * left unchanged on error. Returns -ENOTSUP for shapes and fields with no
 * captured encoding rather than guessing, and -EINVAL for domain violations
 * (unbound resource, misaligned or out-of-range offset, bad program shape). */
int sgpu_xirp_encode_bindings(const struct sgpu_xirp_program *program,
                              const struct sgpu_xirp_bindings *bindings,
                              uint32_t *destination, size_t bytes);

/* Same, with explicit opt-in for the not-yet-executed encodings above. A NULL
 * profile is identical to sgpu_xirp_encode_bindings(). */
int sgpu_xirp_encode_profile(const struct sgpu_xirp_program *program,
                             const struct sgpu_xirp_bindings *bindings,
                             const struct sgpu_xirp_profile *profile,
                             uint32_t *destination, size_t bytes);

/* Same, and additionally reports what the emitted program requires: register
 * high-water marks, LDS, scratch, executable size and which launch values it
 * reads.  That report is the only input the COMPUTE_PGM_RSRC derivation in
 * sgpu_config.h takes from the shader, so no launch field is ever a constant
 * carried over from an earlier kernel.  `usage` may be NULL. */
struct sgpu_shader_usage;
int sgpu_xirp_encode_usage(const struct sgpu_xirp_program *program,
                           const struct sgpu_xirp_bindings *bindings,
                           const struct sgpu_xirp_profile *profile,
                           uint32_t *destination, size_t bytes,
                           struct sgpu_shader_usage *usage);

/* Single-resource form, kept so every existing caller and regression stays
 * byte-identical: equivalent to a one-entry table. */
int sgpu_xirp_encode(const struct sgpu_xirp_program *program,
                     const struct sgpu_xirp_resource *resource,
                     uint32_t *destination, size_t bytes);

void sgpu_xirp_dump(const struct sgpu_xirp_program *program,
                    const struct sgpu_xirp_resource *resource, FILE *log);
void sgpu_xirp_dump_bindings(const struct sgpu_xirp_program *program,
                             const struct sgpu_xirp_bindings *bindings, FILE *log);
#endif
