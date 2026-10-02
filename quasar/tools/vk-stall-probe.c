/* vk-stall-probe: a controlled, sub-timeout GPU stall used as a positive control for the diag3
 * classification (job executing on one ring vs. CS held back by an unsignaled dependency).
 *
 *   vk-stall-probe <icd.so|system> <stall.comp.spv> [target_ms:200..1800] [zero]
 *
 * 1. Calibrates a single-wave compute loop on the compute queue (each step waits on a fence).
 * 2. Submits the long dispatch on the compute queue, signalling binary semaphore S, then a trivial
 *    dispatch on the graphics queue that waits on S. The graphics CS therefore sits behind an
 *    unsignaled-but-materialized dependency while the compute ring is busy.
 * 3. Waits on both fences (10 s cap), checks every result word against the CPU.
 * With "zero", step 2 is instead: the long dispatch on the graphics queue signalling S, then a
 * vkQueueSubmit with no command buffers that waits on S and signals T (the shape of a DXVK/WSI
 * present), timing the submit call itself. A winsys that waits for the queue to signal before
 * merging sync files blocks in that call for the rest of the dispatch; one that only waits for the
 * fence to exist returns at once.
 * The stall stays well below the 5 s gfx job timeout of the sgpu kernel source; no GPU reset is
 * intended. Exit 0 = PASS, 1 = FAIL, 2 = usage, 3 = SKIP (no second queue). */
#include <dlfcn.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>

#define VKC(x)                                                                 \
   do {                                                                        \
      VkResult r_ = (x);                                                       \
      if (r_ != VK_SUCCESS) {                                                  \
         printf("FAIL %s = %d (line %d)\n", #x, r_, __LINE__);                 \
         exit(1);                                                              \
      }                                                                        \
   } while (0)

#define FUNCS(X)                                                                                         \
   X(vkEnumeratePhysicalDevices) X(vkGetPhysicalDeviceProperties) X(vkGetPhysicalDeviceQueueFamilyProperties) \
   X(vkGetPhysicalDeviceMemoryProperties) X(vkCreateDevice) X(vkGetDeviceProcAddr)
#define DFUNCS(X)                                                                                       \
   X(vkGetDeviceQueue) X(vkCreateBuffer) X(vkGetBufferMemoryRequirements) X(vkAllocateMemory)            \
   X(vkBindBufferMemory) X(vkMapMemory) X(vkCreateShaderModule) X(vkCreateDescriptorSetLayout)           \
   X(vkCreatePipelineLayout) X(vkCreateComputePipelines) X(vkCreateDescriptorPool)                      \
   X(vkAllocateDescriptorSets) X(vkUpdateDescriptorSets) X(vkCreateCommandPool)                         \
   X(vkAllocateCommandBuffers) X(vkBeginCommandBuffer) X(vkEndCommandBuffer) X(vkCmdBindPipeline)        \
   X(vkCmdBindDescriptorSets) X(vkCmdPushConstants) X(vkCmdDispatch) X(vkQueueSubmit) X(vkCreateFence)   \
   X(vkWaitForFences) X(vkResetFences) X(vkResetCommandBuffer) X(vkCreateSemaphore) X(vkDeviceWaitIdle) \
   X(vkDestroyDevice)
#define DECL(n) static PFN_##n n;
FUNCS(DECL)
DFUNCS(DECL)

enum { WAVE = 64 };

static double
now_ms(void)
{
   struct timespec t;
   clock_gettime(CLOCK_MONOTONIC, &t);
   return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

static uint32_t
expected(uint32_t index, uint32_t iters)
{
   uint32_t x = index * 2654435761u + 1u;
   for (uint32_t i = 0; i < iters; i++)
      x = x * 1664525u + 1013904223u;
   return x;
}

static VkDevice dev;
static VkPipeline compute_pipeline;
static VkPipelineLayout layout;
static VkDescriptorSet set;

static void
record(VkCommandBuffer cb, uint32_t iters)
{
   VkCommandBufferBeginInfo bi = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
                                  .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
   VKC(vkResetCommandBuffer(cb, 0));
   VKC(vkBeginCommandBuffer(cb, &bi));
   vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, compute_pipeline);
   vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, layout, 0, 1, &set, 0, NULL);
   vkCmdPushConstants(cb, layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, 4, &iters);
   vkCmdDispatch(cb, 1, 1, 1);
   VKC(vkEndCommandBuffer(cb));
}

