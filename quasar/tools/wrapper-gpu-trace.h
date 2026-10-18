#pragma once
#include <stdint.h>
#include <vulkan/vulkan_core.h>
struct wrapper_queue;
struct wrapper_device;
struct wrapper_gpu_trace;
struct wrapper_gpu_trace *wrapper_gpu_begin(struct wrapper_queue *, uint32_t, VkSubmitInfo2 *, uint64_t);
void wrapper_gpu_end(struct wrapper_gpu_trace *, VkResult);
void wrapper_gpu_destroy_device(struct wrapper_device *);
