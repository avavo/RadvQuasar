/* SPDX-License-Identifier: MIT
 * GPA timing sessions backed by GPU timestamp queries. Counter collection,
 * thread tracing, and clock control remain separate, unadvertised features.
 */
#include "radv_buffer.h"
#include "radv_cmd_buffer.h"
#include "radv_cs.h"
#include "radv_device.h"
#include "radv_entrypoints.h"
#include "radv_physical_device.h"
#include "radv_query.h"
#include "vk_alloc.h"
#include "vk_log.h"
#include <string.h>
#ifndef _WIN32
#include <fcntl.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include "drm-uapi/amdgpu_drm.h"
#include "winsys/amdgpu/radv_amdgpu_winsys.h"
#endif

/* Timestamp commands replicate queries for a multiview render pass. */
#define GPA_VIEWS 32
struct radv_gpa_sample {
   struct radv_gpa_sample *next;
   VkQueryPool pool;
   VkPipelineStageFlags post_stage;
   bool flush;
};
struct radv_gpa_session {
   struct vk_object_base base;
   struct radv_gpa_session *source;
   struct radv_gpa_sample *samples, **tail;
   uint32_t sample_count;
   uint32_t record_count, next_sample;
   VkQueryPool completion;
   bool begun, ended;
};
VK_DEFINE_NONDISP_HANDLE_CASTS(radv_gpa_session, base, VkGpaSessionAMD, VK_OBJECT_TYPE_GPA_SESSION_AMD)

static VkResult
gpa_pool(struct radv_device *device, unsigned count, VkQueryPool *pool)
{
   const VkQueryPoolCreateInfo info = {.sType=VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
      .queryType=VK_QUERY_TYPE_TIMESTAMP, .queryCount=count};
   VkResult result = radv_CreateQueryPool(radv_device_to_handle(device), &info, NULL, pool);
   if (result == VK_SUCCESS)
      radv_ResetQueryPool(radv_device_to_handle(device), *pool, 0, count);
   return result;
}

static void
gpa_clear_samples(struct radv_device *device, struct radv_gpa_session *session)
{
   while (session->samples) {
      struct radv_gpa_sample *sample = session->samples;
      session->samples = sample->next;
      radv_DestroyQueryPool(radv_device_to_handle(device), sample->pool, NULL);
      vk_free(&device->vk.alloc, sample);
   }
   session->tail = &session->samples;
   session->sample_count = 0;
}

static VkResult
gpa_add_sample(struct radv_device *device, struct radv_gpa_session *session,
               struct radv_gpa_sample **out)
{
   struct radv_gpa_sample *sample = vk_zalloc(&device->vk.alloc, sizeof(*sample), 8,
                                              VK_SYSTEM_ALLOCATION_SCOPE_OBJECT);
   if (!sample) return VK_ERROR_OUT_OF_HOST_MEMORY;
   VkResult result = gpa_pool(device, 2 * GPA_VIEWS, &sample->pool);
   if (result != VK_SUCCESS) { vk_free(&device->vk.alloc, sample); return result; }
   *session->tail = sample;
   session->tail = &sample->next;
   session->sample_count++;
   *out = sample;
   return VK_SUCCESS;
}