int
main(int argc, char **argv)
{
   setvbuf(stdout, NULL, _IONBF, 0);
   if (argc < 3 || argc > 5) {
      printf("usage: vk-stall-probe <icd.so|system> <stall.comp.spv> [target_ms:200..1800] [zero]\n");
      return 2;
   }
   const unsigned target = argc >= 4 ? (unsigned)strtoul(argv[3], NULL, 10) : 1200;
   const bool zero_mode = argc == 5 && !strcmp(argv[4], "zero");
   if (target < 200 || target > 1800)
      return 2;
   const bool system = !strcmp(argv[1], "system");
   void *lib = dlopen(system ? "libvulkan.so" : argv[1], RTLD_NOW | RTLD_LOCAL);
   if (!lib) {
      printf("FAIL dlopen %s\n", dlerror());
      return 1;
   }
   PFN_vkGetInstanceProcAddr gipa =
      (PFN_vkGetInstanceProcAddr)dlsym(lib, system ? "vkGetInstanceProcAddr" : "vk_icdGetInstanceProcAddr");
   PFN_vkCreateInstance create_instance = (PFN_vkCreateInstance)gipa(NULL, "vkCreateInstance");
   VkApplicationInfo app = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .pApplicationName = "quasar-stall",
                            .apiVersion = VK_API_VERSION_1_1};
   VkInstanceCreateInfo ici = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app};
   VkInstance inst;
   VKC(create_instance(&ici, NULL, &inst));
#define LOADI(n) n = (PFN_##n)gipa(inst, #n);
   FUNCS(LOADI)
   VkPhysicalDevice phys;
   uint32_t n = 1;
   VkResult er = vkEnumeratePhysicalDevices(inst, &n, &phys);
   if ((er != VK_SUCCESS && er != VK_INCOMPLETE) || !n) {
      printf("FAIL no physical device\n");
      return 1;
   }
   VkPhysicalDeviceProperties props;
   vkGetPhysicalDeviceProperties(phys, &props);
   VkQueueFamilyProperties qf[8];
   uint32_t nq = 8;
   vkGetPhysicalDeviceQueueFamilyProperties(phys, &nq, qf);
   uint32_t gfx = ~0u, comp = ~0u;
   for (uint32_t i = 0; i < nq; i++) {
      if ((qf[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) && gfx == ~0u)
         gfx = i;
      else if ((qf[i].queueFlags & VK_QUEUE_COMPUTE_BIT) && comp == ~0u)
         comp = i;
   }
   printf("device=\"%s\" gfx_family=%u compute_family=%u families=%u\n", props.deviceName, gfx, comp, nq);
   if (gfx == ~0u || comp == ~0u) {
      printf("stall_probe=SKIP reason=no_separate_compute_family\n");
      return 3;
   }
   const float prio = 1.0f;
   VkDeviceQueueCreateInfo qi[2] = {
      {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueFamilyIndex = gfx, .queueCount = 1, .pQueuePriorities = &prio},
      {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueFamilyIndex = comp, .queueCount = 1, .pQueuePriorities = &prio},
   };
   VkDeviceCreateInfo dci = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .queueCreateInfoCount = 2, .pQueueCreateInfos = qi};
   VKC(vkCreateDevice(phys, &dci, NULL, &dev));
