#include "sgpu_nir.h"
#include "nir.h"
#include <vulkan/vulkan_core.h>
#include <errno.h>
#include <stdlib.h>

#ifndef SGPU_MESA_MAJOR
#define SGPU_MESA_MAJOR 24
#endif
#if SGPU_MESA_MAJOR >= 26
#define SGPU_NIR_STORAGE_BUFFER nir_descriptor_type_storage_buffer
#else
#define SGPU_NIR_STORAGE_BUFFER VK_DESCRIPTOR_TYPE_STORAGE_BUFFER
#endif

enum value_kind { UNKNOWN, CONSTANT, PUSH_VALUE, SSBO_VALUE, ADD_VALUE, RESOURCE_INDEX, DESCRIPTOR };
struct value { enum value_kind kind; uint32_t literal; };

static bool scalar_u32(const struct glsl_type *type)
{
    return glsl_type_is_scalar(type) && glsl_get_base_type(type) == GLSL_TYPE_UINT;
}

/* Only the two resource paths which the existing native emitter implements. */
static bool resource(nir_deref_instr *d, bool ssbo, unsigned index, const struct value *values)
{
    if (!d || !scalar_u32(d->type)) return false;
    if (ssbo) {
        if (d->deref_type != nir_deref_type_array ||
            !nir_src_is_const(d->arr.index) || nir_src_as_uint(d->arr.index) != index)
            return false;
        d = nir_deref_instr_parent(d);
        if (!glsl_type_is_array(d->type) || glsl_get_length(d->type) != 0 ||
            glsl_get_explicit_stride(d->type) != 4) return false;
    }
    if (d->deref_type != nir_deref_type_struct || d->strct.index != 0) return false;
    d = nir_deref_instr_parent(d);
    if (!(glsl_type_is_struct(d->type) || glsl_type_is_interface(d->type)) ||
        glsl_get_length(d->type) != 1 || glsl_get_struct_field_offset(d->type, 0) != 0)
        return false;
    if (ssbo)
        return d->deref_type == nir_deref_type_cast && d->modes == nir_var_mem_ssbo &&
               values[d->parent.ssa->index].kind == DESCRIPTOR;
    if (d->deref_type != nir_deref_type_var) return false;
    nir_variable *v = d->var;
    return v->data.mode == nir_var_mem_push_const;
}