VKAPI_ATTR VkResult VKAPI_CALL
radv_CreateGpaSessionAMD(VkDevice _device, const VkGpaSessionCreateInfoAMD *info,
                          const VkAllocationCallbacks *alloc, VkGpaSessionAMD *out)
{
   VK_FROM_HANDLE(radv_device, device, _device);
   struct radv_gpa_session *session = vk_zalloc2(&device->vk.alloc, alloc, sizeof(*session), 8,
                                                  VK_SYSTEM_ALLOCATION_SCOPE_OBJECT);
   if (!session) return vk_error(device, VK_ERROR_OUT_OF_HOST_MEMORY);
   vk_object_base_init(&device->vk, &session->base, VK_OBJECT_TYPE_GPA_SESSION_AMD);
   session->tail = &session->samples;
   session->source = radv_gpa_session_from_handle(info->secondaryCopySource);
   VkResult result = gpa_pool(device, GPA_VIEWS, &session->completion);
   if (result == VK_SUCCESS && session->source) {
      unsigned copied = 0;
      for (struct radv_gpa_sample *src = session->source->samples;
           src && copied < session->source->record_count; src = src->next, copied++) {
         struct radv_gpa_sample *sample;
         result = gpa_add_sample(device, session, &sample);
         if (result != VK_SUCCESS) break;
         sample->post_stage = src->post_stage;
         sample->flush = src->flush;
      }
      session->record_count = copied;
   }
   if (result != VK_SUCCESS) {
      gpa_clear_samples(device, session);
      radv_DestroyQueryPool(_device, session->completion, NULL);
      vk_object_base_finish(&session->base);
      vk_free2(&device->vk.alloc, alloc, session);
      return result;
   }
   *out = radv_gpa_session_to_handle(session);
   return VK_SUCCESS;
}

VKAPI_ATTR void VKAPI_CALL
radv_DestroyGpaSessionAMD(VkDevice _device, VkGpaSessionAMD handle, const VkAllocationCallbacks *alloc)
{
   VK_FROM_HANDLE(radv_device, device, _device);
   VK_FROM_HANDLE(radv_gpa_session, session, handle);
   if (!session) return;
   gpa_clear_samples(device, session);
   radv_DestroyQueryPool(_device, session->completion, NULL);
   vk_object_base_finish(&session->base);
   vk_free2(&device->vk.alloc, alloc, session);
}

VKAPI_ATTR VkResult VKAPI_CALL
radv_CmdBeginGpaSessionAMD(VkCommandBuffer cb, VkGpaSessionAMD handle)
{
   VK_FROM_HANDLE(radv_gpa_session, session, handle);
   if (session->begun || session->ended) return VK_ERROR_VALIDATION_FAILED;
   session->begun = true;
   session->next_sample = session->record_count = 0;
   radv_CmdResetQueryPool(cb, session->completion, 0, GPA_VIEWS);
   return VK_SUCCESS;
}

VKAPI_ATTR VkResult VKAPI_CALL
radv_CmdEndGpaSessionAMD(VkCommandBuffer cb, VkGpaSessionAMD handle)
{
   VK_FROM_HANDLE(radv_gpa_session, session, handle);
   if (!session->begun || session->ended) return VK_ERROR_VALIDATION_FAILED;
   radv_CmdWriteTimestamp2(cb, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, session->completion, 0);
   session->ended = true;
   return VK_SUCCESS;
}

static void
gpa_flush(VkCommandBuffer cb)
{
   VK_FROM_HANDLE(radv_cmd_buffer, cmd, cb);
   cmd->state.flush_bits |= RADV_CMD_FLUSH_ALL_COMPUTE | RADV_CMD_FLUSH_AND_INV_FRAMEBUFFER |
                            RADV_CMD_FLAG_VS_PARTIAL_FLUSH | RADV_CMD_FLAG_PS_PARTIAL_FLUSH;
}

VKAPI_ATTR VkResult VKAPI_CALL
radv_CmdBeginGpaSampleAMD(VkCommandBuffer cb, VkGpaSessionAMD handle,
                          const VkGpaSampleBeginInfoAMD *info, uint32_t *id)
{
   VK_FROM_HANDLE(radv_cmd_buffer, cmd, cb);
   VK_FROM_HANDLE(radv_gpa_session, session, handle);
   if (!session->begun || session->ended || info->sampleType != VK_GPA_SAMPLE_TYPE_TIMING_AMD)
      return VK_ERROR_VALIDATION_FAILED;
   struct radv_gpa_sample *sample = session->samples;
   for (unsigned i=0; sample && i<session->next_sample; i++) sample=sample->next;
   if (!sample) {
      VkResult result = gpa_add_sample(radv_cmd_buffer_device(cmd), session, &sample);
      if (result != VK_SUCCESS) return result;
   }
   sample->post_stage = info->timingPostSample;
   sample->flush = info->cacheFlushOnCounterCollection;
   *id = session->next_sample++;
   session->record_count = session->next_sample;
   radv_CmdResetQueryPool(cb, sample->pool, 0, 2 * GPA_VIEWS);
   if (sample->flush) gpa_flush(cb);
   radv_CmdWriteTimestamp2(cb, info->timingPreSample, sample->pool, 0);
   return VK_SUCCESS;
}

