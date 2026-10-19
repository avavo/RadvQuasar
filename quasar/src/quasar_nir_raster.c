/*
 * Copyright 2026 Quasar
 * SPDX-License-Identifier: MIT
 */
#include "quasar_nir_raster.h"
#include "nir.h"
#include "nir_builder.h"
#include "util/u_dynarray.h"

bool
quasar_nir_prepare_interfaces(nir_shader *shader)
{
   bool progress = false;
   NIR_PASS(progress, shader, nir_split_var_copies);
   NIR_PASS(progress, shader, nir_split_per_member_structs);
   if (shader->info.stage == MESA_SHADER_GEOMETRY)
      NIR_PASS(progress, shader, quasar_nir_expand_passthrough);
   return progress;
}

struct quasar_varying_pair {
   nir_variable *input;
   nir_variable *output;
};

bool
quasar_nir_expand_passthrough(nir_shader *shader)
{
   if (shader->info.stage != MESA_SHADER_GEOMETRY)
      return false;

   unsigned vertices, first = 0, stride = 1;
   enum mesa_prim output;
   switch (shader->info.gs.input_primitive) {
   case MESA_PRIM_POINTS:
      vertices = 1;
      output = MESA_PRIM_POINTS;
      break;
   case MESA_PRIM_LINES_ADJACENCY:
      first = 1;
      FALLTHROUGH;
   case MESA_PRIM_LINES:
      vertices = 2;
      output = MESA_PRIM_LINE_STRIP;
      break;
   case MESA_PRIM_TRIANGLES_ADJACENCY:
      stride = 2;
      FALLTHROUGH;
   case MESA_PRIM_TRIANGLES:
      vertices = 3;
      output = MESA_PRIM_TRIANGLE_STRIP;
      break;
   default:
      return false;
   }

   bool found = false;
   nir_foreach_shader_in_variable(var, shader) {
      if (!var->data.gs_copy_input)
         continue;
      found = true;
      if (var->data.location < 0 || var->data.location >= 64)
         return false;
      if (glsl_type_is_array(var->type) &&
          glsl_get_length(var->type) < first + (vertices - 1) * stride + 1)
         return false;
   }
   if (!found)
      return false;

   struct util_dynarray pairs;
   util_dynarray_init(&pairs, shader);
   nir_foreach_shader_in_variable(var, shader) {
      if (!var->data.gs_copy_input)
         continue;
      const struct glsl_type *element = glsl_type_is_array(var->type) ?
         glsl_get_array_element(var->type) : var->type;
      if (!glsl_type_is_array(var->type))
         var->type = glsl_array_type(element, shader->info.gs.vertices_in, 0);

      nir_variable *out = nir_variable_clone(var, shader);
      out->type = element;
      out->data.mode = nir_var_shader_out;
      out->data.read_only = false;
      out->data.gs_copy_input = false;
      out->data.driver_location = 0;
      nir_shader_add_variable(shader, out);
      var->data.gs_copy_input = false;

      unsigned slots = glsl_count_attribute_slots(element, false);
      slots = MIN2(slots, 64 - var->data.location);
      shader->info.outputs_written |= BITFIELD64_RANGE(var->data.location, slots);
      struct quasar_varying_pair pair = {var, out};
      util_dynarray_append(&pairs, pair);
   }

   nir_lower_returns(shader);
   nir_function_impl *entry = nir_shader_get_entrypoint(shader);
   nir_builder b = nir_builder_at(nir_after_impl(entry));
   for (unsigned v = 0; v < vertices; v++) {
      util_dynarray_foreach(&pairs, struct quasar_varying_pair, pair) {
         nir_deref_instr *source = nir_build_deref_array_imm(
            &b, nir_build_deref_var(&b, pair->input), first + v * stride);
         nir_copy_deref(&b, nir_build_deref_var(&b, pair->output), source);
      }
      nir_emit_vertex(&b, .stream_id = 0);
   }
   nir_end_primitive(&b, .stream_id = 0);
   shader->info.gs.vertices_out = vertices;
   shader->info.gs.output_primitive = output;
   shader->info.gs.invocations = MAX2(shader->info.gs.invocations, 1);
   shader->info.gs.active_stream_mask |= 1;
   util_dynarray_fini(&pairs);
   return nir_progress(true, entry, nir_metadata_none);
}

struct quasar_mask_state {
   nir_variable *index;
   bool multiple;
   bool remaining;
};

