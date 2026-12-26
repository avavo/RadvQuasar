/*
 * Copyright © 2016 Red Hat.
 * Copyright © 2016 Bas Nieuwenhuizen
 *
 * based in part on anv driver which is:
 * Copyright © 2015 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 */

#include "radv_shader_compute.h"
#include "nir/nir.h"
#include "radv_device.h"
#include "radv_physical_device.h"
#include "radv_pipeline_cache.h"
#include "radv_shader.h"
#include "radv_shader_args.h"

#include "ac_nir.h"
#include "sid.h"

#ifdef RADV_QUASAR_SHADOW
#include <inttypes.h>
#include <unistd.h>
#include "vk_shader_module.h"
#include "sgpu_config.h"
#include "sgpu_nir.h"
#include "sgpu_program.h"
#include "sgpu_xir.h"
#include "util/u_debug.h"

static bool
radv_quasar_option(const char *name, bool is_internal)
{
   return !is_internal && debug_get_bool_option(name, false);
}

struct radv_quasar_result {
   uint32_t *program;
   struct sgpu_shader_usage usage;
   uint64_t xir_digest;
};

static int
radv_quasar_compile(nir_shader *nir, struct radv_quasar_result *out)
{
   memset(out, 0, sizeof(*out));

   nir_shader *copy = nir_shader_clone(NULL, nir);
   uint32_t *program = malloc(SGPU_ADD_PROGRAM_BYTES);
   if (!copy || !program) {
      ralloc_free(copy);
      free(program);
      return -ENOMEM;
   }

   const struct sgpu_xir_resource resource = {.bytes = 65536};
   const int rc = sgpu_nir_compile_program_full(copy, &resource, program, SGPU_ADD_PROGRAM_BYTES,
                                                stderr, &out->usage, &out->xir_digest);
   ralloc_free(copy);
   if (rc) {
      free(program);
      return rc;
   }

   if (!out->usage.exec_bytes || out->usage.exec_bytes > 0x140u ||
       (out->usage.exec_bytes & 3u) ||
       program[out->usage.exec_bytes / sizeof(uint32_t) - 1] != 0xbfb00000u) {
      fprintf(stderr, "radv_quasar_compile exec_size_disagreement exec_bytes=%u\n",
              out->usage.exec_bytes);
      free(program);
      return -EINVAL;
   }

   out->program = program;
   return 0;
}

static void
radv_quasar_abi_layout(const struct radv_shader_stage *cs_stage, struct sgpu_abi_layout *layout)
{
   memset(layout, 0, sizeof(*layout));
   layout->user_sgpr_count = cs_stage->args.num_user_sgprs;
   for (unsigned set = 0; set < SGPU_CONFIG_MAX_SETS; set++) {
      const bool enabled = set < MAX_SETS &&
                           (cs_stage->info.user_sgprs_locs.descriptor_sets_enabled & BITFIELD_BIT(set));
      layout->descriptor_set_sgpr[set] =
         enabled ? (int8_t)cs_stage->info.user_sgprs_locs.descriptor_sets[set].sgpr_idx : -1;
   }
   layout->block_size[0] = cs_stage->info.cs.block_size[0];
   layout->block_size[1] = cs_stage->info.cs.block_size[1];
   layout->block_size[2] = cs_stage->info.cs.block_size[2];
   layout->wave_size = cs_stage->info.wave_size;
   layout->scratch_enabled = false;
   layout->trap_present = false;
   layout->lds_bytes = 0;
}

static void
radv_quasar_launch_demand(const struct radv_shader_stage *cs_stage,
                          struct sgpu_launch_demand *demand)
{
   memset(demand, 0, sizeof(*demand));
   for (unsigned i = 0; i < 3; i++) {
      demand->thread_id[i] = cs_stage->info.cs.uses_thread_id[i];
      demand->block_id[i] = cs_stage->info.cs.uses_block_id[i];
   }
   demand->local_invocation_index = cs_stage->info.cs.uses_local_invocation_idx;
   demand->grid_size = cs_stage->info.cs.uses_grid_size;
}

