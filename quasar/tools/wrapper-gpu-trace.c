#include "wrapper-gpu-trace.h"
#include "wrapper-frame-trace.h"
#include "wrapper_private.h"
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

struct wrapper_gpu_trace {
   struct wrapper_gpu_trace *next;
   struct wrapper_queue *queue;
   VkQueryPool queries;
   VkCommandPool pool;
   VkCommandBuffer *commands;
   uint64_t *cpu_times;
   unsigned count;
   unsigned limit;
   bool finished;
   float period;
};

static pthread_mutex_t gpu_mutex = PTHREAD_MUTEX_INITIALIZER;
static struct wrapper_gpu_trace *gpu_states;

static void
gpu_release(struct wrapper_gpu_trace *state)
{
   struct wrapper_device *device = state->queue->device;
   if (state->pool)
      device->dispatch_table.DestroyCommandPool(device->dispatch_handle, state->pool, NULL);
   if (state->queries)
      device->dispatch_table.DestroyQueryPool(device->dispatch_handle, state->queries, NULL);
   state->pool = VK_NULL_HANDLE;
   state->queries = VK_NULL_HANDLE;
   free(state->commands);
   free(state->cpu_times);
   state->commands = NULL;
   state->cpu_times = NULL;
   state->finished = true;
}

static void
gpu_finish(struct wrapper_gpu_trace *state)
{
   struct wrapper_device *device = state->queue->device;
   VkResult idle = device->dispatch_table.QueueWaitIdle(state->queue->dispatch_handle);
   for (unsigned i = 0; i < state->count; ++i) {
      uint64_t values[2] = {0};
      VkResult result = idle;
      if (idle == VK_SUCCESS)
         result = device->dispatch_table.GetQueryPoolResults(device->dispatch_handle,
            state->queries, i * 2, 2, sizeof(values), values, sizeof(uint64_t), VK_QUERY_RESULT_64_BIT);
      wrapper_frame_gpu((uint64_t)(uintptr_t)state->queue, i, state->cpu_times[i],
                        values[0], values[1], state->period, result);
   }
   gpu_release(state);
}

static struct wrapper_gpu_trace *
gpu_state(struct wrapper_queue *queue)
{
   pthread_mutex_lock(&gpu_mutex);
   struct wrapper_gpu_trace *state = gpu_states;
   while (state && state->queue != queue)
      state = state->next;
   if (state) {
      pthread_mutex_unlock(&gpu_mutex);
      return state;
   }
   const char *option = getenv("WRAPPER_GPU_TRACE_SUBMITS");
   unsigned limit = option ? strtoul(option, NULL, 10) : 0;
   if (!limit || limit > 128) {
      pthread_mutex_unlock(&gpu_mutex);
      return NULL;
   }
   state = calloc(1, sizeof(*state));
   if (!state) {
      pthread_mutex_unlock(&gpu_mutex);
      return NULL;
   }
   state->queue = queue;
   state->limit = limit;
   state->next = gpu_states;
   gpu_states = state;
   struct wrapper_device *device = queue->device;
   uint32_t family_count = 0;
   struct wrapper_physical_device *physical = device->physical;
   physical->dispatch_table.GetPhysicalDeviceQueueFamilyProperties(physical->dispatch_handle, &family_count, NULL);
   VkQueueFamilyProperties *families = calloc(family_count, sizeof(*families));
   if (!families)
      goto fail;
   physical->dispatch_table.GetPhysicalDeviceQueueFamilyProperties(physical->dispatch_handle, &family_count, families);
   uint32_t family = queue->vk.queue_family_index;
   bool supported = family < family_count && families[family].timestampValidBits &&
                    (families[family].queueFlags & (VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT));
   free(families);
   if (!supported)
      goto fail;
   state->period = device->physical->properties2.properties.limits.timestampPeriod;
   VkCommandPoolCreateInfo pool = {
      .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
      .queueFamilyIndex = queue->vk.queue_family_index,
   };
   VkQueryPoolCreateInfo queries = {
      .sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
      .queryType = VK_QUERY_TYPE_TIMESTAMP, .queryCount = limit * 2,
   };
   if (device->dispatch_table.CreateCommandPool(device->dispatch_handle, &pool, NULL, &state->pool) != VK_SUCCESS ||
       device->dispatch_table.CreateQueryPool(device->dispatch_handle, &queries, NULL, &state->queries) != VK_SUCCESS)
      goto fail;
   state->commands = calloc(limit * 2, sizeof(VkCommandBuffer));
   state->cpu_times = calloc(limit, sizeof(uint64_t));
   if (!state->commands || !state->cpu_times)
      goto fail;
   VkCommandBufferAllocateInfo allocation = {
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
      .commandPool = state->pool, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
      .commandBufferCount = limit * 2,
   };
   if (device->dispatch_table.AllocateCommandBuffers(device->dispatch_handle, &allocation, state->commands) != VK_SUCCESS)
      goto fail;
   for (unsigned i = 0; i < limit * 2; ++i) {
      VkCommandBufferBeginInfo begin = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
      VkCommandBuffer command = state->commands[i];
      if (device->dispatch_table.BeginCommandBuffer(command, &begin) != VK_SUCCESS)
         goto fail;
      if (!(i & 1))
         device->dispatch_table.CmdResetQueryPool(command, state->queries, i, 2);
      device->dispatch_table.CmdWriteTimestamp(command,
         (i & 1) ? VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT : VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
         state->queries, i);
      if (device->dispatch_table.EndCommandBuffer(command) != VK_SUCCESS)
         goto fail;
   }
   pthread_mutex_unlock(&gpu_mutex);
   return state;
fail:
   gpu_release(state);
   pthread_mutex_unlock(&gpu_mutex);
   return state;
}