static struct radv_gpa_sample *
gpa_sample(struct radv_gpa_session *session, unsigned id)
{
   struct radv_gpa_sample *sample = session->samples;
   while (sample && id--) sample = sample->next;
   return sample;
}

VKAPI_ATTR void VKAPI_CALL
radv_CmdEndGpaSampleAMD(VkCommandBuffer cb, VkGpaSessionAMD handle, uint32_t id)
{
   VK_FROM_HANDLE(radv_gpa_session, session, handle);
   struct radv_gpa_sample *sample = gpa_sample(session, id);
   if (!sample) return;
   if (sample->flush) gpa_flush(cb);
   radv_CmdWriteTimestamp2(cb, sample->post_stage, sample->pool, GPA_VIEWS);
}

VKAPI_ATTR VkResult VKAPI_CALL
radv_GetGpaSessionStatusAMD(VkDevice device, VkGpaSessionAMD handle)
{
   VK_FROM_HANDLE(radv_gpa_session, session, handle);
   uint64_t timestamp;
   return radv_GetQueryPoolResults(device, session->completion, 0, 1, sizeof(timestamp), &timestamp,
                                   sizeof(timestamp), VK_QUERY_RESULT_64_BIT);
}

VKAPI_ATTR VkResult VKAPI_CALL
radv_GetGpaSessionResultsAMD(VkDevice device, VkGpaSessionAMD handle, uint32_t id,
                             size_t *size, void *data)
{
   VK_FROM_HANDLE(radv_gpa_session, session, handle);
   struct radv_gpa_sample *sample = gpa_sample(session, id);
   if (!sample || id >= session->record_count) return VK_ERROR_VALIDATION_FAILED;
   if (!data) { *size = 2 * sizeof(uint64_t); return VK_SUCCESS; }
   if (*size < 2 * sizeof(uint64_t)) { *size = 0; return VK_INCOMPLETE; }
   VkResult result = radv_GetGpaSessionStatusAMD(device, handle);
   if (result != VK_SUCCESS) return result;
   uint64_t timestamps[2];
   result = radv_GetQueryPoolResults(device, sample->pool, 0, 1, sizeof(uint64_t), &timestamps[0],
                                    sizeof(uint64_t), VK_QUERY_RESULT_64_BIT);
   if (result != VK_SUCCESS) return result;
   result = radv_GetQueryPoolResults(device, sample->pool, GPA_VIEWS, 1, sizeof(uint64_t), &timestamps[1],
                                    sizeof(uint64_t), VK_QUERY_RESULT_64_BIT);
   if (result != VK_SUCCESS) return result;
   memcpy(data, timestamps, sizeof(timestamps));
   *size = sizeof(timestamps);
   return VK_SUCCESS;
}

VKAPI_ATTR VkResult VKAPI_CALL
radv_ResetGpaSessionAMD(VkDevice _device, VkGpaSessionAMD handle)
{
   VK_FROM_HANDLE(radv_device, device, _device);
   VK_FROM_HANDLE(radv_gpa_session, session, handle);
   radv_ResetQueryPool(_device, session->completion, 0, GPA_VIEWS);
   /* Recorded command buffers retain query-pool addresses across a GPA reset.
    * Reset the backing storage in place instead of freeing those addresses. */
   for (struct radv_gpa_sample *sample = session->samples; sample; sample = sample->next)
      radv_ResetQueryPool(_device, sample->pool, 0, 2 * GPA_VIEWS);
   session->next_sample = 0;
   session->begun = session->ended = false;
   return VK_SUCCESS;
}

