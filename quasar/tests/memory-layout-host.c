/* SPDX-License-Identifier: MIT */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "quasar_memory_layout.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
   {
      struct quasar_memory_snapshot normal = {.total = UINT64_C(12) << 30,
         .available = UINT64_C(3) << 30, .available_valid = true};
      struct quasar_memory_snapshot pressure = normal;
      pressure.available = UINT64_C(512) << 20;
      assert(!quasar_memory_release_suballoc(normal, UINT64_C(256) << 10, false, true));
      assert(quasar_memory_release_suballoc(normal, (UINT64_C(256) << 10) + 1, false, true));
      assert(!quasar_memory_release_suballoc(pressure, UINT64_C(64) << 10, false, true));
      assert(quasar_memory_release_suballoc(pressure, (UINT64_C(64) << 10) + 1, false, true));
      assert(!quasar_memory_release_suballoc(normal, UINT64_C(8) << 20, false, false));
      assert(quasar_memory_release_suballoc(normal, 4096, true, false));
      const uint64_t limit = quasar_memory_allocation_limit(normal.total);
      const uint64_t request = UINT64_C(2) << 20;
      const uint64_t cached = UINT64_C(4) << 20;
      const uint64_t used = limit - request + cached;
      assert(quasar_memory_trim_before_reject(normal, used, request, cached));
      assert(!quasar_memory_trim_before_reject(normal, used, request, 0));
      assert(!quasar_memory_reject(normal, used - cached, request));
      assert(!quasar_memory_trim_before_reject(normal, limit - request, request, cached));
   }
   assert(quasar_530_heap_preset_mb(0) == 0);
   assert(quasar_530_heap_preset_mb(UINT64_C(8) << 30) == 2048);
   assert(quasar_530_heap_preset_mb(UINT64_C(9) << 30) == 2048);
   assert(quasar_530_heap_preset_mb((UINT64_C(9) << 30) + 1) == 0);
   /* A fully pressured system must still report nonzero budgets for valid heaps. */
   {
      VkPhysicalDeviceMemoryProperties heaps = {0};
      VkPhysicalDeviceMemoryBudgetPropertiesEXT budget = {0};
      heaps.memoryHeapCount = 2;
      heaps.memoryHeaps[0].size = UINT64_C(4) << 30;
      heaps.memoryHeaps[1].size = UINT64_C(2) << 30;
      budget.heapUsage[1] = UINT64_C(64) << 20;
      struct quasar_memory_snapshot memory = {
         .total = UINT64_C(8) << 30, .available = 0, .available_valid = true
      };
      quasar_memory_limit_report(memory, NULL, &heaps, &budget);
      assert(budget.heapBudget[0] == 1);
      assert(budget.heapBudget[1] == budget.heapUsage[1]);
      assert(budget.heapBudget[0] <= heaps.memoryHeaps[0].size);
      memory.available = UINT64_C(3) << 30;
      /* The caller supplies fresh heap estimates before each limit pass. */
      budget.heapBudget[0] = heaps.memoryHeaps[0].size;
      budget.heapBudget[1] = heaps.memoryHeaps[1].size;
      quasar_memory_limit_report(memory, NULL, &heaps, &budget);
      assert(budget.heapBudget[0] > 1 && budget.heapBudget[1] >= budget.heapUsage[1]);
   }
   /* A shared-memory device must budget against available system RAM while
    * retaining its own existing usage in the reported budget. */
   {
      VkPhysicalDeviceMemoryProperties heaps = {0};
      VkPhysicalDeviceMemoryBudgetPropertiesEXT budget = {0};
      heaps.memoryHeapCount = 1;
      heaps.memoryHeaps[0].size = UINT64_C(6001) << 20;
      budget.heapBudget[0] = heaps.memoryHeaps[0].size;
      budget.heapUsage[0] = UINT64_C(3343) << 20;
      struct quasar_memory_snapshot memory = {
         .total = UINT64_C(7294) << 20, .available = UINT64_C(1536) << 20, .available_valid = true
      };
      quasar_memory_limit_report(memory, NULL, &heaps, &budget);
      assert(budget.heapBudget[0] == (UINT64_C(3855) << 20));
      assert(budget.heapUsage[0] == (UINT64_C(3343) << 20));
      memory.available = 0;
      budget.heapBudget[0] = heaps.memoryHeaps[0].size;
      quasar_memory_limit_report(memory, NULL, &heaps, &budget);
      assert(budget.heapBudget[0] == budget.heapUsage[0]);
      memory.available_valid = false;
      budget.heapBudget[0] = heaps.memoryHeaps[0].size;
      quasar_memory_limit_report(memory, NULL, &heaps, &budget);
      assert(budget.heapBudget[0] == heaps.memoryHeaps[0].size);
   }
   VkPhysicalDeviceMemoryProperties original = {0};
   original.memoryHeapCount = 1;
   original.memoryHeaps[0] = (VkMemoryHeap){UINT64_C(8) << 30, VK_MEMORY_HEAP_DEVICE_LOCAL_BIT};
   original.memoryTypeCount = 2;
   original.memoryTypes[0] = (VkMemoryType){VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT | VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, 0};
   original.memoryTypes[1] = (VkMemoryType){VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0};
   unsigned cases = 0;
   for (uint32_t heaps = 1; heaps <= VK_MAX_MEMORY_HEAPS; ++heaps)
   for (uint32_t types = 2; types <= VK_MAX_MEMORY_TYPES; ++types) {
      VkPhysicalDeviceMemoryProperties input = original; input.memoryHeapCount = heaps; input.memoryTypeCount = types;
      VkPhysicalDeviceMemoryProperties before = input;
      struct quasar_memory_alias alias = {0};
      bool expected = heaps < VK_MAX_MEMORY_HEAPS && types <= VK_MAX_MEMORY_TYPES - 2;
      assert(quasar_memory_append_alias(&input, 0, &alias) == expected);
      if (!expected) assert(!memcmp(&input, &before, sizeof(input)));
      else {
         assert(alias.heap == heaps && alias.first_type == types);
         assert(alias.source_types[0] == 0 && alias.source_types[1] == 1);
         assert(input.memoryHeaps[0].size == original.memoryHeaps[0].size);
         assert(input.memoryTypes[types].heapIndex == heaps);
         assert(input.memoryTypes[types + 1].propertyFlags == VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
      }
      ++cases;
   }
   for (unsigned count = 1; count <= VK_MAX_MEMORY_TYPES; ++count) {
      VkPhysicalDeviceMemoryProperties input = {0};
      input.memoryHeapCount = 2;
      input.memoryHeaps[0].flags = VK_MEMORY_HEAP_DEVICE_LOCAL_BIT;
      input.memoryTypeCount = count;
      for (unsigned i = 0; i < count; ++i)
         input.memoryTypes[i] = (VkMemoryType){VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, i & 1};
      VkPhysicalDeviceMemoryProperties before = input;
      int created = -2;
      bool ok = quasar_memory_localize(&input, 0, true, &created);
      assert(ok == (count < VK_MAX_MEMORY_TYPES));
      if (!ok) { assert(created == -2); assert(!memcmp(&before, &input, sizeof(input))); }
      else {
         assert(created == (int)count && input.memoryTypeCount == count + 1);
         assert(input.memoryTypes[created].propertyFlags == VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
         for (unsigned i = 0; i < count; ++i) {
            assert(!!(input.memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) == !(i & 1));
            assert(input.memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT);
         }
         created = -2;
         assert(quasar_memory_localize(&input, 0, true, &created));
         assert(created == -1 && input.memoryTypeCount == count + 1);
      }
   }
   {
      VkPhysicalDeviceMemoryProperties input = original;
      int created = -2;
      assert(quasar_memory_localize(&input, 0, true, &created) && created == -1);
      assert(input.memoryTypeCount == original.memoryTypeCount);
      input.memoryHeaps[0].flags = 0;
      VkPhysicalDeviceMemoryProperties before = input;
      assert(quasar_memory_localize(&input, 0, true, &created) && created == -1);
      assert(!memcmp(&input, &before, sizeof(input)));
      assert(!quasar_memory_localize(&input, -1, true, &created));
      assert(!quasar_memory_localize(&input, VK_MAX_MEMORY_HEAPS, true, &created));
   }
   struct quasar_memory_alias alias;
   assert(!quasar_memory_append_alias(&original, -1, &alias));
   assert(!quasar_memory_append_alias(&original, 1, &alias));
   original.memoryTypes[1].propertyFlags |= VK_MEMORY_PROPERTY_HOST_CACHED_BIT;
   VkPhysicalDeviceMemoryProperties before = original;
   assert(!quasar_memory_append_alias(&original, 0, &alias));
   assert(!memcmp(&original, &before, sizeof(original)));
   assert(quasar_memory_alias_budget(UINT64_C(64) << 20) == (UINT64_C(60) << 20));
   assert(quasar_memory_alias_budget(UINT64_MAX) <= UINT64_MAX);
   VkPhysicalDeviceMemoryProperties auxiliary = original;
   auxiliary.memoryHeapCount = 3;
   auxiliary.memoryHeaps[1].size = UINT64_C(64) << 20;
   auxiliary.memoryHeaps[2].size = UINT64_C(32) << 20;
   VkPhysicalDeviceMemoryBudgetPropertiesEXT budget = {0};
   budget.heapBudget[0] = 123; budget.heapUsage[0] = 456;
   assert(quasar_memory_report_auxiliary(&auxiliary, &budget, 1, 2, 8192) == 2);
   assert(budget.heapBudget[0] == 123 && budget.heapUsage[0] == 456);
   assert(budget.heapBudget[1] == (UINT64_C(60) << 20) && budget.heapUsage[1] == 0);
   assert(budget.heapBudget[2] == (UINT64_C(32) << 20) && budget.heapUsage[2] == 8192);
   assert(quasar_memory_report_auxiliary(&auxiliary, &budget, -1, 3, 0) == 0);
   printf("PASS memory_layout capacity_cases=%u missing_source_no_mutation=PASS source_preserved=PASS budget=PASS local_types_capacity=32 local_types_idempotent=PASS unrelated_heap_preserved=PASS\n", cases);
}