struct wrapper_gpu_trace *
wrapper_gpu_begin(struct wrapper_queue *queue, uint32_t count, VkSubmitInfo2 *submits, uint64_t cpu_time)
{
   if (!cpu_time || !count)
      return NULL;
   struct wrapper_gpu_trace *state = gpu_state(queue);
   if (!state || state->finished)
      return NULL;
   const uint32_t first_count = submits[0].commandBufferInfoCount;
   const uint32_t last_count = submits[count - 1].commandBufferInfoCount;
   VkCommandBufferSubmitInfo *first = calloc(first_count + (count == 1 ? 2 : 1), sizeof(*first));
   VkCommandBufferSubmitInfo *last = count == 1 ? first : calloc(last_count + 1, sizeof(*last));
   if (!first || !last) {
      free(first);
      if (count != 1)
         free(last);
      return NULL;
   }
   first[0] = (VkCommandBufferSubmitInfo) {
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
      .commandBuffer = state->commands[state->count * 2], .deviceMask = 1,
   };
   if (first_count)
      memcpy(first + 1, submits[0].pCommandBufferInfos, first_count * sizeof(*first));
   if (count != 1 && last_count)
      memcpy(last, submits[count - 1].pCommandBufferInfos, last_count * sizeof(*last));
   unsigned last_index = count == 1 ? first_count + 1 : last_count;
   last[last_index] = (VkCommandBufferSubmitInfo) {
      .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
      .commandBuffer = state->commands[state->count * 2 + 1], .deviceMask = 1,
   };
   free((void *)submits[0].pCommandBufferInfos);
   submits[0].pCommandBufferInfos = first;
   submits[0].commandBufferInfoCount = first_count + (count == 1 ? 2 : 1);
   if (count != 1) {
      free((void *)submits[count - 1].pCommandBufferInfos);
      submits[count - 1].pCommandBufferInfos = last;
      submits[count - 1].commandBufferInfoCount = last_count + 1;
   }
   state->cpu_times[state->count] = cpu_time;
   return state;
}

void
wrapper_gpu_end(struct wrapper_gpu_trace *state, VkResult result)
{
   if (!state)
      return;
   if (result == VK_SUCCESS)
      ++state->count;
   if (result != VK_SUCCESS || state->count == state->limit)
      gpu_finish(state);
}

void
wrapper_gpu_destroy_device(struct wrapper_device *device)
{
   pthread_mutex_lock(&gpu_mutex);
   struct wrapper_gpu_trace **link = &gpu_states;
   while (*link) {
      struct wrapper_gpu_trace *state = *link;
      if (state->queue->device != device) {
         link = &state->next;
         continue;
      }
      *link = state->next;
      if (!state->finished)
         gpu_finish(state);
      free(state);
   }
   pthread_mutex_unlock(&gpu_mutex);
}
