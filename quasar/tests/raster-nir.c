/* SPDX-License-Identifier: MIT */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "nir.h"
#include "nir_builder.h"
#include "quasar_nir_raster.h"

extern void quasar_validate_shader(nir_shader *, const char *);
uint32_t nir_debug;

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); abort(); } } while (0)

static const nir_shader_compiler_options options = {0};
static unsigned checked;

static nir_variable *
output(nir_builder *b, const struct glsl_type *type, unsigned slot)
{
   nir_variable *var = nir_variable_create(b->shader, nir_var_shader_out, type, "test_output");
   var->data.location = slot;
   b->shader->info.outputs_written |= BITFIELD64_BIT(slot);
   return var;
}

static void
fold(nir_shader *shader)
{
   nir_lower_var_copies(shader);
   nir_lower_global_vars_to_local(shader);
   nir_lower_vars_to_ssa(shader);
   for (unsigned i = 0; i < 12; i++) {
      bool progress = nir_opt_constant_folding(shader);
      progress |= nir_opt_copy_prop(shader);
      progress |= nir_opt_dead_cf(shader);
      progress |= nir_opt_dce(shader);
      progress |= nir_opt_deref(shader);
      if (!progress)
         break;
   }
   quasar_validate_shader(shader, "test after constant evaluation");
}

static unsigned
constant_outputs(nir_shader *shader, unsigned slot, uint32_t (*values)[4])
{
   unsigned count = 0;
   nir_foreach_block(block, nir_shader_get_entrypoint(shader)) {
      nir_foreach_instr(instr, block) {
         if (instr->type != nir_instr_type_intrinsic)
            continue;
         nir_intrinsic_instr *store = nir_instr_as_intrinsic(instr);
         if (store->intrinsic != nir_intrinsic_store_deref)
            continue;
         nir_variable *var = nir_intrinsic_get_var(store, 0);
         if (!var || var->data.mode != nir_var_shader_out || var->data.location != slot)
            continue;
         CHECK(nir_src_is_const(store->src[1]));
         const nir_const_value *constant = nir_src_as_const_value(store->src[1]);
         if (values) {
            for (unsigned c = 0; c < store->src[1].ssa->num_components; c++)
               values[count][c] = constant[c].u32;
         }
         count++;
      }
   }
   return count;
}

static void
check_swizzle(unsigned code, unsigned scenario, unsigned branch)
{
   nir_builder b = nir_builder_init_simple_shader(MESA_SHADER_VERTEX, &options, "quasar swizzle");
   nir_variable *position = output(&b, glsl_vec4_type(), VARYING_SLOT_POS);
   nir_variable *viewport = output(&b, glsl_int_type(), VARYING_SLOT_VIEWPORT);
   const uint32_t raw[4] = {0x80000000, 0x7fc12345, 0x7f800000, 0x3f000000};
   uint8_t table[2][4] = {{0, 2, 4, 6}, {code & 7, (code >> 3) & 7, (code >> 6) & 7, (code >> 9) & 7}};
   nir_def *value = nir_imm_ivec4(&b, raw[0], raw[1], raw[2], raw[3]);
   nir_store_var(&b, viewport, nir_imm_int(&b, 0), 1);
   if (scenario == 2) {
      nir_store_var(&b, position, value, 3);
      nir_store_var(&b, position, value, 12);
   } else {
      nir_store_var(&b, position, value, 15);
   }
   unsigned selected = 1;
   if (scenario == 1) {
      nir_push_if(&b, nir_imm_bool(&b, branch));
      nir_store_var(&b, viewport, nir_imm_int(&b, 1), 1);
      nir_push_else(&b, NULL);
      nir_store_var(&b, viewport, nir_imm_int(&b, 0), 1);
      nir_pop_if(&b, NULL);
      selected = branch;
   } else {
      nir_store_var(&b, viewport, nir_imm_int(&b, 1), 1);
   }
   quasar_validate_shader(b.shader, "swizzle input");
   bool incomplete = true;
   bool progress = quasar_nir_apply_viewport_swizzles(b.shader, table, 2, &incomplete);
   CHECK(!incomplete);
   CHECK(progress == !quasar_nir_swizzles_identity(table, 2));
   quasar_validate_shader(b.shader, "swizzle output");
   fold(b.shader);
   uint32_t result[4][4] = {{0}};
   unsigned n = constant_outputs(b.shader, VARYING_SLOT_POS, result);
   CHECK(n >= 1);
   for (unsigned c = 0; c < 4; c++) {
      unsigned selector = table[selected][c];
      CHECK(result[n - 1][c] == (raw[selector / 2] ^ ((selector & 1) ? 0x80000000 : 0)));
   }
   ralloc_free(b.shader);
   checked++;
}

