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

enum kind {
    K_NONE = 0,
    K_CONST,       /* a 32-bit literal                                   */
    K_LOCAL_ID,    /* load_local_invocation_id, vector                   */
    K_LOCAL_X,     /* scalar local x                                     */
    K_LOCAL_Y,     /* scalar local y                                     */
    K_LOCAL_Y_X8,  /* local y * 8 for the 8x8x1 profile                  */
    K_LOCAL_XY8,   /* flattened local index y*8+x                        */
    K_RESOURCE,    /* vulkan_resource_index, carries set/binding         */
    K_DESCRIPTOR,  /* load_vulkan_descriptor, carries set/binding        */
    K_DESC_INDEX,  /* vec2(desc.x, desc.y): names the resource, nothing more */
    K_SCALED_ID,   /* local_invocation_id.x << shift                     */
    K_OFFSET,      /* byte offset: static, or the scaled invocation id   */
    K_LOADED,      /* the value a load_ssbo produced                     */
    K_SUM,         /* loaded value + literal                             */
};

struct val {
    enum kind kind;
    uint32_t imm;          /* K_CONST literal, K_SCALED_ID scale, K_OFFSET static offset */
    uint32_t set, binding; /* K_RESOURCE / K_DESCRIPTOR / K_DESC_INDEX  */
    bool dynamic;          /* K_OFFSET came from the invocation id      */
    bool xy8;              /* dynamic value uses the packed 8x8 profile */
};

struct bindings_builder {
    struct sgpu_xirp_bindings table;
    bool used;
};

/* Descriptor slots follow the binding number, which is exactly the mapping
 * the proven runs used: binding 0 -> slot 0 (table byte 0), binding 1 ->
 * slot 1 (table byte 16). */
static int slot_for(struct bindings_builder *b, uint32_t set, uint32_t binding,
                    uint32_t bytes)
{
    unsigned i;
    for (i = 0; i < b->table.count; i++)
        if (b->table.resource[i].set == set && b->table.resource[i].binding == binding)
            return (int)i;
    if (b->table.count >= SGPU_XIRP_MAX_RESOURCES) return -1;
    /* Keep the table ordered by (set, binding) so a slot is a stable function
     * of the binding rather than of the order instructions happen to appear. */
    for (i = b->table.count; i > 0; i--) {
        const struct sgpu_xirp_resource *p = &b->table.resource[i - 1];
        if (p->set < set || (p->set == set && p->binding < binding)) break;
        b->table.resource[i] = *p;
    }
    b->table.resource[i].set = set;
    b->table.resource[i].binding = binding;
    b->table.resource[i].bytes = bytes;
    b->table.count++;
    return (int)i;
}

