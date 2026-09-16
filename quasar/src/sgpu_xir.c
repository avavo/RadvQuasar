#include "sgpu_xir.h"
#include "sgpu_program.h"
#include <errno.h>
#include <stdbool.h>

static bool observed_offset(uint32_t offset)
{
    switch (offset) {
    case 0: case 4: case 8: case 16: case 64: case 252: case 256:
    case 4092: case 4096: case 4100: return true;
    default: return false;
    }
}

static bool valid_ir(const struct sgpu_xir *ir)
{
    if (!ir || ir->scalar_bytes!=4 || ir->store.set || ir->store.binding ||
        ir->store.byte_offset!=64 || ir->load.set || ir->load.binding) return false;
    if (ir->input==SGPU_XIR_PUSH_U32)
        return !ir->load.byte_offset && (ir->add_constant==1 || ir->add_constant==2 ||
               ir->add_constant==64 || ir->add_constant>=65);
    return ir->input==SGPU_XIR_SSBO_U32 && observed_offset(ir->load.byte_offset) &&
        (ir->add_constant==1 || (ir->add_constant==2 && !ir->load.byte_offset));
}

int sgpu_xir_lower(const struct sgpu_shader_ir *semantic, struct sgpu_xir *out)
{
    if (!semantic || !out) return -EINVAL;
    if (semantic->local_size[0]!=1 || semantic->local_size[1]!=1 ||
        semantic->local_size[2]!=1 || semantic->output_index!=16 ||
        semantic->input_index>UINT32_MAX/4) return -ENOTSUP;
    struct sgpu_xir ir={.scalar_bytes=4,.add_constant=semantic->add_constant,
        .load={.byte_offset=semantic->input_index*4},.store={.byte_offset=64}};
    switch (semantic->input_kind) {
    case SGPU_SHADER_INPUT_PUSH: ir.input=SGPU_XIR_PUSH_U32; break;
    case SGPU_SHADER_INPUT_SSBO0: ir.input=SGPU_XIR_SSBO_U32; break;
    default: return -ENOTSUP;
    }
    if (!valid_ir(&ir)) return -ENOTSUP;
    *out=ir;
    return 0;
}

int sgpu_xir_emit(const struct sgpu_xir *ir, const struct sgpu_xir_resource *resource,
                  uint32_t *destination, size_t bytes)
{
    if (!ir || !resource || !destination || bytes<SGPU_ADD_PROGRAM_BYTES) return -EINVAL;
    if (!valid_ir(ir) || resource->set || resource->binding) return -ENOTSUP;
    /* Subtraction after size check prevents overflow in offset+access_bytes. */
    if (resource->bytes<ir->scalar_bytes ||
        ir->store.byte_offset>resource->bytes-ir->scalar_bytes ||
        (ir->input==SGPU_XIR_SSBO_U32 &&
         ir->load.byte_offset>resource->bytes-ir->scalar_bytes)) return -EINVAL;
    if (resource->bytes!=65536) return -ENOTSUP;
    if (ir->input==SGPU_XIR_SSBO_U32 && ir->load.byte_offset==64)
        return sgpu_program_emit_ssbo_inplace_add1(destination,bytes);
    if (ir->input==SGPU_XIR_SSBO_U32)
        return sgpu_program_emit_ssbo_add_resource(destination,bytes,ir->add_constant,
                                                  ir->load.byte_offset,resource->bytes);
    return sgpu_program_emit_add(destination,bytes,ir->add_constant);
}

void sgpu_xir_dump(const struct sgpu_xir *ir, const struct sgpu_xir_resource *resource,
                   FILE *log)
{
    if (!ir || !resource || !log) return;
    fprintf(log,"XCLIPSE_XIR input=%s scalar_bytes=%u add=0x%08x load=set%u.binding%u+0x%x store=set%u.binding%u+0x%x resource=set%u.binding%u bytes=%u absolute_va=none\n",
        ir->input==SGPU_XIR_PUSH_U32 ? "push" : ir->input==SGPU_XIR_SSBO_U32 ? "ssbo" : "invalid",
        ir->scalar_bytes,ir->add_constant,ir->load.set,ir->load.binding,ir->load.byte_offset,
        ir->store.set,ir->store.binding,ir->store.byte_offset,resource->set,resource->binding,resource->bytes);
}
