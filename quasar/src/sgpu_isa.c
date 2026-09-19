#include "sgpu_isa.h"
#include "sgpu_program.h"
#include <errno.h>
#include <string.h>

/* Xclipse 940 native encoding layer, capture-derived.
 *
 * Single source of truth for bytes stays in sgpu_program.c (golden emitters
 * proven on SM-S926B). This file adds evidence-backed domain predicates and
 * field-level encoders so the compositional XIR path (sgpu_xirp.c) can stop
 * duplicating template knowledge. No AMD/GFX opcode semantics are assigned;
 * every word below is verbatim from captures listed in isa/xclipse-isa.xml.
 *
 * Provenance:
 *   prefix {b080400a,bf840003,be804780}: identical in every captured
 *     arithmetic kernel (5+ captures). Semantics unknown.
 *   SSBO load form A (offset < 0x1000): word @0x1c = 0xe0500000|offset.
 *     Offsets 0,4,8,252,4092/4096 executed.
 *   SSBO load form B (offset >= 0x1000): literal word @0x1c = offset plus
 *     fixed {7e0002ff,...,80400000,...}. Offsets 0x1000/0x1004/0xfffc/
 *     0x1fffc/0x20000/0x20004/0x20008 executed.
 *   ADD push compact {1:0x80008102,2:0x80008202,64:0x8000c002} + literal
 *     0x8000ff02 + DWORD for >=65 (0x12345678 capture differs from +66 only
 *     by the literal). GPU-proven with readback.
 *   ADD ssbo selector {+1:0x4a000081,+2:0x4a000082} (@0x28 A, @0x30 B);
 *     +2 only proven at offset 0.
 *   SSBO store pair {0xe0684040,0x80000000}: only ever observed targeting
 *     byte 64; never varied, stays fixed (BLOCKER #1: store offset).
 *   CONST -> reg without prior load: no evidence (BLOCKER #2).
 *   suffix, 64x 0xbf9f0000 padding, metadata @0x140..0x14c: identical across
 *     captures.
 */

static bool resource_size_valid(uint32_t resource_bytes)
{
    return resource_bytes == 65536 || resource_bytes == 131072 ||
           resource_bytes == 262144;
}

bool sgpu_isa_load_offset_valid(uint32_t byte_offset, uint32_t resource_bytes)
{
    if (!resource_size_valid(resource_bytes)) return false;
    if (byte_offset & 3) return false;
    if (byte_offset == SGPU_ISA_STORE_BYTE) return false;
    if (byte_offset + 4 < byte_offset) return false;
    if (byte_offset + 4 > resource_bytes) {
        /* Explicit large anchors proven with bigger resources; same list as
         * the golden emitter so predicates and bytes never diverge. */
        switch (byte_offset) {
        case 0x10000: case 0x10004: case 0x10008: case 0x1fffc:
            return resource_bytes == 131072 || resource_bytes == 262144;
        case 0x20000: case 0x20004: case 0x20008:
            return resource_bytes == 262144;
        default:
            return false;
        }
    }
    return true;
}

bool sgpu_isa_add_constant_valid(uint32_t constant, uint32_t byte_offset)
{
    (void)byte_offset;
    /* PUSH domain (sgpu_program_emit_add): compact 1/2/64 plus full-width
     * literal form >=65. The SSBO path narrows this further in
     * sgpu_isa_emit_program/encode_ssbo (+1, or +2 at offset 0). */
    return constant == 1 || constant == 2 || constant == 64 || constant >= 65;
}

unsigned sgpu_isa_load_form(uint32_t byte_offset)
{
    return byte_offset < SGPU_ISA_FORM_A_LIMIT ? 1 : 2;
}

int sgpu_isa_encode_load_imm(uint32_t byte_offset, uint32_t *words)
{
    (void)byte_offset;
    (void)words;
    /* Formerly "BLOCKER #2: no capture shows a literal materialized into a
     * register". That is no longer true: the captured form-B load kernel
     * executes v_mov_b32 v0, literal (0x7e0002ff + DWORD) to build a byte
     * offset, and sgpu_xirp.c now emits it for SGPU_XIRP_CONST behind the
     * const_value profile flag. This legacy helper has its own callers and
     * its own regression expectations, so it stays fail-closed; use the
     * compositional path instead. */
    return -ENOTSUP;
}

int sgpu_isa_encode_load_ssbo(uint32_t byte_offset, uint32_t *words)
{
    if (!words) return -EINVAL;
    if (byte_offset & 3) return -EINVAL;
    if (byte_offset < SGPU_ISA_FORM_A_LIMIT)
        words[0] = 0xe0500000u | byte_offset;
    else
        words[0] = byte_offset;
    return 0;
}

int sgpu_isa_encode_add_imm_ssbo(uint32_t constant, uint32_t *word)
{
    if (!word) return -EINVAL;
    if (constant == 1) {
        word[0] = 0x4a000081u;
        return 0;
    }
    /* +2 only proven at load offset 0; the caller enforces the offset. */
    if (constant == 2) {
        word[0] = 0x4a000082u;
        return 0;
    }
    return -ENOTSUP;
}

int sgpu_isa_encode_add_imm_push(uint32_t constant, uint32_t *words)
{
    if (!words) return -EINVAL;
    switch (constant) {
    case 1: words[0] = 0x80008102u; return 1;
    case 2: words[0] = 0x80008202u; return 1;
    case 64: words[0] = 0x8000c002u; return 1;
    default:
        if (constant < 65) return -ENOTSUP;
        words[0] = 0x8000ff02u;
        words[1] = constant;
        return 2;
    }
}

void sgpu_isa_encode_store_ssbo(uint32_t *words)
{
    /* SSBO store pair only; PUSH store uses 0x80010000 in the second word.
     * Placement (@0x34 A / @0x38 B region) is the caller's responsibility;
     * this helper only guarantees the proven fixed words. */
    if (!words) return;
    words[0] = 0xe0684040u;
    words[1] = 0x80000000u;
}

int sgpu_isa_emit_program(const struct sgpu_isa_request *request,
                          uint32_t *destination, size_t bytes)
{
    if (!request || !destination || bytes < SGPU_ISA_PROGRAM_BYTES)
        return -EINVAL;
    switch (request->shape) {
    case SGPU_ISA_SHAPE_PUSH_ADD:
        if (!sgpu_isa_add_constant_valid(request->add_constant, 0))
            return -ENOTSUP;
        return sgpu_program_emit_add(destination, bytes,
                                     request->add_constant);
    case SGPU_ISA_SHAPE_SSBO_ADD: {
        uint32_t off = request->load_byte_offset;
        uint32_t c = request->add_constant;
        if (!sgpu_isa_load_offset_valid(off, request->resource_bytes))
            return (off & 3) || off + 4 < off ||
                   off + 4 > request->resource_bytes ? -EINVAL : -ENOTSUP;
        if (c != 1 && !(c == 2 && off == 0)) return -ENOTSUP;
        return sgpu_program_emit_ssbo_add_resource(destination, bytes, c, off,
                                                   request->resource_bytes);
    }
    default:
        return -ENOTSUP;
    }
}