int sgpu_nir_lower_explicit(struct nir_shader *nir, struct sgpu_xirp_program *out_prog,
                            struct sgpu_xirp_bindings *out_bindings, uint32_t resource_bytes,
                            FILE *log)
{
    const char *reason = "shader stage";
    struct val *v = NULL;
    struct bindings_builder bind;
    /* Everything the walk learns about the one load/add/store it accepts. */
    bool have_load = false, have_store = false, have_add = false;
    bool load_dynamic = false, store_dynamic = false;
    bool load_xy8 = false, store_xy8 = false;
    uint32_t load_set = 0, load_binding = 0, load_offset = 0;
    uint32_t store_set = 0, store_binding = 0, store_offset = 0;
    uint32_t add_imm = 0, id_scale = 0;
    unsigned blocks = 0;

    if (!nir || !out_prog || !out_bindings) return -EINVAL;
    memset(&bind, 0, sizeof(bind));
    if (nir->info.stage != MESA_SHADER_COMPUTE) goto reject;
    reason = "variable workgroup size";
    if (nir->info.workgroup_size_variable) goto reject;
    const bool group_xy8 = nir->info.workgroup_size[0] == 8 &&
                           nir->info.workgroup_size[1] == 8 &&
                           nir->info.workgroup_size[2] == 1;
    reason = "workgroup shape outside X-only or measured 8x8x1";
    if (!group_xy8 && (nir->info.workgroup_size[1] != 1 ||
                       nir->info.workgroup_size[2] != 1)) goto reject;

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
                reason = "ALU outside the observed shape";
                if (a->def.bit_size != 32) goto reject;
                switch (a->op) {
                case nir_op_mov: {
                    if (a->def.num_components != 1) goto reject;
                    struct val s = v[a->src[0].src.ssa->index];
                    const unsigned sw = a->src[0].swizzle[0];
                    if (s.kind == K_NONE) goto reject;
                    /* A bare descriptor component. Only the base offset (.z)
                     * means anything on its own, and it means the same as
                     * iadd(desc.z, 0) below: a constant offset of zero from
                     * the buffer base. NIR produces this form whenever the
                     * per-lane term folds away -- a workgroup of one
                     * invocation, for instance, where the invocation index is
                     * the constant 0. Taking .x or .y alone would name half a
                     * descriptor address and is refused. */
                    if (s.kind == K_DESCRIPTOR) {
                        reason = "descriptor component other than the base offset";
                        if (sw != 2) goto reject;
                        v[a->def.index] = (struct val){.kind = K_OFFSET, .dynamic = false,
                                                       .imm = 0, .set = s.set,
                                                       .binding = s.binding};
                        break;
                    }
                    /* Every other value this pass tracks is scalar, so a
                     * non-zero swizzle would be reading a component that was
                     * never defined. */
                    if (s.kind == K_LOCAL_ID) {
                        reason = "local-id component outside the workgroup profile";
                        if (sw == 0) s.kind = K_LOCAL_X;
                        else if (sw == 1 && group_xy8) s.kind = K_LOCAL_Y;
                        else goto reject;
                        v[a->def.index] = s;
                        break;
                    }
                    reason = "swizzled move of a scalar value";
                    if (sw != 0) goto reject;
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
                case nir_op_ishl: {
                    struct val s = v[a->src[0].src.ssa->index];
                    struct val k = v[a->src[1].src.ssa->index];
                    const unsigned sw = a->src[0].swizzle[0];
                    if (a->def.num_components != 1) goto reject;
                    if (s.kind == K_LOCAL_ID) {
                        if (sw == 0) s.kind = K_LOCAL_X;
                        else if (sw == 1 && group_xy8) s.kind = K_LOCAL_Y;
                        else goto reject;
                    } else if (sw != 0) goto reject;
                    if (s.kind == K_LOCAL_Y && k.kind == K_CONST && k.imm == 3) {
                        v[a->def.index] = (struct val){.kind = K_LOCAL_Y_X8, .xy8 = true};
                    } else if ((s.kind == K_LOCAL_X || s.kind == K_LOCAL_XY8) &&
                               k.kind == K_CONST && k.imm == 2) {
                        v[a->def.index] = (struct val){.kind = K_SCALED_ID, .imm = 4,
                                                       .xy8 = s.kind == K_LOCAL_XY8};
                    } else {
                        reason = "local index shift outside X or measured 8x8x1";
                        goto reject;
                    }
                    break;
                }
                case nir_op_imul: {
                    struct val x = v[a->src[0].src.ssa->index];
                    struct val y = v[a->src[1].src.ssa->index];
                    if (x.kind == K_CONST) { struct val t = x; x = y; y = t; }
                    if (x.kind == K_LOCAL_ID && a->src[0].swizzle[0] == 1 && group_xy8)
                        x.kind = K_LOCAL_Y;
                    reason = "multiply outside measured local-y times 8";
                    if (x.kind != K_LOCAL_Y || y.kind != K_CONST || y.imm != 8)
                        goto reject;
                    v[a->def.index] = (struct val){.kind = K_LOCAL_Y_X8, .xy8 = true};
                    break;
                }
                case nir_op_iadd: {
                    struct val x = v[a->src[0].src.ssa->index];
                    struct val y = v[a->src[1].src.ssa->index];
                    if (a->def.num_components != 1) goto reject;
                    if (x.kind == K_LOCAL_ID && a->src[0].swizzle[0] == 0) x.kind = K_LOCAL_X;
                    if (y.kind == K_LOCAL_ID && a->src[1].swizzle[0] == 0) y.kind = K_LOCAL_X;
                    if ((x.kind == K_LOCAL_Y_X8 && y.kind == K_LOCAL_X) ||
                        (y.kind == K_LOCAL_Y_X8 && x.kind == K_LOCAL_X)) {
                        v[a->def.index] = (struct val){.kind = K_LOCAL_XY8, .xy8 = true};
                        break;
                    }
                    /* iadd(desc.z, scaled_id): the descriptor's own base offset
                     * plus the per-lane byte offset. Quasar publishes each
                     * binding with the buffer base in the descriptor and the
                     * whole buffer as its range, so that base offset is zero;
                     * a non-zero one has never been produced or executed and
                     * is refused rather than silently dropped. */
                    if (x.kind == K_DESCRIPTOR || y.kind == K_DESCRIPTOR) {
                        struct val d = x.kind == K_DESCRIPTOR ? x : y;
                        struct val o = x.kind == K_DESCRIPTOR ? y : x;
                        unsigned dsw = x.kind == K_DESCRIPTOR ? a->src[0].swizzle[0]
                                                             : a->src[1].swizzle[0];
                        reason = "descriptor component other than the base offset";
                        if (dsw != 2) goto reject;
                        if (o.kind == K_SCALED_ID) {
                            v[a->def.index] = (struct val){.kind = K_OFFSET, .dynamic = true,
                                                           .imm = o.imm, .set = d.set, .xy8 = o.xy8,
                                                           .binding = d.binding};
                        } else if (o.kind == K_CONST) {
                            v[a->def.index] = (struct val){.kind = K_OFFSET, .dynamic = false,
                                                           .imm = o.imm, .set = d.set,
                                                           .binding = d.binding};
                        } else goto reject;
                        break;
                    }
                    /* iadd(loaded, literal): the one arithmetic operation. */
                    if (x.kind == K_CONST) { struct val t = x; x = y; y = t; }
                    reason = "add outside loaded-value + literal";
                    if (x.kind != K_LOADED || y.kind != K_CONST) goto reject;
                    if (have_add) { reason = "more than one add"; goto reject; }
                    have_add = true;
                    add_imm = y.imm;
                    v[a->def.index] = (struct val){.kind = K_SUM, .imm = y.imm};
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
                    if (have_load) { reason = "more than one load"; goto reject; }
                    have_load = true;
                    load_set = res.set; load_binding = res.binding;
                    load_dynamic = off.dynamic;
                    load_xy8 = off.xy8;
                    if (off.dynamic) id_scale = off.imm; else load_offset = off.imm;
                    v[i->def.index] = (struct val){.kind = K_LOADED};
                    break;
                }
                case nir_intrinsic_store_ssbo: {
                    struct val src = v[i->src[0].ssa->index];
                    struct val res = v[i->src[1].ssa->index];
                    struct val off = v[i->src[2].ssa->index];
                    reason = "store_ssbo outside the observed shape";
                    if (i->num_components != 1 || nir_intrinsic_write_mask(i) != 1) goto reject;
                    if (res.kind != K_DESC_INDEX || off.kind != K_OFFSET) goto reject;
                    if (res.set != off.set || res.binding != off.binding) goto reject;
                    if (src.kind != K_SUM && src.kind != K_LOADED) goto reject;
                    if (have_store) { reason = "more than one store"; goto reject; }
                    have_store = true;
                    store_set = res.set; store_binding = res.binding;
                    store_dynamic = off.dynamic;
                    store_xy8 = off.xy8;
                    if (off.dynamic) id_scale = off.imm; else store_offset = off.imm;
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

    reason = "expected exactly one load and one store";
    if (!have_load || !have_store) goto reject;
    /* Mixing a per-lane address on one side with a fixed one on the other has
     * never been executed; refuse instead of guessing which wins. */
    reason = "load and store disagree about per-lane addressing";
    if (load_dynamic != store_dynamic || load_xy8 != store_xy8) goto reject;

    {
        struct sgpu_xirp_program prog;
        unsigned n = 0;
        uint8_t next_value = 1;
        uint8_t local_value = 0, address_value = 0;
        uint8_t loaded_value, result_value;
        memset(&prog, 0, sizeof(prog));
        if (slot_for(&bind, load_set, load_binding, resource_bytes) < 0 ||
            slot_for(&bind, store_set, store_binding, resource_bytes) < 0) {
            reason = "more resources than the profile binds";
            goto reject;
        }
        if (load_dynamic) {
            local_value = next_value++;
            prog.instr[n].opcode = SGPU_XIRP_LOAD_LOCAL_ID_X;
            prog.instr[n].dst = local_value;
            n++;
            if (load_xy8) {
                const uint8_t y_value = next_value++;
                const uint8_t x_value = next_value++;
                const uint8_t index_value = next_value++;
                prog.instr[n] = (struct sgpu_xirp_instr){SGPU_XIRP_LSHR_IMM,
                    y_value, local_value, 0, 10, 0, 0, 0};
                n++;
                prog.instr[n] = (struct sgpu_xirp_instr){SGPU_XIRP_AND_IMM,
                    x_value, local_value, 0, 7, 0, 0, 0};
                n++;
                prog.instr[n] = (struct sgpu_xirp_instr){SGPU_XIRP_LSHL_ADD,
                    index_value, y_value, x_value, 3, 0, 0, 0};
                n++;
                local_value = index_value;
            }
            address_value = next_value++;
            prog.instr[n].opcode = SGPU_XIRP_SCALE;
            prog.instr[n].dst = address_value;
            prog.instr[n].src0 = local_value;
            prog.instr[n].imm = id_scale;
            n++;
        }
        loaded_value = next_value++;
        prog.instr[n].opcode = SGPU_XIRP_LOAD_SSBO;
        prog.instr[n].dst = loaded_value;
        prog.instr[n].src1 = load_dynamic ? address_value : 0;
        prog.instr[n].set = load_set;
        prog.instr[n].binding = load_binding;
        prog.instr[n].byte_offset = load_dynamic ? 0 : load_offset;
        n++;
        result_value = loaded_value;
        if (have_add) {
            result_value = next_value++;
            prog.instr[n].opcode = SGPU_XIRP_ADD;
            prog.instr[n].dst = result_value;
            prog.instr[n].src0 = loaded_value;
            prog.instr[n].imm = add_imm;
            n++;
        }
        prog.instr[n].opcode = SGPU_XIRP_STORE_SSBO;
        prog.instr[n].src0 = result_value;
        prog.instr[n].src1 = store_dynamic ? address_value : 0;
        prog.instr[n].set = store_set;
        prog.instr[n].binding = store_binding;
        prog.instr[n].byte_offset = store_dynamic ? 0 : store_offset;
        n++;
        prog.instr[n].opcode = SGPU_XIRP_END;
        n++;
        if (n > SGPU_XIRP_MAX_INSTRS) { reason = "program too long"; goto reject; }
        prog.count = (uint8_t)n;

        if (log)
            fprintf(log, "XCLIPSE_NIR_EXPLICIT set%u.binding%u[%s] %s-> set%u.binding%u[%s]"
                    " resources=%u\n", load_set, load_binding,
                    load_dynamic ? "id*4" : "const", have_add ? "+imm " : "",
                    store_set, store_binding, store_dynamic ? "id*4" : "const",
                    bind.table.count);
        *out_prog = prog;
        *out_bindings = bind.table;
        free(v);
        return 0;
    }
reject:
    if (log) fprintf(log, "XCLIPSE_NIR_EXPLICIT_REJECT: %s\n", reason);
    free(v);
    return -ENOTSUP;
}