static struct radv_shader_binary *
radv_quasar_build_binary(const struct radv_shader_info *info, const struct radv_quasar_result *res,
                         const struct sgpu_compute_config *cfg)
{
   const size_t total_size = sizeof(struct radv_shader_binary_legacy) + SGPU_ADD_PROGRAM_BYTES;
   struct radv_shader_binary_legacy *binary = calloc(total_size, 1);
   if (!binary)
      return NULL;

   binary->base.type = RADV_BINARY_TYPE_LEGACY;
   binary->base.total_size = total_size;
   binary->base.info = *info;
   binary->base.config.num_sgprs = res->usage.num_sgprs;
   binary->base.config.num_vgprs = res->usage.num_vgprs;
   binary->base.config.num_shared_vgprs = 0;
   binary->base.config.lds_size = cfg->lds_bytes;
   binary->base.config.scratch_bytes_per_wave = cfg->scratch_bytes_per_wave;
   binary->base.config.float_mode = cfg->float_mode;
   binary->base.config.rsrc1 = cfg->rsrc1;
   binary->base.config.rsrc2 = cfg->rsrc2;
   binary->base.config.rsrc3 = cfg->rsrc3;

   binary->code_size = SGPU_ADD_PROGRAM_BYTES;
   binary->exec_size = res->usage.exec_bytes;
   memcpy(binary->data, res->program, SGPU_ADD_PROGRAM_BYTES);
   return &binary->base;
}
#endif

static uint32_t
radv_get_compute_resource_limits(const struct radv_physical_device *pdev, const struct radv_shader_info *info)
{
   unsigned waves_per_workgroup;
   unsigned max_waves_per_sh = 0;

   /* Calculate best compute resource limits. */
   waves_per_workgroup = DIV_ROUND_UP(info->workgroup_size, info->wave_size);

   return ac_get_compute_resource_limits(&pdev->info, waves_per_workgroup, max_waves_per_sh);
}

void
radv_get_compute_shader_metadata(const struct radv_device *device, const struct radv_shader *cs,
                                 struct radv_compute_shader_metadata *metadata)
{
   const struct radv_userdata_locations *locs = &cs->info.user_sgprs_locs;
   uint32_t upload_sgpr = 0, inline_sgpr = 0;

   memset(metadata, 0, sizeof(*metadata));

   metadata->wave32 = cs->info.wave_size == 32;

   metadata->grid_base_sgpr = radv_get_user_sgpr(cs, AC_UD_CS_GRID_SIZE);

   upload_sgpr = radv_get_user_sgpr(cs, AC_UD_PUSH_CONSTANTS);
   inline_sgpr = radv_get_user_sgpr(cs, AC_UD_INLINE_PUSH_CONSTANTS);

   metadata->push_const_sgpr = upload_sgpr | (inline_sgpr << 16);
   metadata->inline_push_const_mask = cs->info.inline_push_constant_mask;

   if (cs->info.descriptor_heap) {
      metadata->heap_resource_sgpr =
         ((cs->info.user_data_0 + locs->descriptor_heaps[RADV_HEAP_RESOURCE].sgpr_idx * 4) - SI_SH_REG_OFFSET) >> 2;
      metadata->heap_sampler_sgpr =
         ((cs->info.user_data_0 + locs->descriptor_heaps[RADV_HEAP_SAMPLER].sgpr_idx * 4) - SI_SH_REG_OFFSET) >> 2;
   } else {
      metadata->indirect_descriptors_sgpr = radv_get_user_sgpr(cs, AC_UD_INDIRECT_DESCRIPTORS);
   }

   metadata->cs_state_sgpr = radv_get_user_sgpr(cs, AC_UD_CS_STATE);
}

static struct radv_shader_binary *
radv_compute_shader_compile(const struct radv_compiler_info *compiler_info, struct radv_shader_stage *cs_stage, bool is_internal,
                struct radv_shader_debug_info *dbg)
{

   /* Compile SPIR-V shader to NIR. */
   cs_stage->nir = radv_shader_spirv_to_nir(compiler_info, cs_stage, NULL, is_internal);

   NIR_PASS(_, cs_stage->nir, ac_nir_lower_indirect_derefs);
   NIR_PASS(_, cs_stage->nir, nir_lower_vars_to_ssa);

   radv_optimize_nir(cs_stage->nir, cs_stage->key.optimisations_disabled);

#ifdef RADV_QUASAR_SHADOW
   /* The installed Quasar RSRC profile is measured for Xclipse 940/MAGELLAN only. */
   const bool quasar_install = compiler_info->hw.xclipse940 &&
                               radv_quasar_option("RADV_QUASAR_INSTALL", is_internal);
   const bool quasar_shadow = !quasar_install && radv_quasar_option("RADV_QUASAR_SHADOW", is_internal);
   struct radv_quasar_result quasar = {0};
   int quasar_rc = 0;

