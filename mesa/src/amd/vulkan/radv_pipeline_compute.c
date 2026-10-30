/*
 * Copyright © 2016 Red Hat.
 * Copyright © 2016 Bas Nieuwenhuizen
 *
 * based in part on anv driver which is:
 * Copyright © 2015 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 */

#include "meta/radv_meta.h"
#include "nir/nir.h"
#include "nir/radv_nir.h"
#include "tools/radv_rmv.h"
#include "util/mesa-blake3.h"
#include "util/os_time.h"
#include "quasar_diagnostics.h"
#include "util/u_atomic.h"
#include "radv_pipeline_binary.h"
#include "radv_pipeline_cache.h"
#include "radv_shader.h"
#include "radv_shader_args.h"
#include "vk_pipeline.h"
#include "vk_util.h"

#include "ac_binary.h"
#include "aco_interface.h"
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

static uint32_t *
radv_quasar_copy_code(struct radv_device *device, const struct radv_shader *shader)
{
   if (!shader || shader->code_size < 2 * sizeof(uint32_t))
      return NULL;
   uint32_t *code = malloc(shader->code_size);
   if (code && !radv_shader_get_code(device, shader, code)) {
      free(code);
      return NULL;
   }
   return code;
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

uint32_t
radv_get_compute_resource_limits(const struct radv_physical_device *pdev, const struct radv_shader_info *info)
{
   unsigned threads_per_threadgroup;
   unsigned threadgroups_per_cu = 1;
   unsigned waves_per_threadgroup;
   unsigned max_waves_per_sh = 0;

   /* Calculate best compute resource limits. */
   threads_per_threadgroup = info->cs.block_size[0] * info->cs.block_size[1] * info->cs.block_size[2];
   waves_per_threadgroup = DIV_ROUND_UP(threads_per_threadgroup, info->wave_size);

   if (pdev->info.gfx_level >= GFX10 && waves_per_threadgroup == 1)
      threadgroups_per_cu = 2;

   return ac_get_compute_resource_limits(&pdev->info, waves_per_threadgroup, max_waves_per_sh, threadgroups_per_cu);
}

void
radv_get_compute_shader_metadata(const struct radv_device *device, const struct radv_shader *cs,
                                 struct radv_compute_pipeline_metadata *metadata)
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

void
radv_compute_pipeline_init(struct radv_compute_pipeline *pipeline, const struct radv_pipeline_layout *layout,
                           struct radv_shader *shader)
{
   pipeline->base.need_indirect_descriptors |= radv_shader_need_indirect_descriptors(shader);
   pipeline->base.need_push_constants_upload |= radv_shader_need_push_constants_upload(shader);

   pipeline->base.push_constant_size = align(shader->info.push_constant_size, 4);
   if (layout)
      pipeline->base.dynamic_offset_count = layout->dynamic_offset_count;
}

struct radv_shader_binary *
radv_compile_cs(const struct radv_compiler_info *compiler_info, struct radv_shader_stage *cs_stage, bool is_internal,
                struct radv_shader_debug_info *dbg)
{

   /* Compile SPIR-V shader to NIR. */
   cs_stage->nir = radv_shader_spirv_to_nir(compiler_info, cs_stage, NULL, is_internal);

   NIR_PASS(_, cs_stage->nir, ac_nir_lower_indirect_derefs);
   NIR_PASS(_, cs_stage->nir, nir_lower_vars_to_ssa);

   radv_optimize_nir(cs_stage->nir, cs_stage->key.optimisations_disabled);

#ifdef RADV_QUASAR_SHADOW
   const bool quasar_install = radv_quasar_option("RADV_QUASAR_INSTALL", is_internal);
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
                             RADV_PIPELINE_COMPUTE, false, &cs_stage->info);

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
      memcpy(dbg->spirv, cs_stage->spirv.data, cs_stage->spirv.size);
      dbg->spirv_size = cs_stage->spirv.size;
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

void
radv_compute_pipeline_hash(const struct radv_device *device, const VkComputePipelineCreateInfo *pCreateInfo,
                           unsigned char *hash)
{
   VkPipelineCreateFlags2 create_flags = vk_compute_pipeline_create_flags(pCreateInfo);
   VK_FROM_HANDLE(radv_pipeline_layout, pipeline_layout, pCreateInfo->layout);
   const VkPipelineShaderStageCreateInfo *sinfo = &pCreateInfo->stage;
   blake3_hasher ctx;

   struct radv_shader_stage_key stage_key =
      radv_pipeline_get_shader_key(&device->compiler_info, sinfo, create_flags, pCreateInfo->pNext);

   _mesa_blake3_init(&ctx);
   radv_pipeline_hash(device, pipeline_layout, &ctx);
   radv_pipeline_hash_shader_stage(create_flags, sinfo, &stage_key, &ctx);
   _mesa_blake3_final(&ctx, hash);
}

static VkResult
radv_compute_pipeline_compile(const VkComputePipelineCreateInfo *pCreateInfo, struct radv_compute_pipeline *pipeline,
                              struct radv_pipeline_layout *pipeline_layout, struct radv_device *device,
                              struct vk_pipeline_cache *cache, const VkPipelineShaderStageCreateInfo *pStage,
                              const VkPipelineCreationFeedbackCreateInfo *creation_feedback)
{
   const struct radv_compiler_info *compiler_info = &device->compiler_info;
   const bool skip_shaders_cache = radv_pipeline_skip_shaders_cache(device, &pipeline->base);
   struct radv_shader_stage cs_stage = {0};
   VkPipelineCreationFeedback pipeline_feedback = {
      .flags = VK_PIPELINE_CREATION_FEEDBACK_VALID_BIT,
   };
   VkResult result = VK_SUCCESS;

   int64_t pipeline_start = os_time_get_nano();

   radv_compute_pipeline_hash(device, pCreateInfo, pipeline->base.blake3);

#ifdef RADV_QUASAR_SHADOW
   {
      const bool quasar_install = radv_quasar_option("RADV_QUASAR_INSTALL", pipeline->base.is_internal);
      const uint32_t backend_key[3] = {
         quasar_install ? 1u : 0u,
         quasar_install ? SGPU_ABI_VERSION : 0u,
         quasar_install ? SGPU_CODEGEN_VERSION : 0u,
      };
      const uint32_t profile_key =
         quasar_install ? sgpu_config_profile_digest(&sgpu_config_profile_xclipse940) : 0u;
      blake3_hasher ctx;
      _mesa_blake3_init(&ctx);
      _mesa_blake3_update(&ctx, pipeline->base.blake3, sizeof(pipeline->base.blake3));
      _mesa_blake3_update(&ctx, backend_key, sizeof(backend_key));
      _mesa_blake3_update(&ctx, &profile_key, sizeof(profile_key));
      _mesa_blake3_final(&ctx, pipeline->base.blake3);
   }
#endif

   pipeline->base.pipeline_hash = *(uint64_t *)pipeline->base.blake3;

   if (device->xclipse_wt && !pipeline->base.is_internal) {
      /* RADV_XCLIPSE_WRITER_TRACE: keep the SPIR-V of every application compute pipeline so the
       * pipelines named in the trace can be inspected and replayed.
       */
      VK_FROM_HANDLE(vk_shader_module, module, pStage->module);
      const VkShaderModuleCreateInfo *module_info =
         vk_find_struct_const(pStage->pNext, SHADER_MODULE_CREATE_INFO);
      const void *code = module ? (const void *)module->data : module_info ? (const void *)module_info->pCode : NULL;
      const size_t code_size = module ? module->size : module_info ? module_info->codeSize : 0;
      const char *dir = getenv("RADV_XCLIPSE_DUMP_DIR");
      char path[512];
      snprintf(path, sizeof(path), "%s/wt-cs-%016" PRIx64 ".spv", dir && dir[0] ? dir : "/data/local/tmp",
               pipeline->base.pipeline_hash);
      FILE *file = code && access(path, F_OK) ? fopen(path, "wb") : NULL;
      if (file) {
         fwrite(code, code_size, 1, file);
         fclose(file);
      }
   }

   bool found_in_application_cache = true;
   if (!skip_shaders_cache &&
       radv_compute_pipeline_cache_search(device, cache, pipeline, &found_in_application_cache)) {
      if (found_in_application_cache)
         pipeline_feedback.flags |= VK_PIPELINE_CREATION_FEEDBACK_APPLICATION_PIPELINE_CACHE_HIT_BIT;
#ifdef RADV_QUASAR_SHADOW
      if (radv_quasar_option("RADV_QUASAR_DUMP_ACO", pipeline->base.is_internal) ||
          radv_quasar_option("RADV_QUASAR_INSTALL", pipeline->base.is_internal)) {
         const struct radv_shader *hit = pipeline->base.shaders[MESA_SHADER_COMPUTE];
         uint32_t *code = radv_quasar_copy_code(device, hit);
         fprintf(stderr,
                 "radv_quasar_cache hit=1 install_requested=%d app_cache=%d exec_size=%u"
                 " code_size=%u first_words=%08x,%08x rsrc1=0x%08x rsrc2=0x%08x"
                 " rsrc3=0x%08x compiler=%s\n",
                 (int)radv_quasar_option("RADV_QUASAR_INSTALL", pipeline->base.is_internal),
                 (int)found_in_application_cache, hit ? hit->exec_size : 0,
                 hit ? hit->code_size : 0, code ? code[0] : 0, code ? code[1] : 0,
                 hit ? hit->config.rsrc1 : 0, hit ? hit->config.rsrc2 : 0,
                 hit ? hit->config.rsrc3 : 0,
                 code && code[0] == 0xb080400au ? "quasar" : "aco");
         free(code);
      }
#endif
      result = VK_SUCCESS;
      goto done;
   }

   if (pipeline->base.create_flags & VK_PIPELINE_CREATE_2_FAIL_ON_PIPELINE_COMPILE_REQUIRED_BIT)
      return VK_PIPELINE_COMPILE_REQUIRED;

   int64_t stage_start = os_time_get_nano();

   const struct radv_shader_stage_key stage_key =
      radv_pipeline_get_shader_key(compiler_info, &pCreateInfo->stage, pipeline->base.create_flags, pCreateInfo->pNext);

   radv_pipeline_stage_init(pipeline->base.create_flags, pStage, pipeline_layout, &stage_key, &cs_stage);

   struct radv_shader_debug_info cs_dbg = {0};
   struct radv_shader_binary *cs_binary =
      radv_compile_cs(compiler_info, &cs_stage, pipeline->base.is_internal, &cs_dbg);
   if (!cs_binary) {
      result = VK_ERROR_UNKNOWN;
      radv_pipeline_stage_finish(&cs_stage);
      goto done;
   }
   pipeline->base.shaders[MESA_SHADER_COMPUTE] =
      radv_shader_create(device, cache, cs_binary, skip_shaders_cache, &cs_dbg);
   if (!pipeline->base.shaders[MESA_SHADER_COMPUTE]) {
      free(cs_binary);
      result = VK_ERROR_OUT_OF_DEVICE_MEMORY;
      radv_pipeline_stage_finish(&cs_stage);
      goto done;
   }

#ifdef RADV_QUASAR_SHADOW
   if (radv_quasar_option("RADV_QUASAR_DUMP_ACO", pipeline->base.is_internal)) {
      const struct radv_shader *shader = pipeline->base.shaders[MESA_SHADER_COMPUTE];
      uint32_t *code = radv_quasar_copy_code(device, shader);
      fprintf(stderr, "radv_quasar_aco_words exec_size=%u code_size=%u vgprs=%u sgprs=%u"
              " rsrc1=%08x rsrc2=%08x rsrc3=%08x", shader->exec_size, shader->code_size,
              shader->config.num_vgprs, shader->config.num_sgprs, shader->config.rsrc1,
              shader->config.rsrc2, shader->config.rsrc3);
      for (unsigned i = 0; code && i < shader->exec_size / 4u; i++)
         fprintf(stderr, " %08x", code[i]);
      fprintf(stderr, "\n");
      free(code);
   }

   if (radv_quasar_option("RADV_QUASAR_INSTALL", pipeline->base.is_internal)) {
      const struct radv_shader *shader = pipeline->base.shaders[MESA_SHADER_COMPUTE];
      uint32_t *uploaded = radv_quasar_copy_code(device, shader);
      fprintf(stderr,
              "radv_quasar_install rc=0 program_installed=1 aco_compiled=0"
              " compiler=quasar shader_va=0x%llx code_size=%u exec_size=%u"
              " first_words=%08x,%08x rsrc1=0x%08x rsrc2=0x%08x rsrc3=0x%08x"
              " config=derived num_vgprs=%u num_sgprs=%u user_sgprs=%u"
              " block=%ux%ux%u wave=%u abi=%u codegen=%u cached=%d\n",
              (unsigned long long)radv_shader_get_va(shader), shader->code_size,
              shader->exec_size, uploaded ? uploaded[0] : 0, uploaded ? uploaded[1] : 0, shader->config.rsrc1,
              shader->config.rsrc2, shader->config.rsrc3, shader->config.num_vgprs,
              shader->config.num_sgprs, cs_stage.args.num_user_sgprs,
              shader->info.cs.block_size[0], shader->info.cs.block_size[1],
              shader->info.cs.block_size[2], shader->info.wave_size,
              SGPU_ABI_VERSION, SGPU_CODEGEN_VERSION, !skip_shaders_cache);
      free(uploaded);
   }
#endif

   cs_stage.feedback.duration += os_time_get_nano() - stage_start;

   if (!skip_shaders_cache) {
      radv_pipeline_cache_insert(device, cache, &pipeline->base);
   }

   free(cs_binary);
   if (radv_can_dump_shader_stats(&device->compiler_info, cs_stage.nir)) {
      radv_dump_shader_stats(device, &pipeline->base, pipeline->base.shaders[MESA_SHADER_COMPUTE], stderr);
   }
   radv_pipeline_stage_finish(&cs_stage);

done:
   pipeline_feedback.duration = os_time_get_nano() - pipeline_start;

   if (creation_feedback) {
      *creation_feedback->pPipelineCreationFeedback = pipeline_feedback;

      if (creation_feedback->pipelineStageCreationFeedbackCount) {
         assert(creation_feedback->pipelineStageCreationFeedbackCount == 1);
         creation_feedback->pPipelineStageCreationFeedbacks[0] = cs_stage.feedback;
      }
   }

   return result;
}

static VkResult
radv_compute_pipeline_import_binary(struct radv_device *device, struct radv_compute_pipeline *pipeline,
                                    const VkPipelineBinaryInfoKHR *binary_info)
{
   VK_FROM_HANDLE(radv_pipeline_binary, pipeline_binary, binary_info->pPipelineBinaries[0]);
   struct radv_shader *shader;
   struct blob_reader blob;

   assert(binary_info->binaryCount == 1);

   blob_reader_init(&blob, pipeline_binary->data, pipeline_binary->size);

   shader = radv_shader_deserialize(device, pipeline_binary->key, sizeof(pipeline_binary->key), &blob);
   if (!shader)
      return VK_ERROR_OUT_OF_DEVICE_MEMORY;

   pipeline->base.shaders[MESA_SHADER_COMPUTE] = shader;

   pipeline->base.pipeline_hash = *(uint64_t *)pipeline_binary->key;

   return VK_SUCCESS;
}

VkResult
radv_compute_pipeline_create(VkDevice _device, VkPipelineCache _cache, const VkComputePipelineCreateInfo *pCreateInfo,
                             const VkAllocationCallbacks *pAllocator, VkPipeline *pPipeline)
{
   VK_FROM_HANDLE(radv_device, device, _device);
   VK_FROM_HANDLE(vk_pipeline_cache, cache, _cache);
   VK_FROM_HANDLE(radv_pipeline_layout, pipeline_layout, pCreateInfo->layout);
   struct radv_compute_pipeline *pipeline;
   VkResult result;

   pipeline = vk_zalloc2(&device->vk.alloc, pAllocator, sizeof(*pipeline), 8, VK_SYSTEM_ALLOCATION_SCOPE_OBJECT);
   if (pipeline == NULL) {
      return vk_error(device, VK_ERROR_OUT_OF_HOST_MEMORY);
   }

   radv_pipeline_init(device, &pipeline->base, RADV_PIPELINE_COMPUTE);
   pipeline->base.create_flags = vk_compute_pipeline_create_flags(pCreateInfo);
   pipeline->base.is_internal = _cache == device->meta_state.cache;

   const VkPipelineCreationFeedbackCreateInfo *creation_feedback =
      vk_find_struct_const(pCreateInfo->pNext, PIPELINE_CREATION_FEEDBACK_CREATE_INFO);

   const VkPipelineBinaryInfoKHR *binary_info = vk_find_struct_const(pCreateInfo->pNext, PIPELINE_BINARY_INFO_KHR);

   if (binary_info && binary_info->binaryCount > 0) {
      result = radv_compute_pipeline_import_binary(device, pipeline, binary_info);
   } else {
      result = radv_compute_pipeline_compile(pCreateInfo, pipeline, pipeline_layout, device, cache, &pCreateInfo->stage,
                                             creation_feedback);
   }

   if (result != VK_SUCCESS) {
      radv_pipeline_destroy(device, &pipeline->base, pAllocator);
      return result;
   }

   radv_compute_pipeline_init(pipeline, pipeline_layout, pipeline->base.shaders[MESA_SHADER_COMPUTE]);

   radv_pipeline_report_pso_history(device, &pipeline->base);

   *pPipeline = radv_pipeline_to_handle(&pipeline->base);
   radv_rmv_log_compute_pipeline_create(device, &pipeline->base, pipeline->base.is_internal);
   return VK_SUCCESS;
}

static VkResult
radv_create_compute_pipelines(VkDevice _device, VkPipelineCache pipelineCache, uint32_t count,
                              const VkComputePipelineCreateInfo *pCreateInfos, const VkAllocationCallbacks *pAllocator,
                              VkPipeline *pPipelines)
{
   VkResult result = VK_SUCCESS;

   unsigned i = 0;
   for (; i < count; i++) {
      VkResult r;
      r = radv_compute_pipeline_create(_device, pipelineCache, &pCreateInfos[i], pAllocator, &pPipelines[i]);
      if (r != VK_SUCCESS) {
         result = r;
         pPipelines[i] = VK_NULL_HANDLE;

         VkPipelineCreateFlagBits2 create_flags = vk_compute_pipeline_create_flags(&pCreateInfos[i]);
         if (create_flags & VK_PIPELINE_CREATE_2_EARLY_RETURN_ON_FAILURE_BIT)
            break;
      }
   }

   for (; i < count; ++i)
      pPipelines[i] = VK_NULL_HANDLE;

   return result;
}

void
radv_destroy_compute_pipeline(struct radv_device *device, struct radv_compute_pipeline *pipeline)
{
   if (pipeline->base.shaders[MESA_SHADER_COMPUTE])
      radv_shader_unref(device, pipeline->base.shaders[MESA_SHADER_COMPUTE]);
}

VKAPI_ATTR VkResult VKAPI_CALL
radv_CreateComputePipelines(VkDevice _device, VkPipelineCache pipelineCache, uint32_t count,
                            const VkComputePipelineCreateInfo *pCreateInfos, const VkAllocationCallbacks *pAllocator,
                            VkPipeline *pPipelines)
{
   return radv_create_compute_pipelines(_device, pipelineCache, count, pCreateInfos, pAllocator, pPipelines);
}
