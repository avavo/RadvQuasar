#ifndef SGPU_PROGRAM_H
#define SGPU_PROGRAM_H
#include <stddef.h>
#include <stdint.h>

/* Xclipse 940 observed kernel: output[16] = push_u32 + constant.
 * Emits the verified program/metadata layout without any capture file.
 * Constants 1, 2 and 64 use observed compact forms; constants >=65 use the
 * observed full-width literal form. Other instruction families are unsupported.
 * Template provenance: constants-01/add66-01 reports, not generic AMD ISA.
 * Output has the reference metadata address; caller applies its proven VA fixup.
 * Returns negative errno on failure, leaving the destination untouched.
 */
#define SGPU_ADD_PROGRAM_BYTES 65536u
int sgpu_program_emit_add(uint32_t *destination, size_t bytes, uint32_t constant);
/* Isolated addressing experiment: scalar SSBO[16] += 1, 64KiB resource.
 * Predict the existing form-A byte-offset field at 64; aliasing is opt-in. */
int sgpu_program_emit_ssbo_inplace_add1(uint32_t *destination, size_t bytes);
/* Capture-derived, bounded SSBO[16] = SSBO[0] + {1,2}. No generic ISA claim. */
int sgpu_program_emit_ssbo_add(uint32_t *destination, size_t bytes, uint32_t constant);
/* Index 0: +1/+2; indices 1/2/4/63/64/1023/1024/1025: +1 only. No interval.
 * 1024 uses a separately captured form; no generic long-offset encoding. */
int sgpu_program_emit_ssbo_add_index(uint32_t *destination, size_t bytes,
                                   uint32_t constant, uint32_t input_index);
/* Opt-in A/B rule for scalar32, same BO/output byte64. Aligned byte offsets
 * 0..65532 except64; +1, or +2 at0 only. This is a resource bound, not ISA width.
 * A below0x1000; B otherwise. No stride/index interpretation in this function. */
int sgpu_program_emit_ssbo_add_offset(uint32_t *destination, size_t bytes,
                                    uint32_t constant, uint32_t byte_offset);
/* Explicit resource experiment: same 64KiB domain; with resource_bytes=131072/262144
 * additionally allow exactly 0x10000/0x10004/0x10008/0x1fffc. No NIR widening.
 * With 262144 additionally allow exactly 0x20000/0x20004/0x20008.
 * Programme allocation/layout stays 64KiB. Reject before mutating destination. */
int sgpu_program_emit_ssbo_add_resource(uint32_t *destination, size_t bytes,
                                      uint32_t constant, uint32_t byte_offset,
                                      uint32_t resource_bytes);
#endif