   if (quasar_install || quasar_shadow) {
      quasar_rc = radv_quasar_compile(cs_stage->nir, &quasar);
      fprintf(stderr,
              "radv_quasar_compile rc=%d accepted=%d bytes=%u exec_size=%u vgprs=%u sgprs=%u"
              " xir_digest=0x%016" PRIx64 " install_requested=%d\n",
              quasar_rc, quasar_rc == 0, quasar_rc == 0 ? SGPU_ADD_PROGRAM_BYTES : 0,
              quasar.usage.exec_bytes, quasar.usage.num_vgprs, quasar.usage.num_sgprs,
              quasar.xir_digest, quasar_install);
      if (quasar_install && quasar_rc) {
         fprintf(stderr,
                 "radv_quasar_install rc=%d program_installed=0 aco_compiled=0 fail_closed=1\n",
                 quasar_rc);
         return NULL;
      }
   }
#endif

   /* Run the shader info pass. */
   radv_nir_shader_info_init(cs_stage->stage, MESA_SHADER_NONE, &cs_stage->info);
   radv_nir_shader_info_pass(compiler_info, cs_stage->nir, &cs_stage->layout, &cs_stage->key, NULL,
                             false, &cs_stage->info);

   radv_declare_shader_args(compiler_info, NULL, cs_stage, MESA_SHADER_NONE, dbg);

   cs_stage->info.user_sgprs_locs = cs_stage->args.user_sgprs_locs;
   cs_stage->info.inline_push_constant_mask = cs_stage->args.ac.inline_push_const_mask;

   struct radv_shader_binary *cs_binary = NULL;

#ifdef RADV_QUASAR_SHADOW
   if (quasar_install) {
      struct sgpu_abi_layout abi_layout;
      struct sgpu_launch_demand demand;
      struct sgpu_compute_config quasar_config;
      enum sgpu_config_reject reject = SGPU_CONFIG_OK;

      radv_quasar_abi_layout(cs_stage, &abi_layout);
      radv_quasar_launch_demand(cs_stage, &demand);
      int cfg_rc = sgpu_abi_check_demand(&demand, &quasar.usage, &reject);
      if (!cfg_rc)
         cfg_rc = sgpu_compute_config_derive(&quasar.usage, &abi_layout,
                                             &sgpu_config_profile_xclipse940,
                                             &quasar_config, &reject);
      if (cfg_rc) {
         fprintf(stderr,
                 "radv_quasar_install rc=%d program_installed=0 aco_compiled=0"
                 " fail_closed=1 reason=\"%s\" user_sgprs=%u set0_sgpr=%d wave=%u"
                 " block=%ux%ux%u vgprs=%u sgprs=%u host_tid=%d%d%d host_bid=%d%d%d"
                 " quasar_tid=%d%d%d quasar_bid=%d%d%d\n",
                 cfg_rc, sgpu_config_reject_string(reject), abi_layout.user_sgpr_count,
                 abi_layout.descriptor_set_sgpr[0], abi_layout.wave_size,
                 abi_layout.block_size[0], abi_layout.block_size[1], abi_layout.block_size[2],
                 quasar.usage.num_vgprs, quasar.usage.num_sgprs,
                 demand.thread_id[0], demand.thread_id[1], demand.thread_id[2],
                 demand.block_id[0], demand.block_id[1], demand.block_id[2],
                 quasar.usage.reads_thread_id[0], quasar.usage.reads_thread_id[1],
                 quasar.usage.reads_thread_id[2], quasar.usage.reads_block_id[0],
                 quasar.usage.reads_block_id[1], quasar.usage.reads_block_id[2]);
         free(quasar.program);
         return NULL;
      }

      cs_binary = radv_quasar_build_binary(&cs_stage->info, &quasar, &quasar_config);
      free(quasar.program);
      quasar.program = NULL;
      if (!cs_binary) {
         fprintf(stderr,
                 "radv_quasar_install rc=%d program_installed=0 aco_compiled=0 fail_closed=1\n",
                 -ENOMEM);
         return NULL;
      }
   } else
#endif
   {
      radv_postprocess_nir(compiler_info, NULL, cs_stage);
      cs_binary = radv_shader_nir_to_asm(compiler_info, cs_stage, &cs_stage->nir, 1, NULL);
   }

