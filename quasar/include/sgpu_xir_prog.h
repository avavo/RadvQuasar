#ifndef SGPU_XIR_PROG_H
#define SGPU_XIR_PROG_H
#include "sgpu_shader.h"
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
};

#define SGPU_XIRP_MAX_INSTRS 8

struct sgpu_xirp_instr {
    uint8_t opcode;            /* enum sgpu_xirp_opcode */
    uint8_t dst, src0, src1;   /* SSA value ids; 0 = unused/immediate   */
    uint32_t imm;              /* ADD immediate or CONST literal        */
    uint32_t set, binding;     /* resource contract of the op           */
    uint32_t byte_offset;      /* push/ssbo byte address of the access  */
};

struct sgpu_xirp_program {
    struct sgpu_xirp_instr instr[SGPU_XIRP_MAX_INSTRS];
    uint8_t count; /* includes the final SGPU_XIRP_END */
};

/* Binding-time resource contract, identical rules to the legacy XIR layer. */
struct sgpu_xirp_resource { uint32_t set, binding, bytes; };

/* Fail-closed lowering of the legacy semantic IR into a compositional program:
 * [LOAD_PUSH|LOAD_SSBO] -> ADD -> STORE_SSBO -> END. Output unchanged on error. */
int sgpu_xirp_lower(const struct sgpu_shader_ir *semantic,
                    struct sgpu_xirp_program *out);

/* Instruction selection + encoding. Currently proven program shape only:
 * LOAD (PUSH or SSBO) + ADD (reg+imm) + STORE_SSBO(byte 64) + END, resource
 * set0.binding0, 64KiB. Returns -ENOTSUP for unproven shapes (CONST, reg+reg)
 * instead of guessing encodings. Destination unchanged on error. */
int sgpu_xirp_encode(const struct sgpu_xirp_program *program,
                     const struct sgpu_xirp_resource *resource,
                     uint32_t *destination, size_t bytes);

void sgpu_xirp_dump(const struct sgpu_xirp_program *program,
                    const struct sgpu_xirp_resource *resource, FILE *log);
#endif