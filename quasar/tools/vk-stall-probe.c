/* vk-stall-probe: a controlled, sub-timeout GPU stall used as a positive control for the diag3
 * classification (job executing on one ring vs. CS held back by an unsignaled dependency).
 *
 *   vk-stall-probe <icd.so|system> <shader.spv> [target_ms:200..1800] [zero|compile|capture|capture-compute|grow scratch-growth.spv]
 * With "compile", creates only the compute pipeline and exits before calibration/queue submit.
 * This inspects the compiler path, not GPU execution or scratch correctness.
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
   X(vkGetPhysicalDeviceMemoryProperties) X(vkGetPhysicalDeviceFeatures2) \
   X(vkEnumerateDeviceExtensionProperties) X(vkCreateDevice) X(vkGetDeviceProcAddr)
#define DFUNCS(X)                                                                                       \
   X(vkGetDeviceQueue) X(vkCreateBuffer) X(vkGetBufferMemoryRequirements) X(vkAllocateMemory)            \
   X(vkBindBufferMemory) X(vkMapMemory) X(vkCreateShaderModule) X(vkCreateDescriptorSetLayout)           \
   X(vkCreatePipelineLayout) X(vkCreateComputePipelines) X(vkCreateDescriptorPool)                      \
   X(vkAllocateDescriptorSets) X(vkUpdateDescriptorSets) X(vkCreateCommandPool)                         \
   X(vkAllocateCommandBuffers) X(vkBeginCommandBuffer) X(vkEndCommandBuffer) X(vkCmdBindPipeline)        \
   X(vkCmdBindDescriptorSets) X(vkCmdPushConstants) X(vkCmdDispatch) X(vkQueueSubmit) X(vkCreateFence)   \
   X(vkWaitForFences) X(vkResetFences) X(vkResetCommandBuffer) X(vkCreateSemaphore) X(vkDeviceWaitIdle) \
   X(vkDestroyDevice) X(vkCmdPipelineBarrier)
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

static bool
has_extension(VkPhysicalDevice phys, const char *name)
{
   uint32_t count = 0;
   VKC(vkEnumerateDeviceExtensionProperties(phys, NULL, &count, NULL));
   if (count > 4096)
      return false;
   VkExtensionProperties *extensions = calloc(count ? count : 1, sizeof(*extensions));
   if (!extensions)
      return false;
   VkResult result = vkEnumerateDeviceExtensionProperties(phys, NULL, &count, extensions);
   bool found = false;
   if (result == VK_SUCCESS)
      for (uint32_t i = 0; i < count; i++)
         found |= !strcmp(extensions[i].extensionName, name);
   free(extensions);
   return found;
}

static void
inspect_pipeline(VkPipeline pipeline)
{
   PFN_vkGetPipelineExecutablePropertiesKHR get_properties =
      (PFN_vkGetPipelineExecutablePropertiesKHR)vkGetDeviceProcAddr(dev, "vkGetPipelineExecutablePropertiesKHR");
   PFN_vkGetPipelineExecutableStatisticsKHR get_statistics =
      (PFN_vkGetPipelineExecutableStatisticsKHR)vkGetDeviceProcAddr(dev, "vkGetPipelineExecutableStatisticsKHR");
   PFN_vkGetPipelineExecutableInternalRepresentationsKHR get_ir =
      (PFN_vkGetPipelineExecutableInternalRepresentationsKHR)vkGetDeviceProcAddr(dev, "vkGetPipelineExecutableInternalRepresentationsKHR");
   if (!get_properties || !get_statistics || !get_ir) {
      printf("PIPELINE_INSPECT unsupported=missing_entrypoint\n");
      return;
   }
   VkPipelineInfoKHR info = {.sType = VK_STRUCTURE_TYPE_PIPELINE_INFO_KHR, .pipeline = pipeline};
   uint32_t count = 0;
   VKC(get_properties(dev, &info, &count, NULL));
   if (count > 8) {
      printf("PIPELINE_INSPECT unsupported=executable_count count=%u\n", count);
      return;
   }
   VkPipelineExecutablePropertiesKHR properties[8] = {0};
   for (uint32_t i = 0; i < count; i++)
      properties[i].sType = VK_STRUCTURE_TYPE_PIPELINE_EXECUTABLE_PROPERTIES_KHR;
   VKC(get_properties(dev, &info, &count, properties));
   for (uint32_t i = 0; i < count; i++) {
      printf("EXECUTABLE index=%u name=%s subgroup=%u description=%s\n",
             i, properties[i].name, properties[i].subgroupSize, properties[i].description);
      VkPipelineExecutableInfoKHR executable = {
         .sType = VK_STRUCTURE_TYPE_PIPELINE_EXECUTABLE_INFO_KHR,
         .pipeline = pipeline, .executableIndex = i,
      };
      uint32_t stat_count = 0;
      VKC(get_statistics(dev, &executable, &stat_count, NULL));
      if (stat_count <= 128) {
         VkPipelineExecutableStatisticKHR statistics[128] = {0};
         for (uint32_t j = 0; j < stat_count; j++)
            statistics[j].sType = VK_STRUCTURE_TYPE_PIPELINE_EXECUTABLE_STATISTIC_KHR;
         VKC(get_statistics(dev, &executable, &stat_count, statistics));
         for (uint32_t j = 0; j < stat_count; j++) {
            printf("STAT name=%s format=%u value=", statistics[j].name, statistics[j].format);
            switch (statistics[j].format) {
            case VK_PIPELINE_EXECUTABLE_STATISTIC_FORMAT_BOOL32_KHR:
               printf("%u", statistics[j].value.b32); break;
            case VK_PIPELINE_EXECUTABLE_STATISTIC_FORMAT_INT64_KHR:
               printf("%" PRId64, statistics[j].value.i64); break;
            case VK_PIPELINE_EXECUTABLE_STATISTIC_FORMAT_UINT64_KHR:
               printf("%" PRIu64, statistics[j].value.u64); break;
            case VK_PIPELINE_EXECUTABLE_STATISTIC_FORMAT_FLOAT64_KHR:
               printf("%.9g", statistics[j].value.f64); break;
            default:
               printf("UNKNOWN"); break;
            }
            printf("\n");
         }
      }
      uint32_t ir_count = 0;
      VKC(get_ir(dev, &executable, &ir_count, NULL));
      if (ir_count > 8)
         continue;
      VkPipelineExecutableInternalRepresentationKHR representations[8] = {0};
      for (uint32_t j = 0; j < ir_count; j++)
         representations[j].sType = VK_STRUCTURE_TYPE_PIPELINE_EXECUTABLE_INTERNAL_REPRESENTATION_KHR;
      VKC(get_ir(dev, &executable, &ir_count, representations));
      bool allocated = true;
      for (uint32_t j = 0; j < ir_count; j++) {
         if (representations[j].dataSize > 16 * 1024 * 1024) {
            allocated = false;
            break;
         }
         representations[j].pData = calloc(representations[j].dataSize + 1, 1);
         if (!representations[j].pData) {
            allocated = false;
            break;
         }
      }
      if (allocated) {
         VKC(get_ir(dev, &executable, &ir_count, representations));
         for (uint32_t j = 0; j < ir_count; j++) {
            printf("IR index=%u name=%s text=%u bytes=%zu\n", j, representations[j].name,
                   representations[j].isText, representations[j].dataSize);
            if (representations[j].isText)
               printf("%.*s\n", (int)representations[j].dataSize, (char *)representations[j].pData);
         }
      }
      for (uint32_t j = 0; j < ir_count; j++)
         free(representations[j].pData);
   }
}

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
   if (argc < 3 || argc > 6) {
      printf("usage: vk-stall-probe <icd.so|system> <shader.spv> [target_ms:200..1800] [zero|compile|capture|capture-compute|chains|grow scratch-growth.spv]\n");
      return 2;
   }
   const unsigned target = argc >= 4 ? (unsigned)strtoul(argv[3], NULL, 10) : 1200;
   const bool zero_mode = argc == 5 && !strcmp(argv[4], "zero");
   const bool compile_mode = argc == 5 && !strcmp(argv[4], "compile");
   const bool chains_mode = argc == 5 && !strcmp(argv[4], "chains");
   const bool scratch_mode = argc == 5 && !strcmp(argv[4], "scratch");
   const bool capture_compute_mode = argc == 5 && !strcmp(argv[4], "capture-compute");
   const bool capture_mode = capture_compute_mode || (argc == 5 && !strcmp(argv[4], "capture"));
   const bool grow_mode = argc == 6 && !strcmp(argv[4], "grow");
   if ((argc == 5 && !zero_mode && !compile_mode && !capture_mode && !chains_mode && !scratch_mode) || (argc == 6 && !grow_mode))
      return 2;
   if (target < 200 || target > 1800)
      return 2;
   if (grow_mode) {
      printf("stall_probe=SKIP mode=grow reason=suspended_after_reboot_without_result\n");
      return 3;
   }
   int (*blocked_count)(void) = NULL;
   if (capture_mode) {
      blocked_count = (int (*)(void))dlsym(RTLD_DEFAULT, "quasar_capture_block_cs_count");
      int (*blocked_mask)(void) = (int (*)(void))dlsym(RTLD_DEFAULT, "quasar_capture_block_cs_ip_mask");
      const unsigned required_mask = 1u << (capture_compute_mode ? 1 : 0);
      if (!blocked_count || blocked_count() < 0 || !blocked_mask || !(blocked_mask() & required_mask)) {
         printf("FAIL capture requires SGPU_CAPTURE_BLOCK_CS=1 and capture interposer\n");
         return 2;
      }
   }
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
   VkPhysicalDevicePipelineExecutablePropertiesFeaturesKHR executable_features = {
      .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_EXECUTABLE_PROPERTIES_FEATURES_KHR,
   };
   const char *executable_extension = VK_KHR_PIPELINE_EXECUTABLE_PROPERTIES_EXTENSION_NAME;
   if (compile_mode && has_extension(phys, executable_extension)) {
      VkPhysicalDeviceFeatures2 features = {
         .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &executable_features,
      };
      vkGetPhysicalDeviceFeatures2(phys, &features);
      if (executable_features.pipelineExecutableInfo) {
         dci.pNext = &executable_features;
         dci.enabledExtensionCount = 1;
         dci.ppEnabledExtensionNames = &executable_extension;
      }
   }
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
   if (compile_mode && executable_features.pipelineExecutableInfo)
      cpi.flags = VK_PIPELINE_CREATE_CAPTURE_STATISTICS_BIT_KHR |
                  VK_PIPELINE_CREATE_CAPTURE_INTERNAL_REPRESENTATIONS_BIT_KHR;
   VKC(vkCreateComputePipelines(dev, VK_NULL_HANDLE, 1, &cpi, NULL, &compute_pipeline));
   if (compile_mode) {
      if (executable_features.pipelineExecutableInfo)
         inspect_pipeline(compute_pipeline);
      vkDestroyDevice(dev, NULL);
      printf("compiler_probe=PASS mode=compile gpu_submitted=0 execution_test=0\n");
      return 0;
   }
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

   if (scratch_mode) {
      const uint32_t selected_steps = 9;
      record(cbs[0], selected_steps);
      VkSubmitInfo si = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
                         .commandBufferCount = 1, .pCommandBuffers = &cbs[0]};
      VKC(vkQueueSubmit(qgfx, 1, &si, fence[0]));
      VKC(vkWaitForFences(dev, 1, &fence[0], VK_TRUE, 5000000000ull));
      unsigned wrong = 0;
      for (uint32_t k = 0; k < WAVE; k++) {
         const uint32_t index = (selected_steps ^ k) & 511u;
         const uint32_t a = index * 1664525u + 1013904223u + k;
         const uint32_t b = ((index + 257u) & 511u) * 1664525u + 1013904223u + k;
         const uint32_t want = a ^ (b * 2654435761u);
         if (map[k] != want) {
            if (wrong < 8)
               printf("SCRATCH index=%u got=%08x expected=%08x\n", k, map[k], want);
            wrong++;
         }
      }
      VKC(vkDeviceWaitIdle(dev));
      vkDestroyDevice(dev, NULL);
      printf("scratch_probe=%s wrong=%u words=64 dispatches=1 scratch_growth=0 calibration=0\n", wrong ? "FAIL" : "PASS", wrong);
      return wrong ? 1 : 0;
   }

   if (chains_mode) {
      const uint32_t counts[] = {1, 2, 8, 32, 121, 257};
      VkCommandBuffer chained[257];
      VkCommandBufferAllocateInfo cai = {
         .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
         .commandPool = pools[0], .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
         .commandBufferCount = 257,
      };
      VKC(vkAllocateCommandBuffers(dev, &cai, chained));
      unsigned wrong = 0;
      for (unsigned round = 0; round < sizeof(counts) / sizeof(counts[0]); round++) {
         const uint32_t count = counts[round];
         for (uint32_t j = 0; j < count; j++) {
            VKC(vkResetCommandBuffer(chained[j], 0));
            VkCommandBufferBeginInfo bi = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
            VKC(vkBeginCommandBuffer(chained[j], &bi));
            VkMemoryBarrier dependency = {
               .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
               .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT,
               .dstAccessMask = VK_ACCESS_SHADER_WRITE_BIT | VK_ACCESS_HOST_READ_BIT,
            };
            vkCmdPipelineBarrier(chained[j], VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                                 VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_HOST_BIT,
                                 0, 1, &dependency, 0, NULL, 0, NULL);
            vkCmdBindPipeline(chained[j], VK_PIPELINE_BIND_POINT_COMPUTE, compute_pipeline);
            vkCmdBindDescriptorSets(chained[j], VK_PIPELINE_BIND_POINT_COMPUTE, layout, 0, 1, &set, 0, NULL);
            uint32_t steps = j + 1;
            vkCmdPushConstants(chained[j], layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, 4, &steps);
            vkCmdDispatch(chained[j], 1, 1, 1);
            if (j + 1 == count)
               vkCmdPipelineBarrier(chained[j], VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                                    VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &dependency, 0, NULL, 0, NULL);
            VKC(vkEndCommandBuffer(chained[j]));
         }
         VkSubmitInfo si = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
                            .commandBufferCount = count, .pCommandBuffers = chained};
         const double t0 = now_ms();
         VKC(vkQueueSubmit(qgfx, 1, &si, fence[0]));
         VKC(vkWaitForFences(dev, 1, &fence[0], VK_TRUE, 5000000000ull));
         unsigned round_wrong = 0;
         for (uint32_t k = 0; k < WAVE; k++)
            round_wrong += map[k] != expected(k, count);
         wrong += round_wrong;
         printf("CHAIN count=%u ms=%.3f wrong=%u\n", count, now_ms() - t0, round_wrong);
         VKC(vkResetFences(dev, 1, &fence[0]));
      }
      VKC(vkDeviceWaitIdle(dev));
      vkDestroyDevice(dev, NULL);
      printf("chain_probe=%s cases=6 wrong=%u scratch_growth=0 calibration=0\n", wrong ? "FAIL" : "PASS", wrong);
      return wrong ? 1 : 0;
   }

   if (capture_mode) {
      VkCommandBuffer capture_cb = cbs[capture_compute_mode ? 1 : 0];
      record(capture_cb, 1);
      VkSubmitInfo capture_submit = {
         .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1,
         .pCommandBuffers = &capture_cb,
      };
      const int before = blocked_count();
      VkResult captured = vkQueueSubmit(capture_compute_mode ? qcomp : qgfx, 1, &capture_submit, fence[0]);
      const int blocked = blocked_count() - before;
      vkDestroyDevice(dev, NULL);
      const bool refused = captured != VK_SUCCESS && blocked > 0;
      printf("dry_capture=%s result=%d blocked_submits=%d target_execution_test=0\n",
             refused ? "CAPTURED" : "FAIL", captured, blocked);
      return refused ? 0 : 1;
   }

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
   if (grow_mode) {
      FILE *growth_file = fopen(argv[5], "rb");
      if (!growth_file) {
         printf("FAIL open growth shader\n");
         return 1;
      }
      uint32_t growth_code[16384];
      size_t growth_words = fread(growth_code, 4, sizeof(growth_code) / 4, growth_file);
      fclose(growth_file);
      VkShaderModuleCreateInfo growth_smi = {
         .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
         .codeSize = growth_words * 4, .pCode = growth_code,
      };
      VkShaderModule growth_sm;
      VKC(vkCreateShaderModule(dev, &growth_smi, NULL, &growth_sm));
      VkComputePipelineCreateInfo growth_cpi = cpi;
      growth_cpi.stage.module = growth_sm;
      VkPipeline growth_pipeline;
      VKC(vkCreateComputePipelines(dev, VK_NULL_HANDLE, 1, &growth_cpi, NULL, &growth_pipeline));
      VkCommandBuffer growth_cb;
      VkCommandBufferAllocateInfo growth_cai = {
         .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
         .commandPool = pools[0], .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
         .commandBufferCount = 1,
      };
      VKC(vkAllocateCommandBuffers(dev, &growth_cai, &growth_cb));
      const uint32_t growth_seed = 173;
      record(cbs[0], (uint32_t)long_iters);
      VkPipeline saved_pipeline = compute_pipeline;
      compute_pipeline = growth_pipeline;
      record(growth_cb, growth_seed);
      compute_pipeline = saved_pipeline;
      VkSubmitInfo long_si = {
         .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1,
         .pCommandBuffers = &cbs[0], .signalSemaphoreCount = 1, .pSignalSemaphores = &sem,
      };
      const VkPipelineStageFlags growth_stage = VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
      VkSubmitInfo growth_si = {
         .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .waitSemaphoreCount = 1,
         .pWaitSemaphores = &sem, .pWaitDstStageMask = &growth_stage,
         .commandBufferCount = 1, .pCommandBuffers = &growth_cb,
      };
      const double growth_start = now_ms();
      VKC(vkQueueSubmit(qgfx, 1, &long_si, VK_NULL_HANDLE));
      const double growth_submit_start = now_ms();
      VKC(vkQueueSubmit(qgfx, 1, &growth_si, fence[0]));
      const double growth_submit_end = now_ms();
      VkResult growth_wait = vkWaitForFences(dev, 1, &fence[0], VK_TRUE, 10000000000ull);
      unsigned growth_wrong = 0;
      if (growth_wait == VK_SUCCESS) {
         for (uint32_t index = 0; index < WAVE; index++) {
            uint32_t selected = (growth_seed ^ index) & 511u;
            uint32_t a = selected * 1664525u + 1013904223u + index;
            uint32_t b = ((selected + 257u) & 511u) * 1664525u + 1013904223u + index;
            growth_wrong += map[index] != (a ^ (b * 2654435761u));
         }
      }
      printf("GROW submit_call_ms=%.2f all_done_ms=%.2f wait=%d wrong=%u\n",
             growth_submit_end - growth_submit_start, now_ms() - growth_start,
             growth_wait, growth_wrong);
      if (growth_wait == VK_SUCCESS) {
         VKC(vkDeviceWaitIdle(dev));
         vkDestroyDevice(dev, NULL);
      }
      const bool growth_ok = growth_wait == VK_SUCCESS && !growth_wrong;
      printf("stall_probe=%s mode=grow target_ms=%u\n", growth_ok ? "PASS" : "FAIL", target);
      return growth_ok ? 0 : 1;
   }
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
