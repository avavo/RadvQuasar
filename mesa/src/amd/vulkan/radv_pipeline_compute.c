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
#include "tools/radv_rmv.h"
#include "util/mesa-blake3.h"
#include "util/os_time.h"
#include "quasar_diagnostics.h"
#include "radv_pipeline_binary.h"
#include "radv_pipeline_cache.h"
#include "radv_physical_device.h"
#include "radv_shader.h"
#include "radv_shader_compute.h"
#include "vk_pipeline.h"
#include "vk_util.h"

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

#endif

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
radv_compute_pipeline_compile(struct radv_device *device, struct vk_pipeline_cache *cache,
                              const VkComputePipelineCreateInfo *pCreateInfo, struct radv_compute_pipeline *pipeline)
{
   VK_FROM_HANDLE(radv_pipeline_layout, pipeline_layout, pCreateInfo->layout);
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
      /* The installed Quasar RSRC profile is measured for Xclipse 940/MAGELLAN only. */
      const bool quasar_install =
         radv_device_physical(device)->info.xclipse_model == AC_XCLIPSE_940 &&
         radv_quasar_option("RADV_QUASAR_INSTALL", pipeline->base.is_internal);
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
      const VkPipelineShaderStageCreateInfo *pStage = &pCreateInfo->stage;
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

   radv_pipeline_stage_init(pipeline->base.create_flags, &pCreateInfo->stage, pipeline_layout, &stage_key, &cs_stage);

   pipeline->base.shaders[MESA_SHADER_COMPUTE] =
      radv_compute_shader_create(device, cache, &cs_stage, skip_shaders_cache, pipeline->base.is_internal);

   if (!pipeline->base.shaders[MESA_SHADER_COMPUTE]) {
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

   if (radv_can_dump_shader_stats(&device->compiler_info, cs_stage.nir)) {
      radv_dump_shader_stats(device, &pipeline->base, pipeline->base.shaders[MESA_SHADER_COMPUTE], stderr);
   }
   radv_pipeline_stage_finish(&cs_stage);

done:
   pipeline_feedback.duration = os_time_get_nano() - pipeline_start;

   const VkPipelineCreationFeedbackCreateInfo *creation_feedback =
      vk_find_struct_const(pCreateInfo->pNext, PIPELINE_CREATION_FEEDBACK_CREATE_INFO);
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

static VkResult
radv_compute_pipeline_create(VkDevice _device, VkPipelineCache _cache, const VkComputePipelineCreateInfo *pCreateInfo,
                             const VkAllocationCallbacks *pAllocator, VkPipeline *pPipeline)
{
   VK_FROM_HANDLE(radv_device, device, _device);
   VK_FROM_HANDLE(vk_pipeline_cache, cache, _cache);
   struct radv_compute_pipeline *pipeline;
   VkResult result;

   pipeline = vk_zalloc2(&device->vk.alloc, pAllocator, sizeof(*pipeline), 8, VK_SYSTEM_ALLOCATION_SCOPE_OBJECT);
   if (pipeline == NULL) {
      return vk_error(device, VK_ERROR_OUT_OF_HOST_MEMORY);
   }

   radv_pipeline_init(device, &pipeline->base, RADV_PIPELINE_COMPUTE);
   pipeline->base.create_flags = vk_compute_pipeline_create_flags(pCreateInfo);
   pipeline->base.is_internal = _cache == device->meta_state.cache;

   const VkPipelineBinaryInfoKHR *binary_info = vk_find_struct_const(pCreateInfo->pNext, PIPELINE_BINARY_INFO_KHR);

   if (binary_info && binary_info->binaryCount > 0) {
      result = radv_compute_pipeline_import_binary(device, pipeline, binary_info);
   } else {
      result = radv_compute_pipeline_compile(device, cache, pCreateInfo, pipeline);
   }

   if (result != VK_SUCCESS) {
      radv_pipeline_destroy(device, &pipeline->base, pAllocator);
      return result;
   }

   radv_pipeline_report_pso_history(device, &pipeline->base);

   *pPipeline = radv_pipeline_to_handle(&pipeline->base);
   radv_rmv_log_compute_pipeline_create(device, &pipeline->base, pipeline->base.is_internal);
   return VK_SUCCESS;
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
   VkResult result = VK_SUCCESS;
   unsigned i = 0;
   const uint64_t profile_start = quasar_profile_enabled() ? quasar_time_ns() : 0;
   const uint64_t profile_cpu_start = quasar_profile_cpu_enabled() ? quasar_cpu_time_ns() : 0;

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

   if (profile_start || profile_cpu_start) {
      uint64_t wall_ns = 0;
      uint64_t cpu_ns = 0;
      if (profile_start) {
         const uint64_t completed = quasar_time_ns();
         if (completed >= profile_start)
            wall_ns = completed - profile_start;
      }
      if (profile_cpu_start) {
         const uint64_t completed = quasar_cpu_time_ns();
         if (completed >= profile_cpu_start)
            cpu_ns = completed - profile_cpu_start;
      }
      quasar_profile_compute_pipeline(wall_ns, cpu_ns, count);
   }

   return result;
}
