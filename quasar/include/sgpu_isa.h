#ifndef SGPU_ISA_H
#define SGPU_ISA_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Xclipse 940 native encoding layer. Every emitted word is either directly
 * capture-derived or a validated field change on top of a captured form, and
 * the accepted domain is exactly what the SM-S926B executed. Unknown words
 * stay unnamed: no AMD/Adreno opcode semantics are assigned. Field tables,
 * confidence levels and evidence pointers live in isa/xclipse-isa.xml. */

#define SGPU_ISA_PROGRAM_BYTES 65536u
/* Captured A->B transition. Nothing proves the hardware rejects another
 * boundary, but only this one was reproduced by the Samsung compiler. */
#define SGPU_ISA_FORM_A_LIMIT 0x1000u
/* Only proven scalar output slot; the STORE-offset experiment is pending. */
#define SGPU_ISA_STORE_BYTE 64u

enum sgpu_isa_shape {
    /* output[16] = push_u32 + immediate (2026-09-07 constants/add66 kernels). */
    SGPU_ISA_SHAPE_PUSH_ADD = 0,
    /* output[16] = ssbo0.u32[byte_offset] + immediate (SSBO capture family). */
    SGPU_ISA_SHAPE_SSBO_ADD = 1,
};

struct sgpu_isa_request {
    enum sgpu_isa_shape shape;
    uint32_t add_constant;
    /* SSBO shape: load byte offset; == SGPU_ISA_STORE_BYTE selects the proven
     * in-place alias (64KiB resource, +1 only). PUSH shape: unused. */
    uint32_t load_byte_offset;
    /* SSBO shape: proven resource sizes 65536/131072/262144. PUSH: unused. */
    uint32_t resource_bytes;
};

/* Evidence-backed domain predicates shared by XIR/NIR lowering. */
bool sgpu_isa_load_offset_valid(uint32_t byte_offset, uint32_t resource_bytes);
bool sgpu_isa_add_constant_valid(uint32_t constant, uint32_t byte_offset);
/* 1 when the load uses the inline A form, 2 for the literal-carried B form. */
unsigned sgpu_isa_load_form(uint32_t byte_offset);

/* Field-level encoders. Each writes whole instructions only, after the caller
 * validated the domain, so none of them can fail mid-instruction. */
int sgpu_isa_encode_load_imm(uint32_t byte_offset, uint32_t *words);
int sgpu_isa_encode_load_ssbo(uint32_t byte_offset, uint32_t *words);
int sgpu_isa_encode_add_imm_ssbo(uint32_t constant, uint32_t *word);
int sgpu_isa_encode_add_imm_push(uint32_t constant, uint32_t *words);
void sgpu_isa_encode_store_ssbo(uint32_t *words);

/* Instruction selection plus native encoding for the proven compositional
 * profile. Rejects everything else before touching the destination. */
int sgpu_isa_emit_program(const struct sgpu_isa_request *request,
                          uint32_t *destination, size_t bytes);
#endif