static void
check_geometry(enum mesa_prim primitive, unsigned inputs, unsigned emits, unsigned first, unsigned step)
{
   nir_builder b = nir_builder_init_simple_shader(MESA_SHADER_GEOMETRY, &options, "quasar passthrough");
   b.shader->info.gs.input_primitive = primitive;
   b.shader->info.gs.vertices_in = inputs;
   for (unsigned i = 0; i < 40; i++) {
      nir_variable *var = nir_variable_create(b.shader, nir_var_shader_in,
         glsl_array_type(glsl_float_type(), inputs, 0), "packed_varying");
      var->data.location = VARYING_SLOT_VAR0 + i / 4;
      var->data.location_frac = i % 4;
      var->data.interpolation = INTERP_MODE_FLAT;
      var->data.gs_copy_input = true;
      b.shader->info.inputs_read |= BITFIELD64_BIT(var->data.location);
   }
   CHECK(quasar_nir_prepare_interfaces(b.shader));
   CHECK(!quasar_nir_expand_passthrough(b.shader));
   CHECK(b.shader->info.gs.vertices_out == emits);
   unsigned copied = 0, emitted = 0, ended = 0, outputs = 0;
   nir_foreach_shader_out_variable(var, b.shader) {
      CHECK(!var->data.gs_copy_input);
      CHECK(var->data.location_frac < 4);
      CHECK(var->data.interpolation == INTERP_MODE_FLAT);
      outputs++;
   }
   CHECK(outputs == 40);
   nir_foreach_block(block, nir_shader_get_entrypoint(b.shader)) {
      nir_foreach_instr(instr, block) {
         if (instr->type != nir_instr_type_intrinsic)
            continue;
         nir_intrinsic_instr *intr = nir_instr_as_intrinsic(instr);
         if (intr->intrinsic == nir_intrinsic_emit_vertex)
            emitted++;
         if (intr->intrinsic == nir_intrinsic_end_primitive)
            ended++;
         if (intr->intrinsic == nir_intrinsic_copy_deref) {
            nir_deref_instr *source = nir_src_as_deref(intr->src[1]);
            CHECK(source->deref_type == nir_deref_type_array);
            CHECK(nir_src_as_uint(source->arr.index) == first + emitted * step);
            copied++;
         }
      }
   }
   CHECK(copied == 40 * emits && emitted == emits && ended == 1);
   quasar_validate_shader(b.shader, "expanded geometry");
   ralloc_free(b.shader);
   checked++;
}

static void
check_mask(uint32_t mask, bool array, bool indirect)
{
   nir_builder b = nir_builder_init_simple_shader(MESA_SHADER_VERTEX, &options, "quasar mask");
   nir_variable *var = output(&b, array ? glsl_array_type(glsl_uint_type(), 1, 0) : glsl_uint_type(), VARYING_SLOT_VIEWPORT_MASK);
   nir_deref_instr *target = nir_build_deref_var(&b, var);
   if (array) {
      nir_def *index = nir_imm_int(&b, 0);
      if (indirect) {
         nir_variable *temp = nir_local_variable_create(b.impl, glsl_int_type(), "index");
         nir_store_var(&b, temp, index, 1);
         index = nir_load_var(&b, temp);
      }
      target = nir_build_deref_array(&b, target, index);
   }
   nir_store_deref(&b, target, nir_imm_int(&b, mask), 1);
   bool multiple = false;
   CHECK(quasar_nir_resolve_viewport_mask(b.shader, &multiple));
   CHECK(multiple == !!(mask && (mask & (mask - 1))));
   CHECK(!(b.shader->info.outputs_written & VARYING_BIT_VIEWPORT_MASK));
   CHECK(!quasar_nir_resolve_viewport_mask(b.shader, NULL));
   quasar_validate_shader(b.shader, "resolved mask");
   fold(b.shader);
   uint32_t values[2][4] = {{0}};
   CHECK(constant_outputs(b.shader, VARYING_SLOT_VIEWPORT, values) == 1);
   CHECK(values[0][0] == (mask ? (uint32_t)__builtin_ctz(mask) : UINT32_MAX));
   ralloc_free(b.shader);
   checked++;
}

