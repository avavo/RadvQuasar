/* Copyright 2026 Quasar. SPDX-License-Identifier: MIT
 * Real occlusion counts, availability, and copies in the drawing command buffer.
 * Finite submissions; inspect host availability before enabling GPU WAIT copies.
 */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#define QUASAR_IMAGE_MEMORY_NO_MAIN
#include "vk-image-memory-probe.c"
#pragma clang diagnostic pop
#include <inttypes.h>

static PFN_vkCreateQueryPool create_pool;
static PFN_vkDestroyQueryPool destroy_pool;
static PFN_vkCmdResetQueryPool reset_pool;
static PFN_vkCmdBeginQuery begin_query;
static PFN_vkCmdEndQuery end_query;
static PFN_vkCmdCopyQueryPoolResults copy_queries;
static PFN_vkGetQueryPoolResults get_queries;

int main(int argc, char **argv)
{
   if (argc != 4) return 2;
   setvbuf(stdout, NULL, _IONBF, 0);
   spv_dir = argv[2];
   const bool copy = strcmp(argv[3], "host") != 0;
   const bool wait = !strcmp(argv[3], "copy-wait");
   feats.occlusionQueryPrecise = VK_TRUE;
   init_vulkan(argv[1]);
#define LOAD_EXTRA(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n); if (!n) return 1;
   EXTRA_FUNCS(LOAD_EXTRA)
#undef LOAD_EXTRA
#define LOAD(v, n) v = (PFN_##n)vkGetDeviceProcAddr(dev, #n); if (!v) return 1;
   LOAD(create_pool, vkCreateQueryPool); LOAD(destroy_pool, vkDestroyQueryPool);
   LOAD(reset_pool, vkCmdResetQueryPool); LOAD(begin_query, vkCmdBeginQuery);
   LOAD(end_query, vkCmdEndQuery); LOAD(copy_queries, vkCmdCopyQueryPoolResults);
   LOAD(get_queries, vkGetQueryPoolResults);
#undef LOAD
   VkQueryPoolCreateInfo qi = {.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
      .queryType = VK_QUERY_TYPE_OCCLUSION, .queryCount = 1};
   VkQueryPool pool; VKC(create_pool(dev, &qi, NULL, &pool));
   Img color = img_new(VK_FORMAT_R8G8B8A8_UNORM, 64, 64, 1, 1, VK_SAMPLE_COUNT_1_BIT, U_RT);
   RpDesc rd = {.ncolor = 1, .color = {VK_FORMAT_R8G8B8A8_UNORM}};
   VkRenderPass rp = rp_new(&rd);
   VkFramebuffer fb = fb_new(rp, 1, &color.view, 64, 64);
   PipeDesc pd = pipe_defaults(rp, "fstri.vert", "perf-solid.frag", 1);
   VkPipeline pipeline = pipe_new(&pd);
   Buf result = buf_new(528, 0);
   unsigned wrong_host = 0, wrong_copy = 0, guards = 0;
   for (unsigned round = 0; round < 40; ++round) {
      const unsigned pattern = (round + (getenv("QUASAR_OCCLUSION_DRAW_FIRST") ? 1 : 0)) % 4;
      const unsigned width = pattern == 0 ? 0 : pattern == 1 ? 16 : pattern == 2 ? 32 : 64;
      const uint64_t expected = width * 64;
      memset(result.map, 0xa5, (size_t)result.size);
      VkCommandBuffer cb = cb_begin();
      reset_pool(cb, pool, 0, 1);
      VkClearValue clear = {.color = {{0, 0, 0, 1}}};
      rp_begin(cb, rp, fb, 64, 64, 1, &clear);
      rect(cb, 0, 0, 64, 64);
      VkRect2D scissor = {{0, 0}, {width ? width : 64, 64}};
      vkCmdSetScissor(cb, 0, 1, &scissor);
      vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
      push_color(cb, 0, 1, 0, 1, 0.5f);
      begin_query(cb, pool, 0, VK_QUERY_CONTROL_PRECISE_BIT);
      if (width) vkCmdDraw(cb, 3, 1, 0, 0);
      end_query(cb, pool, 0);
      vkCmdEndRenderPass(cb);
      if (copy) {
         copy_queries(cb, pool, 0, 1, result.buf, 256, 16,
            VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WITH_AVAILABILITY_BIT |
            (wait ? VK_QUERY_RESULT_WAIT_BIT : 0));
         mem_barrier(cb);
      }
      finish(cb);
      uint64_t host[2] = {UINT64_MAX, UINT64_MAX};
      VkResult hr = get_queries(dev, pool, 0, 1, sizeof(host), host, 16,
         VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WITH_AVAILABILITY_BIT);
      uint64_t copied[2]; memcpy(copied, result.map + 256, sizeof(copied));
      wrong_host += hr != VK_SUCCESS || host[0] != expected || host[1] == 0;
      if (copy) wrong_copy += copied[0] != expected || copied[1] == 0;
      for (unsigned i = 0; i < 256; ++i)
         guards += result.map[i] != 0xa5 || result.map[272 + i] != 0xa5;
      printf("occlusion_round=%u expected=%" PRIu64 " host_result=%d host=%" PRIu64
         " availability=%" PRIu64 " copied=%" PRIu64 " copy_availability=%" PRIu64 "\n",
         round, expected, hr, host[0], host[1], copied[0], copied[1]);
      if (wrong_host || (wait && wrong_copy) || guards) break;
   }
   printf("occlusion_probe=%s mode=%s wrong_host=%u wrong_copy=%u guards=%u\n",
      wrong_host || wrong_copy || guards ? "FAIL" : "PASS", argv[3], wrong_host, wrong_copy, guards);
   drop_buffer(&result); vkDestroyPipeline(dev, pipeline, NULL);
   vkDestroyFramebuffer(dev, fb, NULL); vkDestroyRenderPass(dev, rp, NULL);
   drop_image(&color); destroy_pool(dev, pool, NULL); vkDestroyDevice(dev, NULL);
   return wrong_host || wrong_copy || guards ? 1 : 0;
}