#define LOADD(n) n = (PFN_##n)vkGetDeviceProcAddr(dev, #n);
   DFUNCS(LOADD)
   VkQueue qgfx, qcomp;
   vkGetDeviceQueue(dev, gfx, 0, &qgfx);
   vkGetDeviceQueue(dev, comp, 0, &qcomp);

   /* Host-visible result buffer: WAVE words + guards. */
   VkPhysicalDeviceMemoryProperties mp;
   vkGetPhysicalDeviceMemoryProperties(phys, &mp);
   VkBufferCreateInfo bci = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = WAVE * 4,
                             .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, .sharingMode = VK_SHARING_MODE_CONCURRENT,
                             .queueFamilyIndexCount = 2, .pQueueFamilyIndices = (uint32_t[]){gfx, comp}};
   VkBuffer buf;
   VKC(vkCreateBuffer(dev, &bci, NULL, &buf));
   VkMemoryRequirements req;
   vkGetBufferMemoryRequirements(dev, buf, &req);
   uint32_t type = ~0u;
   for (uint32_t i = 0; i < mp.memoryTypeCount && type == ~0u; i++) {
      const VkMemoryPropertyFlags want = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
      if ((req.memoryTypeBits & (1u << i)) && (mp.memoryTypes[i].propertyFlags & want) == want)
         type = i;
   }
   VkMemoryAllocateInfo mai = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = req.size,
                               .memoryTypeIndex = type};
   VkDeviceMemory mem;
   VKC(vkAllocateMemory(dev, &mai, NULL, &mem));
   VKC(vkBindBufferMemory(dev, buf, mem, 0));
   uint32_t *map;
   VKC(vkMapMemory(dev, mem, 0, VK_WHOLE_SIZE, 0, (void **)&map));

   FILE *f = fopen(argv[2], "rb");
   if (!f) {
      printf("FAIL open %s\n", argv[2]);
      return 1;
   }
   static uint32_t code[16384];
   size_t words = fread(code, 4, sizeof(code) / 4, f);
   fclose(f);
   VkShaderModuleCreateInfo smi = {.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = words * 4, .pCode = code};
   VkShaderModule sm;
   VKC(vkCreateShaderModule(dev, &smi, NULL, &sm));
   VkDescriptorSetLayoutBinding b = {0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, NULL};
   VkDescriptorSetLayoutCreateInfo dli = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = 1, .pBindings = &b};
   VkDescriptorSetLayout dsl;
   VKC(vkCreateDescriptorSetLayout(dev, &dli, NULL, &dsl));
   VkPushConstantRange pcr = {VK_SHADER_STAGE_COMPUTE_BIT, 0, 4};
   VkPipelineLayoutCreateInfo pli = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1,
                                     .pSetLayouts = &dsl, .pushConstantRangeCount = 1, .pPushConstantRanges = &pcr};
   VKC(vkCreatePipelineLayout(dev, &pli, NULL, &layout));
   VkComputePipelineCreateInfo cpi = {.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
                                      .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                                                .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = sm, .pName = "main"},
                                      .layout = layout};
   VKC(vkCreateComputePipelines(dev, VK_NULL_HANDLE, 1, &cpi, NULL, &compute_pipeline));
   VkDescriptorPoolSize ps = {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1};
   VkDescriptorPoolCreateInfo dpi = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .maxSets = 1,
                                     .poolSizeCount = 1, .pPoolSizes = &ps};
   VkDescriptorPool dp;
   VKC(vkCreateDescriptorPool(dev, &dpi, NULL, &dp));
   VkDescriptorSetAllocateInfo dai = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = dp,
                                      .descriptorSetCount = 1, .pSetLayouts = &dsl};
   VKC(vkAllocateDescriptorSets(dev, &dai, &set));
   VkDescriptorBufferInfo dbi = {buf, 0, VK_WHOLE_SIZE};
   VkWriteDescriptorSet w = {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = set, .descriptorCount = 1,
                             .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pBufferInfo = &dbi};
   vkUpdateDescriptorSets(dev, 1, &w, 0, NULL);

   VkCommandPool pools[2];
   VkCommandBuffer cbs[2];
   for (int i = 0; i < 2; i++) {
      VkCommandPoolCreateInfo pci = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
                                     .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
                                     .queueFamilyIndex = i ? comp : gfx};
      VKC(vkCreateCommandPool(dev, &pci, NULL, &pools[i]));
      VkCommandBufferAllocateInfo cai = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = pools[i],
                                         .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1};
      VKC(vkAllocateCommandBuffers(dev, &cai, &cbs[i]));
   }
   VkFenceCreateInfo fci = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
   VkFence fence[2];
   VKC(vkCreateFence(dev, &fci, NULL, &fence[0]));
   VKC(vkCreateFence(dev, &fci, NULL, &fence[1]));

   /* Calibration on the compute queue, one step at a time, never above ~target/2 per step. */
   uint32_t iters = 1u << 14;
   double ms = 0;
   for (;;) {
      record(cbs[1], iters);
      VkSubmitInfo si = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cbs[1]};
      const double t0 = now_ms();
      VKC(vkQueueSubmit(qcomp, 1, &si, fence[1]));
      VKC(vkWaitForFences(dev, 1, &fence[1], VK_TRUE, 5000000000ull));
      ms = now_ms() - t0;
      VKC(vkResetFences(dev, 1, &fence[1]));
      printf("CALIBRATE iters=%u ms=%.2f\n", iters, ms);
      if (ms >= target / 8.0 || iters >= (1u << 30))
         break;
      iters *= 2;
   }
   double scale = target / (ms > 0.1 ? ms : 0.1);
   if (scale > 8.0)
      scale = 8.0;
   uint64_t long_iters = (uint64_t)(iters * scale);
   if (long_iters > 0xffffffffu)
      long_iters = 0xffffffffu;

   VkSemaphoreCreateInfo sci = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
   VkSemaphore sem;
   VKC(vkCreateSemaphore(dev, &sci, NULL, &sem));
   if (zero_mode) {
      VkSemaphore sem2;
      VKC(vkCreateSemaphore(dev, &sci, NULL, &sem2));
      record(cbs[0], (uint32_t)long_iters);
      VkSubmitInfo s_long_gfx = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1,
                                 .pCommandBuffers = &cbs[0], .signalSemaphoreCount = 1, .pSignalSemaphores = &sem};
      const VkPipelineStageFlags all = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
      VkSubmitInfo s_zero = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .waitSemaphoreCount = 1, .pWaitSemaphores = &sem,
                             .pWaitDstStageMask = &all, .signalSemaphoreCount = 1, .pSignalSemaphores = &sem2};
      const double z0 = now_ms();
      VKC(vkQueueSubmit(qgfx, 1, &s_long_gfx, VK_NULL_HANDLE));
      const double z1 = now_ms();
      VKC(vkQueueSubmit(qgfx, 1, &s_zero, fence[0]));
      const double z2 = now_ms();
      VkResult rz = vkWaitForFences(dev, 1, &fence[0], VK_TRUE, 10000000000ull);
      const double z3 = now_ms();
      printf("ZERO long_iters=%" PRIu64 " long_submit_ms=%.2f zero_submit_call_ms=%.2f all_done_ms=%.2f wait=%d\n",
             long_iters, z1 - z0, z2 - z1, z3 - z0, rz);
      vkDeviceWaitIdle(dev);
      vkDestroyDevice(dev, NULL);
      const bool ok = rz == VK_SUCCESS;
      printf("stall_probe=%s mode=zero target_ms=%u\n", ok ? "PASS" : "FAIL", target);
      return ok ? 0 : 1;
   }
   memset(map, 0, WAVE * 4);
   record(cbs[1], (uint32_t)long_iters);
   record(cbs[0], 1);
   VkSubmitInfo s_long = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &cbs[1],
                          .signalSemaphoreCount = 1, .pSignalSemaphores = &sem};
   const VkPipelineStageFlags stage = VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
   VkSubmitInfo s_wait = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .waitSemaphoreCount = 1, .pWaitSemaphores = &sem,
                          .pWaitDstStageMask = &stage, .commandBufferCount = 1, .pCommandBuffers = &cbs[0]};
   const double t0 = now_ms();
   VKC(vkQueueSubmit(qcomp, 1, &s_long, fence[1]));
   VKC(vkQueueSubmit(qgfx, 1, &s_wait, fence[0]));
   const double t_submitted = now_ms() - t0;
   VkResult r1 = vkWaitForFences(dev, 1, &fence[1], VK_TRUE, 10000000000ull);
   const double t_long = now_ms() - t0;
   VkResult r0 = vkWaitForFences(dev, 1, &fence[0], VK_TRUE, 10000000000ull);
   const double t_gfx = now_ms() - t0;
   unsigned wrong = 0;
   for (uint32_t i = 0; i < WAVE; i++)
      wrong += map[i] != expected(i, 1); /* the gfx dispatch (iters=1) ran last and overwrote all words */
   printf("STALL long_iters=%" PRIu64 " submit_ms=%.2f compute_done_ms=%.2f gfx_done_ms=%.2f compute_wait=%d gfx_wait=%d wrong=%u\n",
          long_iters, t_submitted, t_long, t_gfx, r1, r0, wrong);
   vkDeviceWaitIdle(dev);
   vkDestroyDevice(dev, NULL);
   const bool pass = r0 == VK_SUCCESS && r1 == VK_SUCCESS && !wrong && t_gfx >= t_long;
   printf("stall_probe=%s target_ms=%u\n", pass ? "PASS" : "FAIL", target);
   return pass ? 0 : 1;
}