static void
check_geometry_swizzle(void)
{
   nir_builder b = nir_builder_init_simple_shader(MESA_SHADER_GEOMETRY, &options, "quasar GS swizzle");
   b.shader->info.gs.input_primitive = MESA_PRIM_POINTS;
   b.shader->info.gs.output_primitive = MESA_PRIM_POINTS;
   b.shader->info.gs.vertices_in = 1;
   b.shader->info.gs.vertices_out = 2;
   b.shader->info.gs.invocations = 1;
   b.shader->info.gs.active_stream_mask = 1;
   nir_variable *pos = output(&b, glsl_vec4_type(), VARYING_SLOT_POS);
   nir_variable *vp = output(&b, glsl_int_type(), VARYING_SLOT_VIEWPORT);
   uint8_t table[2][4] = {{2,0,4,6},{1,2,4,6}};
   nir_store_var(&b, pos, nir_imm_vec4(&b, 1,2,3,4), 15);
   nir_store_var(&b, vp, nir_imm_int(&b, 0), 1);
   nir_emit_vertex(&b, .stream_id=0);
   nir_store_var(&b, pos, nir_imm_vec4(&b, 5,6,7,8), 15);
   nir_store_var(&b, vp, nir_imm_int(&b, 1), 1);
   nir_emit_vertex(&b, .stream_id=0);
   nir_end_primitive(&b, .stream_id=0);
   bool incomplete;
   CHECK(quasar_nir_apply_viewport_swizzles(b.shader, table, 2, &incomplete) && !incomplete);
   quasar_validate_shader(b.shader, "GS swizzled");
   fold(b.shader);
   uint32_t values[4][4] = {{0}};
   CHECK(constant_outputs(b.shader, VARYING_SLOT_POS, values) == 2);
   CHECK(values[0][0] == 0x40000000 && values[0][1] == 0x3f800000);
   CHECK(values[1][0] == 0xc0a00000 && values[1][1] == 0x40c00000);
   ralloc_free(b.shader);
   checked++;
}

int
main(void)
{
   glsl_type_singleton_init_or_ref();
   for (unsigned code = 0; code < 4096; code++)
      check_swizzle(code, 0, 0);
   for (unsigned branch = 0; branch < 2; branch++)
      for (unsigned code = 0; code < 4096; code += 137)
         check_swizzle(code, 1, branch);
   for (unsigned code = 1; code < 4096; code += 137)
      check_swizzle(code, 2, 0);
   check_geometry(MESA_PRIM_POINTS, 1, 1, 0, 1);
   check_geometry(MESA_PRIM_LINES, 2, 2, 0, 1);
   check_geometry(MESA_PRIM_LINES_ADJACENCY, 4, 2, 1, 1);
   check_geometry(MESA_PRIM_TRIANGLES, 3, 3, 0, 1);
   check_geometry(MESA_PRIM_TRIANGLES_ADJACENCY, 6, 3, 0, 2);
   for (unsigned i = 0; i < 16; i++) {
      check_mask(1u << i, false, false);
      check_mask(1u << i, true, false);
      check_mask(1u << i, true, true);
   }
   check_mask(0, true, false);
   check_mask(0x101, true, false);
   check_geometry_swizzle();
   printf("PASS raster_nir cases=%u swizzle_combinations=4096 packed_passthrough_inputs=40 validator=debug\n", checked);
   glsl_type_singleton_decref();
   return 0;
}