   dbg->dump_shader =
#ifdef RADV_QUASAR_SHADOW
      !quasar_install &&
#endif
      radv_can_dump_shader(compiler_info, cs_stage->nir);
   bool dump_nir = dbg->dump_shader && compiler_info->debug.dump_nir;

   if (dbg->dump_shader) {
      simple_mtx_lock(compiler_info->debug.shader_dump_mtx);

      if (dump_nir) {
         nir_print_shader(cs_stage->nir, stderr);
      }
   }

   /* Dump NIR after nir_to_asm, because ACO modifies it. */
   char *nir_string = NULL;
   if (cs_stage->key.keep_executable_info)
      nir_string = radv_dump_nir_shaders(compiler_info, &cs_stage->nir, 1);

   dbg->nir_string = nir_string;
   dbg->stages = 1 << MESA_SHADER_COMPUTE;

   radv_shader_dump_asm(compiler_info, dbg, cs_binary, &cs_stage->info);

   if (dbg->dump_shader)
      simple_mtx_unlock(compiler_info->debug.shader_dump_mtx);

   if (cs_stage->key.keep_executable_info && cs_stage->spirv.size) {
      dbg->spirv = malloc(cs_stage->spirv.size);
      if (dbg->spirv) {
         memcpy(dbg->spirv, cs_stage->spirv.data, cs_stage->spirv.size);
         dbg->spirv_size = cs_stage->spirv.size;
      }
   }

#ifdef RADV_QUASAR_SHADOW
   if (quasar_shadow) {
      fprintf(stderr,
              "radv_quasar_shadow rc=%d accepted=%d bytes=%u program_installed=0 gpu_opened=0\n",
              quasar_rc, quasar_rc == 0, quasar_rc == 0 ? SGPU_ADD_PROGRAM_BYTES : 0);
      free(quasar.program);
   }
#endif

   return cs_binary;
}

struct radv_shader *
radv_compute_shader_create(struct radv_device *device, struct vk_pipeline_cache *cache,
                           struct radv_shader_stage *cs_stage, bool skip_cache, bool is_internal)
{
   const struct radv_compiler_info *compiler_info = &device->compiler_info;
   struct radv_shader_debug_info cs_dbg = {0};
   struct radv_shader_binary *cs_binary;
   struct radv_shader *cs_shader;

   cs_binary = radv_compute_shader_compile(compiler_info, cs_stage, is_internal, &cs_dbg);
   if (!cs_binary) {
      radv_shader_debug_info_finish(&cs_dbg);
      return NULL;
   }

   cs_shader = radv_shader_create(device, cache, cs_binary, skip_cache, &cs_dbg);

   free(cs_binary);
   return cs_shader;
}

void
radv_precompute_registers_hw_cs(struct radv_device *device, struct radv_shader *shader)
{
   const struct radv_physical_device *pdev = radv_device_physical(device);
   const struct radv_shader_info *info = &shader->info;
   struct radv_shader_regs *regs = &shader->regs;

   regs->cs.compute_resource_limits = radv_get_compute_resource_limits(pdev, info);

   if (!info->cs.has_variable_block_size) {
      if (pdev->info.gfx_level >= GFX12) {
         regs->cs.compute_num_thread_x = S_00B81C_NUM_THREAD_FULL_GFX12(info->cs.block_size[0]);
         regs->cs.compute_num_thread_y = S_00B820_NUM_THREAD_FULL_GFX12(info->cs.block_size[1]);

         if (info->cs.derivative_group == DERIVATIVE_GROUP_QUADS) {
            regs->cs.compute_num_thread_x |= S_00B81C_INTERLEAVE_BITS_X(1);
            regs->cs.compute_num_thread_y |= S_00B820_INTERLEAVE_BITS_Y(1);
         }
      } else {
         regs->cs.compute_num_thread_x = S_00B81C_NUM_THREAD_FULL_GFX6(info->cs.block_size[0]);
         regs->cs.compute_num_thread_y = S_00B820_NUM_THREAD_FULL_GFX6(info->cs.block_size[1]);
      }
      regs->cs.compute_num_thread_z = S_00B824_NUM_THREAD_FULL(info->cs.block_size[2]);
   }
}
