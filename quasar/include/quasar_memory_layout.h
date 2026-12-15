/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_MEMORY_LAYOUT_H
#define QUASAR_MEMORY_LAYOUT_H
#include <stdbool.h>
#include <stdint.h>
#include <vulkan/vulkan_core.h>
#include "quasar_memory_pressure.h"

static inline void
quasar_memory_limit_report(struct quasar_memory_snapshot memory, const char *reserve_option,
                           const VkPhysicalDeviceMemoryProperties *properties,
                           VkPhysicalDeviceMemoryBudgetPropertiesEXT *report)
{
   if (!memory.available_valid) return;
   uint64_t sizes[VK_MAX_MEMORY_HEAPS];
   for (unsigned i = 0; i < properties->memoryHeapCount; ++i)
      sizes[i] = properties->memoryHeaps[i].size;
   quasar_memory_distribute_budget(memory.available, quasar_memory_reserve_option(memory.total, reserve_option),
      properties->memoryHeapCount, sizes, report->heapUsage, report->heapBudget);
   /* VK_EXT_memory_budget requires a nonzero budget for each advertised heap,
    * even when the available headroom is zero. Keep the floor conservative. */
   for (unsigned i = 0; i < properties->memoryHeapCount; ++i)
      if (sizes[i] && !report->heapBudget[i])
         report->heapBudget[i] = 1;
}

struct quasar_memory_heap_indices { int alias, secure; };

struct quasar_memory_alias {
   uint32_t heap, first_type, source_types[2];
};
static inline bool
quasar_memory_localize(VkPhysicalDeviceMemoryProperties *properties, int heap,
                      bool require_device_only, int *created_type)
{
   if (!properties || !created_type || heap < 0 ||
       properties->memoryHeapCount > VK_MAX_MEMORY_HEAPS ||
       (uint32_t)heap >= properties->memoryHeapCount ||
       properties->memoryTypeCount > VK_MAX_MEMORY_TYPES)
      return false;
   int added = -1;
   if (properties->memoryHeaps[heap].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) {
      bool device_only = false;
      for (uint32_t i = 0; i < properties->memoryTypeCount; ++i) {
         VkMemoryType type = properties->memoryTypes[i];
         device_only |= type.heapIndex == (uint32_t)heap &&
                        (type.propertyFlags | VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) ==
                           VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
      }
      bool append = require_device_only && !device_only;
      if (append && properties->memoryTypeCount == VK_MAX_MEMORY_TYPES)
         return false;
      for (uint32_t i = 0; i < properties->memoryTypeCount; ++i)
         if (properties->memoryTypes[i].heapIndex == (uint32_t)heap)
            properties->memoryTypes[i].propertyFlags |= VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
      if (append) {
         added = properties->memoryTypeCount++;
         properties->memoryTypes[added] = (VkMemoryType){VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, (uint32_t)heap};
      }
   }
   *created_type = added;
   return true;
}

static inline bool
quasar_memory_append_alias(VkPhysicalDeviceMemoryProperties *properties, int source_heap,
                          struct quasar_memory_alias *alias)
{
   if (!properties || !alias || source_heap < 0 ||
       (uint32_t)source_heap >= properties->memoryHeapCount ||
       properties->memoryHeapCount >= VK_MAX_MEMORY_HEAPS ||
       properties->memoryTypeCount > VK_MAX_MEMORY_TYPES - 2 ||
       !(properties->memoryHeaps[source_heap].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT))
      return false;
   uint32_t sources[2] = {UINT32_MAX, UINT32_MAX};
   const VkMemoryPropertyFlags flags[2] = {
      VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT | VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
      VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT};
   for (uint32_t i = 0; i < properties->memoryTypeCount; ++i) {
      if (properties->memoryTypes[i].heapIndex != (uint32_t)source_heap) continue;
      for (uint32_t kind = 0; kind < 2; ++kind)
         if (sources[kind] == UINT32_MAX && properties->memoryTypes[i].propertyFlags == flags[kind])
            sources[kind] = i;
   }
   if (sources[0] == UINT32_MAX || sources[1] == UINT32_MAX) return false;
   struct quasar_memory_alias result = {properties->memoryHeapCount, properties->memoryTypeCount,
                                        {sources[0], sources[1]}};
   properties->memoryHeaps[result.heap] = (VkMemoryHeap){UINT64_C(64) << 20, VK_MEMORY_HEAP_DEVICE_LOCAL_BIT};
   for (uint32_t i = 0; i < 2; ++i) {
      properties->memoryTypes[result.first_type + i] = properties->memoryTypes[sources[i]];
      properties->memoryTypes[result.first_type + i].heapIndex = result.heap;
   }
   ++properties->memoryHeapCount;
   properties->memoryTypeCount += 2;
   *alias = result;
   return true;
}
static inline uint64_t quasar_memory_alias_budget(uint64_t size) { return size - size / 16; }

static inline unsigned
quasar_memory_report_auxiliary(const VkPhysicalDeviceMemoryProperties *properties,
                               VkPhysicalDeviceMemoryBudgetPropertiesEXT *report,
                               int alias_heap, int secure_heap, uint64_t secure_usage)
{
   const struct { int index; uint64_t usage; bool alias; } heaps[] = {
      {alias_heap, 0, true}, {secure_heap, secure_usage, false},
   };
   unsigned written = 0;
   for (unsigned i = 0; i < sizeof(heaps) / sizeof(heaps[0]); ++i) {
      if (heaps[i].index < 0 || (unsigned)heaps[i].index >= properties->memoryHeapCount) continue;
      unsigned index = heaps[i].index;
      uint64_t size = properties->memoryHeaps[index].size;
      report->heapUsage[index] = heaps[i].usage;
      report->heapBudget[index] = heaps[i].alias ? quasar_memory_alias_budget(size) : size;
      ++written;
   }
   return written;
}
#endif