static bool
quasar_convert_mask_store(nir_builder *b, nir_intrinsic_instr *store, void *data)
{
   if (store->intrinsic != nir_intrinsic_store_deref)
      return false;
   nir_deref_instr *address = nir_src_as_deref(store->src[0]);
   nir_variable *var = nir_deref_instr_get_variable(address);
   if (!var || var->data.mode != nir_var_shader_out ||
       var->data.location != VARYING_SLOT_VIEWPORT_MASK)
      return false;

   struct quasar_mask_state *state = data;
   nir_def *word = store->src[1].ssa;
   if (word->num_components != 1 || word->bit_size != 32 ||
       (address->deref_type != nir_deref_type_var &&
        address->deref_type != nir_deref_type_array)) {
      state->remaining = true;
      return false;
   }
   nir_def *array_index = address->deref_type == nir_deref_type_array ? address->arr.index.ssa : NULL;
   if (array_index && nir_src_is_const(address->arr.index) && nir_src_as_uint(address->arr.index)) {
      state->remaining = true;
      return false;
   }

   if (!state->index) {
      state->index = nir_find_variable_with_location(b->shader, nir_var_shader_out, VARYING_SLOT_VIEWPORT);
      if (!state->index) {
         state->index = nir_variable_create(b->shader, nir_var_shader_out, glsl_int_type(), "quasar_viewport");
         state->index->data.location = VARYING_SLOT_VIEWPORT;
         state->index->data.interpolation = INTERP_MODE_FLAT;
      }
   }
   if (nir_src_is_const(store->src[1])) {
      uint32_t mask = nir_src_as_uint(store->src[1]);
      state->multiple |= mask && (mask & (mask - 1));
   }

   b->cursor = nir_before_instr(&store->instr);
   bool conditional = array_index && !nir_src_is_const(address->arr.index);
   if (conditional)
      nir_push_if(b, nir_ieq_imm(b, array_index, 0));
   nir_store_var(b, state->index, nir_find_lsb(b, word), 1);
   if (conditional)
      nir_pop_if(b, NULL);
   nir_instr_remove(&store->instr);
   return true;
}

bool
quasar_nir_resolve_viewport_mask(nir_shader *shader, bool *multiple)
{
   if (multiple)
      *multiple = false;
   if (!(shader->info.outputs_written & VARYING_BIT_VIEWPORT_MASK))
      return false;
   struct quasar_mask_state state = {0};
   bool progress = nir_shader_intrinsics_pass(shader, quasar_convert_mask_store,
                                              nir_metadata_none, &state);
   if (progress) {
      shader->info.outputs_written |= VARYING_BIT_VIEWPORT;
      if (!state.remaining)
         shader->info.outputs_written &= ~VARYING_BIT_VIEWPORT_MASK;
   }
   if (multiple)
      *multiple = state.multiple;
   return progress;
}

static uint32_t
quasar_swizzle_word(const uint8_t row[4])
{
   uint32_t word = 0;
   for (unsigned c = 0; c < 4; c++)
      word |= (uint32_t)row[c] << (c * 3);
   return word;
}

bool
quasar_nir_swizzles_identity(const uint8_t (*table)[4], unsigned count)
{
   for (unsigned i = 0; i < count; i++) {
      if (quasar_swizzle_word(table[i]) != (0u | (2u << 3) | (4u << 6) | (6u << 9)))
         return false;
   }
   return true;
}

static nir_def *
quasar_transform_position(nir_builder *b, nir_def *position, nir_def *viewport,
                          const uint8_t (*table)[4], unsigned count)
{
   uint32_t base = quasar_swizzle_word(table[0]);
   nir_def *control = nir_imm_int(b, base);
   if (viewport) {
      for (unsigned v = 1; v < count; v++) {
         uint32_t word = quasar_swizzle_word(table[v]);
         if (word != base)
            control = nir_bcsel(b, nir_ieq_imm(b, viewport, v), nir_imm_int(b, word), control);
      }
   }
   nir_def *result[4];
   for (unsigned c = 0; c < 4; c++) {
      nir_def *selector = nir_iand_imm(b, nir_ushr_imm(b, control, c * 3), 7);
      nir_def *value = nir_vector_extract(b, position, nir_ushr_imm(b, selector, 1));
      nir_def *sign = nir_ishl_imm(b, nir_iand_imm(b, selector, 1), 31);
      result[c] = nir_ixor(b, value, sign);
   }
   return nir_vec(b, result, 4);
}

