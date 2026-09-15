#ifndef SGPU_XIR_H
#define SGPU_XIR_H
#include "sgpu_shader.h"
#include <stdio.h>

/* Hardware-facing, deliberately fixed scalar load/add/store IR. No ISA opcode
 * names, register allocation, absolute VA, descriptor bits or native templates.
 * The old semantic IR/frontends stay independent regression references. */
enum sgpu_xir_input { SGPU_XIR_PUSH_U32, SGPU_XIR_SSBO_U32 };
struct sgpu_xir_memory {
    uint32_t set, binding, byte_offset;
};
struct sgpu_xir {
    enum sgpu_xir_input input;
    uint32_t scalar_bytes, add_constant;
    struct sgpu_xir_memory load, store;
};
/* Binding-time contract, separate from shader addressing; only the existing
 * 64KiB NIR profile is enabled here. Larger direct-encoder tests remain opt-in
 * through their own API and do not widen this interface automatically. */
struct sgpu_xir_resource { uint32_t set, binding, bytes; };
/* Both calls fail closed and leave their output/destination unchanged on error. */
int sgpu_xir_lower(const struct sgpu_shader_ir *semantic, struct sgpu_xir *out);
int sgpu_xir_emit(const struct sgpu_xir *ir, const struct sgpu_xir_resource *resource,
                  uint32_t *destination, size_t bytes);
void sgpu_xir_dump(const struct sgpu_xir *ir, const struct sgpu_xir_resource *resource,
                   FILE *log);
#endif