VKAPI_ATTR void VKAPI_CALL
radv_CmdCopyGpaSessionResultsAMD(VkCommandBuffer cb, VkGpaSessionAMD handle)
{
   VK_FROM_HANDLE(radv_cmd_buffer, cmd, cb);
   VK_FROM_HANDLE(radv_gpa_session, session, handle);
   struct radv_gpa_sample *src = session->source ? session->source->samples : NULL;
   for (struct radv_gpa_sample *dst = session->samples; src && dst; src = src->next, dst = dst->next) {
      struct radv_query_pool *pool = radv_query_pool_from_handle(dst->pool);
      radv_cs_add_buffer(radv_cmd_buffer_device(cmd)->ws, cmd->cs->b, pool->bo);
      for (unsigned i=0; i<2; i++) {
         const unsigned query = i * GPA_VIEWS;
         const VkStridedDeviceAddressRangeKHR range = {.address=radv_buffer_get_va(pool->bo) + pool->stride * query,
                                                        .stride=8, .size=8};
         radv_CmdCopyQueryPoolResultsToMemoryKHR(cb, src->pool, query, 1, &range, 0,
                                                VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT);
      }
   }
   radv_CmdWriteTimestamp2(cb, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, session->completion, 0);
   session->ended = true;
}

VKAPI_ATTR VkResult VKAPI_CALL
radv_GetGpaDeviceClockInfoAMD(VkDevice _device, VkGpaDeviceGetClockInfoAMD *out)
{
#ifndef _WIN32
   VK_FROM_HANDLE(radv_device, device, _device);
   int fd = dup(radv_amdgpu_winsys(device->ws)->fd);
   if (fd < 0) return VK_ERROR_UNKNOWN;
   uint32_t frequencies[2] = {0};
   const unsigned sensors[] = {AMDGPU_INFO_SENSOR_GFX_SCLK, AMDGPU_INFO_SENSOR_GFX_MCLK};
   struct drm_amdgpu_info_device maximum = {0};
   struct drm_amdgpu_info info = {.query=AMDGPU_INFO_DEV_INFO, .return_pointer=(uintptr_t)&maximum,
                                  .return_size=sizeof(maximum)};
   int result = ioctl(fd, DRM_IOCTL_AMDGPU_INFO, &info);
   for (unsigned i=0; !result && i<2; i++) {
      info = (struct drm_amdgpu_info){.query=AMDGPU_INFO_SENSOR, .return_pointer=(uintptr_t)&frequencies[i],
                                      .return_size=sizeof(uint32_t), .sensor_info.type=sensors[i]};
      result = ioctl(fd, DRM_IOCTL_AMDGPU_INFO, &info);
   }
   close(fd);
   if (result || !maximum.max_engine_clock || !maximum.max_memory_clock) return VK_ERROR_UNKNOWN;
   out->engineClockFrequency = frequencies[0];
   out->memoryClockFrequency = frequencies[1];
   out->engineClockRatioToPeak = frequencies[0] * 1000.0f / maximum.max_engine_clock;
   out->memoryClockRatioToPeak = frequencies[1] * 1000.0f / maximum.max_memory_clock;
   return VK_SUCCESS;
#else
   return VK_ERROR_UNKNOWN;
#endif
}

VKAPI_ATTR VkResult VKAPI_CALL
radv_SetGpaDeviceClockModeAMD(VkDevice device, VkGpaDeviceClockModeInfoAMD *info)
{
   /* clockModes is false: only a read-only query can be handled here. */
   if (info->clockMode != VK_GPA_DEVICE_CLOCK_MODE_QUERY_AMD) return VK_ERROR_VALIDATION_FAILED;
   VkGpaDeviceGetClockInfoAMD clocks = {.sType=VK_STRUCTURE_TYPE_GPA_DEVICE_GET_CLOCK_INFO_AMD};
   VkResult result = radv_GetGpaDeviceClockInfoAMD(device, &clocks);
   if (result == VK_SUCCESS) {
      info->engineClockRatioToPeak = clocks.engineClockRatioToPeak;
      info->memoryClockRatioToPeak = clocks.memoryClockRatioToPeak;
   }
   return result;
}