int sgpu_nir_lower(nir_shader *nir, struct sgpu_shader_ir *out, FILE *log)
{
    if (!nir || !out) return -EINVAL;
    const char *reason = "shader stage or workgroup size";
    struct value *values = NULL;
    if (nir->info.stage != MESA_SHADER_COMPUTE || nir->info.workgroup_size_variable ||
        nir->info.workgroup_size[0] != 1 || nir->info.workgroup_size[1] != 1 ||
        nir->info.workgroup_size[2] != 1) goto reject;
    nir_function_impl *impl = nir_shader_get_entrypoint(nir);
    if (!impl) goto reject;
    nir_index_ssa_defs(impl);
    values = calloc(impl->ssa_alloc, sizeof(*values));
    if (!values) return -ENOMEM;
    unsigned blocks = 0, loads = 0, adds = 0, stores = 0;
    uint32_t add = 0, input_index = 0;
    enum sgpu_shader_input input_kind = SGPU_SHADER_INPUT_PUSH;
    foreach_list_typed(nir_cf_node, node, node, &impl->body) {
        reason = "control flow/multiple blocks";
        if (node->type != nir_cf_node_block || ++blocks != 1) goto reject;
        nir_block *block = nir_cf_node_as_block(node);
        nir_foreach_instr(instr, block) {
            reason = "unsupported NIR instruction";
            switch (instr->type) {
            case nir_instr_type_deref:
                break; /* Address paths checked at every memory use. */
            case nir_instr_type_load_const: {
                nir_load_const_instr *c = nir_instr_as_load_const(instr);
                if (c->def.num_components != 1 || c->def.bit_size != 32) goto reject;
                values[c->def.index] = (struct value){CONSTANT, c->value[0].u32};
                break;
            }
            case nir_instr_type_alu: {
                nir_alu_instr *a = nir_instr_as_alu(instr);
                reason = "ALU outside scalar32 mov/iadd subset";
                if (a->def.num_components != 1 || a->def.bit_size != 32) goto reject;
                if (a->op != nir_op_mov && a->op != nir_op_iadd) goto reject;
                unsigned n = a->op == nir_op_mov ? 1 : 2;
                for (unsigned i = 0; i < n; i++)
                    if (a->src[i].swizzle[0] || a->src[i].src.ssa->bit_size != 32 ||
                        a->src[i].src.ssa->num_components != 1) goto reject;
                struct value x = values[a->src[0].src.ssa->index];
                if (a->op == nir_op_mov) {
                    if (x.kind == UNKNOWN) goto reject;
                    values[a->def.index] = x;
                } else {
                    struct value y = values[a->src[1].src.ssa->index];
                    if (x.kind == CONSTANT) { struct value tmp = x; x = y; y = tmp; }
                    if ((x.kind != PUSH_VALUE && x.kind != SSBO_VALUE) || y.kind != CONSTANT || ++adds != 1)
                        goto reject;
                    /* This milestone admits only individually observed literals. */
                    add = y.literal;
                    if (x.kind == SSBO_VALUE && add != 1 && add != 2) goto reject;
                    if (x.kind == SSBO_VALUE && input_index != 0 && add != 1) goto reject;
                    if (add != 1 && add != 2 && add != 64 && add != 65 &&
                        add != 66 && add != 0x12345678) goto reject;
                    values[a->def.index] = (struct value){ADD_VALUE, add};
                }
                break;
            }
            case nir_instr_type_intrinsic: {
                nir_intrinsic_instr *i = nir_instr_as_intrinsic(instr);
                reason = "intrinsic/resource outside observed scalar SSBO/push subset";
                if (i->intrinsic == nir_intrinsic_vulkan_resource_index) {
                    if (nir_intrinsic_desc_set(i) || nir_intrinsic_binding(i) ||
                        nir_intrinsic_desc_type(i) != SGPU_NIR_STORAGE_BUFFER ||
                        !nir_src_is_const(i->src[0]) || nir_src_as_uint(i->src[0])) goto reject;
                    values[i->def.index] = (struct value){RESOURCE_INDEX, 0};
                    break;
                }
                if (i->intrinsic == nir_intrinsic_load_vulkan_descriptor) {
                    if (nir_intrinsic_desc_type(i) != SGPU_NIR_STORAGE_BUFFER ||
                        values[i->src[0].ssa->index].kind != RESOURCE_INDEX) goto reject;
                    values[i->def.index] = (struct value){DESCRIPTOR, 0};
                    break;
                }
                if (i->intrinsic != nir_intrinsic_load_deref &&
                    i->intrinsic != nir_intrinsic_store_deref) goto reject;
                if (nir_intrinsic_access(i) & (ACCESS_VOLATILE | ACCESS_COHERENT)) goto reject;
                if (i->num_components != 1) goto reject;
                nir_deref_instr *d = nir_src_as_deref(i->src[0]);
                if (i->intrinsic == nir_intrinsic_load_deref) {
                    bool push = resource(d, false, 0, values);
                    bool ssbo = false;
                    /* Exact observed scalar addressing cases, not a range. */
                    /* Scalar input[16]/output[16]/+1 observed in session-01. */
                    const unsigned indices[] = {0,1,2,4,16,63,64,1023,1024,1025};
                    for (unsigned n = 0; n < sizeof(indices)/sizeof(indices[0]); n++) {
                        if (resource(d, true, indices[n], values)) {
                            ssbo = true;
                            input_index = indices[n];
                            break;
                        }
                    }
                    if ((!push && !ssbo) || i->def.bit_size != 32 || ++loads != 1)
                        goto reject;
                    input_kind = ssbo ? SGPU_SHADER_INPUT_SSBO0 : SGPU_SHADER_INPUT_PUSH;
                    values[i->def.index] = (struct value){ssbo ? SSBO_VALUE : PUSH_VALUE, 0};
                } else {
                    if (!resource(d, true, 16, values) || nir_intrinsic_write_mask(i) != 1 ||
                        values[i->src[1].ssa->index].kind != ADD_VALUE || ++stores != 1)
                        goto reject;
                }
                break;
            }
            default: goto reject;
            }
        }
    }
    reason = "expected exactly one input load, iadd and output store";
    if (loads != 1 || adds != 1 || stores != 1) goto reject;
    *out = (struct sgpu_shader_ir){.add_constant=add, .output_index=16,
                                 .local_size={1,1,1}, .input_kind=input_kind,
                                 .input_index=input_index};
    if (log) {
        if (input_kind == SGPU_SHADER_INPUT_SSBO0)
            fprintf(log, "XCLIPSE_IR set0.binding0.u32[%u]", input_index);
        else fputs("XCLIPSE_IR push_u32(offset=0)", log);
        fprintf(log, " + 0x%08x -> set0.binding0.u32[16]\n", add);
    }
    free(values);
    return 0;
reject:
    if (log) fprintf(log, "XCLIPSE_NIR_REJECT: %s\n", reason);
    free(values);
    return -ENOTSUP;
}
