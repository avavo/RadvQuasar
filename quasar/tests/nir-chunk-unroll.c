/* SPDX-License-Identifier: MIT */
#include "nir.h"
#include "nir_builder.h"
#include <assert.h>
#include <stdio.h>

uint32_t nir_debug = NIR_DEBUG_EXTENDED_VALIDATION;

static void
run_case(unsigned count, unsigned factor, bool dynamic, bool disabled)
{
   nir_shader_compiler_options options = {0};
   options.max_unroll_iterations = 32;
   options.max_unroll_iterations_aggressive = 256;
   options.partial_unroll_factor = factor;
   nir_builder b = nir_builder_init_simple_shader(MESA_SHADER_COMPUTE, &options, "shared loop control");
   b.shader->info.workgroup_size[0] = 64;
   b.shader->info.workgroup_size[1] = b.shader->info.workgroup_size[2] = 1;
   nir_variable *data = nir_variable_create(b.shader, nir_var_mem_shared,
                                           glsl_array_type(glsl_uint_type(), 512, 0), "data");
   nir_variable *index = nir_local_variable_create(b.impl, glsl_uint_type(), "index");
   nir_variable *sum = nir_local_variable_create(b.impl, glsl_uint_type(), "sum");
   nir_def *limit = dynamic ? nir_load_local_invocation_index(&b) : nir_imm_int(&b, count);
   nir_store_var(&b, index, nir_imm_int(&b, 0), 1);
   nir_store_var(&b, sum, nir_imm_int(&b, 17), 1);
   nir_loop *original = nir_push_loop(&b);
   if (disabled) original->control = nir_loop_control_dont_unroll;
   nir_def *i = nir_load_var(&b, index);
   nir_push_if(&b, nir_uge(&b, i, limit));
   nir_jump(&b, nir_jump_break);
   nir_pop_if(&b, NULL);
   nir_deref_instr *element = nir_build_deref_array(&b, nir_build_deref_var(&b, data), i);
   nir_def *value = nir_load_deref(&b, element);
   nir_store_var(&b, sum, nir_iadd(&b, nir_load_var(&b, sum), nir_iadd(&b, value, i)), 1);
   nir_store_var(&b, index, nir_iadd_imm(&b, i, 1), 1);
   nir_pop_loop(&b, NULL);
   nir_store_deref(&b, nir_build_deref_array_imm(&b, nir_build_deref_var(&b, data), 0), nir_load_var(&b, sum), 1);

   nir_lower_vars_to_ssa(b.shader);
   nir_opt_copy_prop(b.shader);
   nir_opt_constant_folding(b.shader);
   nir_opt_dce(b.shader);
   nir_validate_shader(b.shader, "before counted-loop transformation");
   bool progress = nir_opt_loop_unroll(b.shader);
   nir_validate_shader(b.shader, "after counted-loop transformation");
   nir_validate_ssa_dominance(b.shader, "after counted-loop transformation");
   unsigned loads = 0, compact = 0;
   nir_foreach_block(block, b.impl) {
      nir_foreach_instr(instr, block) {
         if (instr->type == nir_instr_type_intrinsic &&
             nir_instr_as_intrinsic(instr)->intrinsic == nir_intrinsic_load_deref)
            loads++;
      }
      nir_cf_node *parent = block->cf_node.parent;
      if (parent && parent->type == nir_cf_node_loop &&
          nir_cf_node_as_loop(parent)->partially_unrolled)
         compact++;
   }
   bool expected = factor >= 2 && factor <= 64 && count >= factor * 4 && count % factor == 0 && !dynamic && !disabled;
   assert((compact != 0) == expected);
   if (expected) assert(progress && loads == factor);
   if (dynamic || disabled || factor == 0) assert(!compact);
   printf("nir_chunk_case=PASS count=%u factor=%u dynamic=%u disabled=%u loads=%u compact=%u\n",
          count, factor, dynamic, disabled, loads, compact != 0);
   ralloc_free(b.shader);
}

int main(void)
{
   glsl_type_singleton_init_or_ref();
   unsigned cases = 0;
   for (unsigned factor = 4; factor <= 32; factor *= 2) {
      for (unsigned count = 64; count <= 256; count *= 2) {
         run_case(count, factor, false, false); cases++;
      }
      run_case(257, factor, false, false); cases++;
      run_case(256, factor, true, false); cases++;
      run_case(256, factor, false, true); cases++;
   }
   run_case(256, 0, false, false); cases++;
   run_case(0, 8, false, false); cases++;
   run_case(1, 8, false, false); cases++;
   glsl_type_singleton_decref();
   printf("nir_chunk_probe=PASS cases=%u gpu_work_submitted=0\n", cases);
   return 0;
}
