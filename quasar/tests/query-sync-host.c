/* SPDX-License-Identifier: MIT */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdlib.h>
#include "quasar_device_contract.h"
#include "vulkan/vulkan_core.h"

/* Minimal host definitions for the actual RADV query policy below. */
enum ac_barrier_flags {
   AC_BARRIER_SYNC_PS = 1u << 0,
   AC_BARRIER_SYNC_CS = 1u << 1,
   AC_BARRIER_INV_L2 = 1u << 2,
   AC_BARRIER_INV_VMEM = 1u << 3,
   AC_BARRIER_SYNC_AND_INV_CB = 1u << 4,
   AC_BARRIER_SYNC_AND_INV_DB = 1u << 5,
   AC_BARRIER_SYNC_BOTTOM_OF_PIPE = 1u << 6,
};
struct radv_physical_device {
   struct { enum quasar_soc xclipse_model; } info;
};
#define UNREACHABLE(message) abort()
#include "tested_query_sync.inc"

int main(void)
{
   const enum quasar_soc models[] = {QUASAR_SOC_530, QUASAR_SOC_540, QUASAR_SOC_920, QUASAR_SOC_940};
   const VkQueryType types[] = {VK_QUERY_TYPE_OCCLUSION, VK_QUERY_TYPE_PIPELINE_STATISTICS,
                                VK_QUERY_TYPE_TIMESTAMP, VK_QUERY_TYPE_TRANSFORM_FEEDBACK_STREAM_EXT,
                                VK_QUERY_TYPE_PRIMITIVES_GENERATED_EXT, VK_QUERY_TYPE_MESH_PRIMITIVES_GENERATED_EXT};
   const unsigned xclipse_bits = AC_BARRIER_SYNC_PS | AC_BARRIER_SYNC_CS | AC_BARRIER_INV_L2 |
      AC_BARRIER_INV_VMEM | AC_BARRIER_SYNC_AND_INV_CB | AC_BARRIER_SYNC_AND_INV_DB;
   for (unsigned i = 0; i < sizeof(models) / sizeof(models[0]); ++i) {
      struct radv_physical_device pdev = {.info.xclipse_model = models[i]};
      for (unsigned j = 0; j < sizeof(types) / sizeof(types[0]); ++j)
         assert(get_query_flush_bits(&pdev, types[j]) == xclipse_bits);
      assert(get_query_flush_bits(&pdev, VK_QUERY_TYPE_PERFORMANCE_QUERY_KHR) == 0);
   }
   struct radv_physical_device other = {.info.xclipse_model = QUASAR_SOC_OTHER};
   for (unsigned j = 0; j < sizeof(types) / sizeof(types[0]); ++j)
      assert(get_query_flush_bits(&other, types[j]) == AC_BARRIER_SYNC_BOTTOM_OF_PIPE);
   return 0;
}