static nir_variable *
quasar_shadow_output(nir_shader *shader, nir_variable *original)
{
   nir_variable *output = nir_variable_clone(original, shader);
   nir_shader_add_variable(shader, output);
   original->data.mode = nir_var_shader_temp;
   original->data.read_only = false;
   original->data.compact = false;
   return output;
}

static void
quasar_commit_position(nir_builder *b, nir_variable *position, nir_variable *position_output,
                        nir_variable *viewport, nir_variable *viewport_output,
                        const uint8_t (*table)[4], unsigned count)
{
   nir_def *index = viewport ? nir_load_var(b, viewport) : NULL;
   nir_def *raw = nir_load_var(b, position);
   nir_store_var(b, position_output, quasar_transform_position(b, raw, index, table, count), 15);
   if (viewport)
      nir_copy_var(b, viewport_output, viewport);
}

bool
quasar_nir_apply_viewport_swizzles(nir_shader *shader, const uint8_t (*table)[4],
                                 unsigned count, bool *incomplete)
{
   if (incomplete)
      *incomplete = false;
   if (!count || quasar_nir_swizzles_identity(table, count))
      return false;

   nir_variable *position = nir_find_variable_with_location(shader, nir_var_shader_out, VARYING_SLOT_POS);
   if (!position)
      return false;
   bool uniform = true;
   for (unsigned i = 1; i < count; i++)
      uniform &= quasar_swizzle_word(table[i]) == quasar_swizzle_word(table[0]);

   nir_function_impl *entry = nir_shader_get_entrypoint(shader);
   if (shader->info.stage == MESA_SHADER_MESH) {
      bool progress = false;
      nir_builder b = nir_builder_create(entry);
      nir_foreach_block(block, entry) {
         nir_foreach_instr_safe(instr, block) {
            if (instr->type != nir_instr_type_intrinsic)
               continue;
            nir_intrinsic_instr *store = nir_instr_as_intrinsic(instr);
            if (store->intrinsic != nir_intrinsic_store_deref || nir_intrinsic_get_var(store, 0) != position)
               continue;
            if (store->src[1].ssa->num_components != 4 || nir_intrinsic_write_mask(store) != 15) {
               if (incomplete)
                  *incomplete = true;
               continue;
            }
            b.cursor = nir_before_instr(instr);
            nir_src_rewrite(&store->src[1], quasar_transform_position(&b, store->src[1].ssa, NULL, table, 1));
            progress = true;
         }
      }
      if (incomplete)
         *incomplete |= !uniform;
      return nir_progress(progress, entry, nir_metadata_control_flow);
   }
   if ((shader->info.stage != MESA_SHADER_VERTEX && shader->info.stage != MESA_SHADER_TESS_EVAL &&
        shader->info.stage != MESA_SHADER_GEOMETRY) ||
       position->type != glsl_vec4_type()) {
      if (incomplete)
         *incomplete = true;
      return false;
   }

   nir_variable *viewport = nir_find_variable_with_location(shader, nir_var_shader_out, VARYING_SLOT_VIEWPORT);
   if (viewport && (glsl_get_vector_elements(viewport->type) != 1 || glsl_get_bit_size(viewport->type) != 32)) {
      if (incomplete)
         *incomplete = true;
      return false;
   }
   nir_variable *position_output = quasar_shadow_output(shader, position);
   nir_variable *viewport_output = viewport ? quasar_shadow_output(shader, viewport) : NULL;
   nir_fixup_deref_modes(shader);

   nir_builder b = nir_builder_create(entry);
   if (shader->info.stage == MESA_SHADER_GEOMETRY) {
      nir_foreach_block(block, entry) {
         nir_foreach_instr_safe(instr, block) {
            if (instr->type != nir_instr_type_intrinsic)
               continue;
            nir_intrinsic_instr *emit = nir_instr_as_intrinsic(instr);
            if ((emit->intrinsic != nir_intrinsic_emit_vertex &&
                 emit->intrinsic != nir_intrinsic_emit_vertex_with_counter) ||
                nir_intrinsic_stream_id(emit) != 0)
               continue;
            b.cursor = nir_before_instr(instr);
            quasar_commit_position(&b, position, position_output, viewport, viewport_output, table, count);
         }
      }
   } else {
      nir_foreach_pred(block, entry->end_block) {
         b.cursor = nir_after_block_before_jump(block);
         quasar_commit_position(&b, position, position_output, viewport, viewport_output, table, count);
      }
   }
   return nir_progress(true, entry, nir_metadata_control_flow);
}
