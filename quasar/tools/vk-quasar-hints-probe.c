/* Copyright 2026 Quasar. SPDX-License-Identifier: MIT */
/* Private ABI probe: discovery, feature gating, API lifecycle; optional GPU fill oracle. */
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif
#include <time.h>
#ifndef _WIN32
#include <unistd.h>
#endif
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define REQUIRE(x) do { if (!(x)) { fprintf(stderr,"FAIL line=%d check=%s\n",__LINE__,#x); return 1; } } while(0)
#define CALL(x) do { VkResult result_ = (x); if (result_ != VK_SUCCESS) { fprintf(stderr,"FAIL line=%d result=%d call=%s\n",__LINE__,result_,#x); return 1; } } while(0)
#define IP(n) PFN_##n n = (PFN_##n)gipa(instance,#n); REQUIRE(n)
#define DP(n) PFN_##n n = (PFN_##n)gdpa(device,#n); REQUIRE(n)
#ifdef _WIN32
static VkDevice clock_device;
static PFN_vkGetCalibratedTimestampsEXT calibrated_clock;
static uint64_t monotonic_ns(void)
{
   VkCalibratedTimestampInfoEXT info={.sType=VK_STRUCTURE_TYPE_CALIBRATED_TIMESTAMP_INFO_EXT,.timeDomain=VK_TIME_DOMAIN_CLOCK_MONOTONIC_KHR};
   uint64_t now=0, deviation=0;
   if(!calibrated_clock || calibrated_clock(clock_device,1,&info,&now,&deviation)!=VK_SUCCESS) abort();
   return now;
}
#define RTLD_NOW 0
#define RTLD_LOCAL 0
#define dlopen(path,flags) ((void *)LoadLibraryA(path))
#define dlsym(module,name) ((void *)GetProcAddress((HMODULE)(module),name))
#define dlclose(module) FreeLibrary((HMODULE)(module))
#define usleep(us) Sleep(((us)+999)/1000)
/* The Android runner sets Unix-side env before Wine starts. */
#define setenv(name,value,overwrite) ((void)0)
#else
static uint64_t monotonic_ns(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC,&ts); return (uint64_t)ts.tv_sec*1000000000+ts.tv_nsec; }
#endif

int main(int argc, char **argv)
{
   setvbuf(stdout,NULL,_IONBF,0);
   REQUIRE(argc == 3);
   bool absent = !strcmp(argv[2],"absent");
   bool enumerate_only = !strcmp(argv[2],"enum");
   bool gpu = !strcmp(argv[2],"gpu");
   REQUIRE(absent || gpu || enumerate_only || !strcmp(argv[2],"api"));
   setenv("RADV_QUASAR_EXPERIMENTAL_EXTENSIONS", absent ? "0" : "1", 1);
   setenv("RADV_XCLIPSE_ADPF","0",1); /* Only explicit sessions in this probe. */
   bool loader = !strncmp(argv[1], "loader:", 7);
   void *lib = dlopen(loader ? argv[1] + 7 : argv[1],RTLD_NOW|RTLD_LOCAL); REQUIRE(lib);
   PFN_vkGetInstanceProcAddr gipa = (PFN_vkGetInstanceProcAddr)dlsym(lib,loader ? "vkGetInstanceProcAddr" : "vk_icdGetInstanceProcAddr"); REQUIRE(gipa);
   VkInstance instance = VK_NULL_HANDLE;
   IP(vkCreateInstance);
   VkApplicationInfo app = {.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO,.pApplicationName="quasar-private-hints-probe",.apiVersion=VK_API_VERSION_1_3};
   VkInstanceCreateInfo ici = {.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,.pApplicationInfo=&app};
   CALL(vkCreateInstance(&ici,NULL,&instance));
   IP(vkEnumeratePhysicalDevices); IP(vkEnumerateDeviceExtensionProperties); IP(vkGetPhysicalDeviceFeatures2);
   IP(vkGetPhysicalDeviceProperties2); IP(vkGetPhysicalDeviceQueueFamilyProperties); IP(vkCreateDevice); IP(vkGetDeviceProcAddr); IP(vkDestroyInstance);
   uint32_t count=1; VkPhysicalDevice physical=VK_NULL_HANDLE;
   CALL(vkEnumeratePhysicalDevices(instance,&count,&physical)); REQUIRE(count==1);
   const char *names[] = {VK_QUASAR_PERFORMANCE_HINTS_EXTENSION_NAME,VK_QUASAR_EXECUTION_HINTS_EXTENSION_NAME,VK_QUASAR_FRAME_CONTROL_EXTENSION_NAME,VK_QUASAR_PERFORMANCE_TELEMETRY_EXTENSION_NAME
#ifdef _WIN32
      ,VK_EXT_CALIBRATED_TIMESTAMPS_EXTENSION_NAME
#endif
   };
   uint32_t ec=0; CALL(vkEnumerateDeviceExtensionProperties(physical,NULL,&ec,NULL)); REQUIRE(ec<1024);
   VkExtensionProperties *exts=calloc(ec,sizeof(*exts)); REQUIRE(exts);
   CALL(vkEnumerateDeviceExtensionProperties(physical,NULL,&ec,exts));
   printf("device_extension_count=%u\n",ec);
   unsigned found=0;
   for(unsigned j=0;j<4;++j) for(unsigned i=0;i<ec;++i) if(!strcmp(exts[i].extensionName,names[j])) { REQUIRE(exts[i].specVersion==1); ++found; printf("quasar_extension=%s spec=%u\n",names[j],exts[i].specVersion); }
   free(exts); REQUIRE(found==(absent?0:4));
   if(enumerate_only) { vkDestroyInstance(instance,NULL); dlclose(lib); puts("quasar_hints_probe=PASS mode=enum advertised=4 gpu=none"); return 0; }
   VkPhysicalDeviceQuasarPerformanceTelemetryFeaturesQUASAR tf={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_QUASAR_PERFORMANCE_TELEMETRY_FEATURES_QUASAR};
   VkPhysicalDeviceQuasarFrameControlFeaturesQUASAR ff={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_QUASAR_FRAME_CONTROL_FEATURES_QUASAR,.pNext=&tf};
   VkPhysicalDeviceQuasarExecutionHintsFeaturesQUASAR ef={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_QUASAR_EXECUTION_HINTS_FEATURES_QUASAR,.pNext=&ff};
   VkPhysicalDeviceQuasarPerformanceHintsFeaturesQUASAR pf={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_QUASAR_PERFORMANCE_HINTS_FEATURES_QUASAR,.pNext=&ef};
   VkPhysicalDeviceFeatures2 f2={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,.pNext=&pf};
   vkGetPhysicalDeviceFeatures2(physical,&f2);
   REQUIRE(pf.quasarPerformanceHints==!absent && ef.quasarExecutionHints==!absent && ff.quasarFrameControl==!absent && ff.quasarFramePacingAdvice==!absent && tf.quasarPerformanceTelemetry==!absent);
   VkPhysicalDeviceQuasarPropertiesQUASAR qp={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_QUASAR_PROPERTIES_QUASAR};
   VkPhysicalDeviceProperties2 props={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,.pNext=&qp};
   vkGetPhysicalDeviceProperties2(physical,&props);
   if(absent) { vkDestroyInstance(instance,NULL); dlclose(lib); puts("quasar_hints_probe=PASS mode=absent advertised=0 features=0 gpu=none"); return 0; }
   REQUIRE(qp.quasarAbiVersion==1 && qp.quasarMaxSessions==16 && qp.quasarMaxFramesPerSession==64);
   REQUIRE(!qp.quasarDirectFrequencyControl && !qp.quasarPresentationControl && qp.quasarTimeDomain==VK_TIME_DOMAIN_CLOCK_MONOTONIC_KHR);
   VkQueueFamilyProperties families[32]; count=32; vkGetPhysicalDeviceQueueFamilyProperties(physical,&count,families); REQUIRE(count && count<=32);
   uint32_t family=UINT32_MAX;
   for(uint32_t i=0;i<count;++i) if(families[i].queueFlags&VK_QUEUE_GRAPHICS_BIT) { family=i; break; }
   REQUIRE(family!=UINT32_MAX);
   float priority=0.5f;
   VkDeviceQueueCreateInfo qci={.sType=VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,.queueFamilyIndex=family,.queueCount=1,.pQueuePriorities=&priority};
   VkPhysicalDeviceVulkan13Features v13={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,.pNext=&pf,.synchronization2=VK_TRUE};
   VkDeviceCreateInfo dci={.sType=VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,.pNext=&v13,.queueCreateInfoCount=1,.pQueueCreateInfos=&qci,.enabledExtensionCount=sizeof(names)/sizeof(names[0]),.ppEnabledExtensionNames=names};
   VkDevice device; CALL(vkCreateDevice(physical,&dci,NULL,&device));
   PFN_vkGetDeviceProcAddr gdpa=vkGetDeviceProcAddr;
#ifdef _WIN32
   clock_device=device;
   calibrated_clock=(PFN_vkGetCalibratedTimestampsEXT)gdpa(device,"vkGetCalibratedTimestampsEXT"); REQUIRE(calibrated_clock);
#endif
   DP(vkDestroyDevice); DP(vkGetDeviceQueue); DP(vkQueueSubmit2); DP(vkCreateFence); DP(vkDestroyFence); DP(vkWaitForFences); DP(vkResetFences);
   DP(vkCreatePerformanceSessionQUASAR); DP(vkDestroyPerformanceSessionQUASAR); DP(vkSetPerformanceHintQUASAR);
   DP(vkQueueSetPerfHintQUASAR); DP(vkQueueSetExecutionHintQUASAR); DP(vkSetFrameTargetQUASAR); DP(vkReportFrameWorkQUASAR);
   DP(vkCancelFrameQUASAR); DP(vkGetFramePacingAdviceQUASAR); DP(vkGetPerformanceTelemetryQUASAR);
   VkQueue queue; vkGetDeviceQueue(device,family,0,&queue);
   VkPerformanceSessionCreateInfoQUASAR sci={.sType=VK_STRUCTURE_TYPE_PERFORMANCE_SESSION_CREATE_INFO_QUASAR,.preference=VK_QUASAR_PERFORMANCE_HIGH,.energyGoal=VK_QUASAR_ENERGY_SUSTAINED,.ownership=VK_QUASAR_OWNERSHIP_APPLICATION_MANAGED,.targetWorkDurationNs=14666667};
   VkQuasarSessionIdQUASAR sid=0; CALL(vkCreatePerformanceSessionQUASAR(device,&sci,&sid)); REQUIRE(sid);
   VkPerformanceTelemetryQUASAR telem={.sType=VK_STRUCTURE_TYPE_PERFORMANCE_TELEMETRY_QUASAR};
   for(unsigned i=0;i<50;++i) { CALL(vkGetPerformanceTelemetryQUASAR(device,sid,&telem)); if(telem.status!=VK_QUASAR_FEEDBACK_RECEIVED) break; usleep(10000); }
   REQUIRE(telem.status==VK_QUASAR_FEEDBACK_NO_ACTION && (telem.reasonFlags&VK_QUASAR_REASON_APPLICATION_MANAGED_BIT));
   VkPerformanceHintInfoQUASAR hint={.sType=VK_STRUCTURE_TYPE_PERFORMANCE_HINT_INFO_QUASAR,.preference=VK_QUASAR_PERFORMANCE_MAX,.energyGoal=VK_QUASAR_ENERGY_SUSTAINED,.targetWorkDurationNs=14666667};
   CALL(vkSetPerformanceHintQUASAR(device,sid,&hint));
   CALL(vkQueueSetPerfHintQUASAR(queue,VK_QUASAR_PERFORMANCE_HIGH));
   VkExecutionHintInfoQUASAR eh={.sType=VK_STRUCTURE_TYPE_EXECUTION_HINT_INFO_QUASAR,.goal=VK_QUASAR_EXECUTION_LATENCY,.workloadFlags=VK_QUASAR_WORKLOAD_FRAME_CRITICAL_BIT};
   CALL(vkQueueSetExecutionHintQUASAR(queue,&eh));
   VkBuffer buffer=VK_NULL_HANDLE; VkDeviceMemory memory=VK_NULL_HANDLE; VkCommandPool pool=VK_NULL_HANDLE;
   VkCommandBuffer cb=VK_NULL_HANDLE; VkQueryPool queries=VK_NULL_HANDLE; void *mapped=NULL;
   DP(vkCreateBuffer); DP(vkGetBufferMemoryRequirements); DP(vkAllocateMemory); DP(vkBindBufferMemory); DP(vkMapMemory);
   DP(vkCreateCommandPool); DP(vkAllocateCommandBuffers); DP(vkBeginCommandBuffer); DP(vkEndCommandBuffer); DP(vkCmdFillBuffer);
   DP(vkCmdPipelineBarrier2); DP(vkCreateQueryPool); DP(vkCmdResetQueryPool); DP(vkCmdWriteTimestamp2); DP(vkGetQueryPoolResults);
   DP(vkDestroyQueryPool); DP(vkDestroyCommandPool); DP(vkUnmapMemory); DP(vkDestroyBuffer); DP(vkFreeMemory);
   IP(vkGetPhysicalDeviceMemoryProperties);
   if(gpu) {
      VkBufferCreateInfo bci={.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,.size=4224,.usage=VK_BUFFER_USAGE_TRANSFER_DST_BIT};
      CALL(vkCreateBuffer(device,&bci,NULL,&buffer));
      VkMemoryRequirements mr; vkGetBufferMemoryRequirements(device,buffer,&mr);
      VkPhysicalDeviceMemoryProperties mp; vkGetPhysicalDeviceMemoryProperties(physical,&mp);
      uint32_t type=UINT32_MAX;
      for(unsigned i=0;i<mp.memoryTypeCount;++i) if((mr.memoryTypeBits&(1u<<i)) && (mp.memoryTypes[i].propertyFlags&(VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT))==(VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)) { type=i; break; }
      REQUIRE(type!=UINT32_MAX);
      VkMemoryAllocateInfo mai={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.allocationSize=mr.size,.memoryTypeIndex=type};
      CALL(vkAllocateMemory(device,&mai,NULL,&memory)); CALL(vkBindBufferMemory(device,buffer,memory,0));
      CALL(vkMapMemory(device,memory,0,4224,0,&mapped)); memset(mapped,0xa5,4224);
      VkCommandPoolCreateInfo pci={.sType=VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,.queueFamilyIndex=family}; CALL(vkCreateCommandPool(device,&pci,NULL,&pool));
      VkCommandBufferAllocateInfo cai={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,.commandPool=pool,.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY,.commandBufferCount=1}; CALL(vkAllocateCommandBuffers(device,&cai,&cb));
      if(families[family].timestampValidBits) { VkQueryPoolCreateInfo qi={.sType=VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,.queryType=VK_QUERY_TYPE_TIMESTAMP,.queryCount=2}; CALL(vkCreateQueryPool(device,&qi,NULL,&queries)); }
   }
   uint64_t start=monotonic_ns();
   VkFrameTargetInfoQUASAR target={.sType=VK_STRUCTURE_TYPE_FRAME_TARGET_INFO_QUASAR,.frameId=1,.timeDomain=VK_TIME_DOMAIN_CLOCK_MONOTONIC_KHR,.validMask=15,.productionStartNs=start,.targetPeriodNs=16666667,.targetWorkDurationNs=14666667,.renderDeadlineNs=start+14666667,.lowLatency=VK_TRUE};
   CALL(vkSetFrameTargetQUASAR(device,sid,&target));
   VkFramePacingAdviceQUASAR advice={.sType=VK_STRUCTURE_TYPE_FRAME_PACING_ADVICE_QUASAR}; CALL(vkGetFramePacingAdviceQUASAR(device,sid,1,&advice)); REQUIRE(advice.recommendedStartNs==start);
   if(gpu) {
      VkCommandBufferBeginInfo bi={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO}; CALL(vkBeginCommandBuffer(cb,&bi));
      if(queries) { vkCmdResetQueryPool(cb,queries,0,2); vkCmdWriteTimestamp2(cb,VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT,queries,0); }
      vkCmdFillBuffer(cb,buffer,64,4096,0x12345678);
      VkMemoryBarrier2 barrier={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,.srcStageMask=VK_PIPELINE_STAGE_2_TRANSFER_BIT,.srcAccessMask=VK_ACCESS_2_TRANSFER_WRITE_BIT,.dstStageMask=VK_PIPELINE_STAGE_2_HOST_BIT,.dstAccessMask=VK_ACCESS_2_HOST_READ_BIT};
      VkDependencyInfo dependency={.sType=VK_STRUCTURE_TYPE_DEPENDENCY_INFO,.memoryBarrierCount=1,.pMemoryBarriers=&barrier}; vkCmdPipelineBarrier2(cb,&dependency);
      if(queries) vkCmdWriteTimestamp2(cb,VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,queries,1);
      CALL(vkEndCommandBuffer(cb));
   }
   VkExecutionHintSubmitInfoQUASAR e={.sType=VK_STRUCTURE_TYPE_EXECUTION_HINT_SUBMIT_INFO_QUASAR,.sessionId=sid,.goal=VK_QUASAR_EXECUTION_LATENCY,.workloadFlags=VK_QUASAR_WORKLOAD_FRAME_CRITICAL_BIT|VK_QUASAR_WORKLOAD_TRANSFER_BIT,.estimatedGpuDurationNs=1000000};
   VkFrameSubmitInfoQUASAR f={.sType=VK_STRUCTURE_TYPE_FRAME_SUBMIT_INFO_QUASAR,.pNext=&e,.sessionId=sid,.frameId=1};
   VkCommandBufferSubmitInfo cbi={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,.commandBuffer=cb,.deviceMask=1};
   VkSubmitInfo2 submit={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO_2,.pNext=&f,.commandBufferInfoCount=gpu?1:0,.pCommandBufferInfos=gpu?&cbi:NULL};
   VkFenceCreateInfo fci={.sType=VK_STRUCTURE_TYPE_FENCE_CREATE_INFO}; VkFence fence; CALL(vkCreateFence(device,&fci,NULL,&fence));
   CALL(vkQueueSubmit2(queue,1,&submit,fence)); uint64_t cpu_end=monotonic_ns();
   CALL(vkWaitForFences(device,1,&fence,VK_TRUE,UINT64_C(5000000000))); uint64_t end=monotonic_ns();
   uint64_t gpu_ns=0;
   if(queries) { uint64_t ticks[2]; if(vkGetQueryPoolResults(device,queries,0,2,sizeof(ticks),ticks,sizeof(uint64_t),VK_QUERY_RESULT_64_BIT)==VK_SUCCESS) { unsigned bits=families[family].timestampValidBits; uint64_t delta=(ticks[1]-ticks[0])&(bits==64?UINT64_MAX:((UINT64_C(1)<<bits)-1)); double ns=delta*(double)props.properties.limits.timestampPeriod; if(ns>0 && ns<=(double)(end-start)) gpu_ns=(uint64_t)ns; } }
   unsigned wrong=0,guards=0;
   if(gpu) { uint32_t *words=mapped; for(unsigned i=0;i<1056;++i) { if(i<16 || i>=1040) guards+=words[i]!=0xa5a5a5a5; else wrong+=words[i]!=0x12345678; } REQUIRE(!wrong && !guards); }
   VkFrameWorkReportQUASAR report={.sType=VK_STRUCTURE_TYPE_FRAME_WORK_REPORT_QUASAR,.frameId=1,.validMask=VK_QUASAR_REPORT_TOTAL_BIT|VK_QUASAR_REPORT_CPU_BIT,.actualCriticalPathNs=end-start,.actualCpuStageWallNs=cpu_end-start};
   if(gpu_ns) { report.validMask|=VK_QUASAR_REPORT_GPU_BIT; report.actualGpuStageWallNs=gpu_ns; }
   CALL(vkReportFrameWorkQUASAR(device,sid,&report));
   REQUIRE(vkReportFrameWorkQUASAR(device,sid,&report)==VK_ERROR_VALIDATION_FAILED_EXT);
   CALL(vkGetPerformanceTelemetryQUASAR(device,sid,&telem));
   REQUIRE(telem.submitCount==1 && telem.criticalSubmitCount==1 && telem.lastSubmitPreference==VK_QUASAR_PERFORMANCE_HIGH);
   REQUIRE(telem.workReportValidMask==report.validMask && telem.actualCriticalPathNs==end-start);
   REQUIRE(!(telem.validMask&(VK_QUASAR_TELEMETRY_GPU_FREQUENCY_BIT|VK_QUASAR_TELEMETRY_GPU_UTILIZATION_BIT|VK_QUASAR_TELEMETRY_GPU_POWER_BIT|VK_QUASAR_TELEMETRY_GPU_TEMPERATURE_BIT)));
   uint64_t stale=sid; CALL(vkDestroyPerformanceSessionQUASAR(device,sid));
   CALL(vkCreatePerformanceSessionQUASAR(device,&sci,&sid)); REQUIRE(sid!=stale);
   REQUIRE(vkGetPerformanceTelemetryQUASAR(device,stale,&telem)==VK_ERROR_VALIDATION_FAILED_EXT);
   target.frameId=2; target.productionStartNs=monotonic_ns(); target.renderDeadlineNs=target.productionStartNs+14666667;
   CALL(vkSetFrameTargetQUASAR(device,sid,&target)); CALL(vkCancelFrameQUASAR(device,sid,2));
   CALL(vkDestroyPerformanceSessionQUASAR(device,sid));
   sci.ownership=VK_QUASAR_OWNERSHIP_QUASAR_MANAGED; CALL(vkCreatePerformanceSessionQUASAR(device,&sci,&sid));
   for(unsigned i=0;i<50;++i) { CALL(vkGetPerformanceTelemetryQUASAR(device,sid,&telem)); if(telem.status!=VK_QUASAR_FEEDBACK_RECEIVED) break; usleep(10000); }
   printf("backend_observed status=%d reasons=0x%x forwarded=%llu thermal_valid=%u\n",telem.status,telem.reasonFlags,(unsigned long long)telem.forwardedCount,!!(telem.validMask&VK_QUASAR_TELEMETRY_THERMAL_STATUS_BIT));
   /* A new measured cycle exercises duration forwarding under Quasar ownership. */
   start=monotonic_ns(); target.frameId=3; target.productionStartNs=start; target.renderDeadlineNs=start+14666667;
   CALL(vkSetFrameTargetQUASAR(device,sid,&target));
   if(gpu) { uint32_t *words=mapped; for(unsigned i=16;i<1040;++i) words[i]=0xcccccccc; }
   f.sessionId=e.sessionId=sid; f.frameId=3;
   CALL(vkResetFences(device,1,&fence));
   CALL(vkQueueSubmit2(queue,1,&submit,fence)); cpu_end=monotonic_ns();
   CALL(vkWaitForFences(device,1,&fence,VK_TRUE,UINT64_C(5000000000))); end=monotonic_ns();
   gpu_ns=0;
   if(queries) { uint64_t ticks[2]; if(vkGetQueryPoolResults(device,queries,0,2,sizeof(ticks),ticks,sizeof(uint64_t),VK_QUERY_RESULT_64_BIT)==VK_SUCCESS) { unsigned bits=families[family].timestampValidBits; uint64_t delta=(ticks[1]-ticks[0])&(bits==64?UINT64_MAX:((UINT64_C(1)<<bits)-1)); double ns=delta*(double)props.properties.limits.timestampPeriod; if(ns>0 && ns<=(double)(end-start)) gpu_ns=(uint64_t)ns; } }
   if(gpu) { uint32_t *words=mapped; for(unsigned i=0;i<1056;++i) { if(i<16 || i>=1040) guards+=words[i]!=0xa5a5a5a5; else wrong+=words[i]!=0x12345678; } REQUIRE(!wrong && !guards); }
   report=(VkFrameWorkReportQUASAR){.sType=VK_STRUCTURE_TYPE_FRAME_WORK_REPORT_QUASAR,.frameId=3,.validMask=VK_QUASAR_REPORT_TOTAL_BIT|VK_QUASAR_REPORT_CPU_BIT,.actualCriticalPathNs=end-start,.actualCpuStageWallNs=cpu_end-start};
   if(gpu_ns) { report.validMask|=VK_QUASAR_REPORT_GPU_BIT; report.actualGpuStageWallNs=gpu_ns; }
   CALL(vkReportFrameWorkQUASAR(device,sid,&report));
   for(unsigned i=0;i<50;++i) { CALL(vkGetPerformanceTelemetryQUASAR(device,sid,&telem)); if(telem.status!=VK_QUASAR_FEEDBACK_RECEIVED) break; usleep(10000); }
   REQUIRE(telem.status!=VK_QUASAR_FEEDBACK_RECEIVED && telem.workReportValidMask==report.validMask);
   printf("backend_cycle_observed status=%d reasons=0x%x forwarded=%llu report_mask=0x%x total_ns=%llu\n",telem.status,telem.reasonFlags,(unsigned long long)telem.forwardedCount,telem.workReportValidMask,(unsigned long long)telem.actualCriticalPathNs);
   CALL(vkDestroyPerformanceSessionQUASAR(device,sid));
   if(queries) vkDestroyQueryPool(device,queries,NULL);
   if(pool) vkDestroyCommandPool(device,pool,NULL);
   if(mapped) vkUnmapMemory(device,memory);
   if(buffer) vkDestroyBuffer(device,buffer,NULL);
   if(memory) vkFreeMemory(device,memory,NULL);
   vkDestroyFence(device,fence,NULL); vkDestroyDevice(device,NULL);
   /* Extension enablement and feature enablement are different gates. */
   VkPhysicalDeviceVulkan13Features only_sync={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,.synchronization2=VK_TRUE};
   dci.pNext=&only_sync;
   CALL(vkCreateDevice(physical,&dci,NULL,&device));
   PFN_vkCreatePerformanceSessionQUASAR disabled_create=(PFN_vkCreatePerformanceSessionQUASAR)gdpa(device,"vkCreatePerformanceSessionQUASAR");
   REQUIRE(disabled_create);
   REQUIRE(disabled_create(device,&sci,&sid)==VK_ERROR_FEATURE_NOT_PRESENT);
   vkDestroyDevice(device,NULL);
   VkPhysicalDeviceQuasarFrameControlFeaturesQUASAR bad_frame={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_QUASAR_FRAME_CONTROL_FEATURES_QUASAR,.quasarFrameControl=VK_TRUE};
   dci.pNext=&bad_frame;
   REQUIRE(vkCreateDevice(physical,&dci,NULL,&device)==VK_ERROR_FEATURE_NOT_PRESENT);
   dci.pNext=&only_sync;
   dci.enabledExtensionCount=0; dci.ppEnabledExtensionNames=NULL;
   CALL(vkCreateDevice(physical,&dci,NULL,&device));
   REQUIRE(!gdpa(device,"vkCreatePerformanceSessionQUASAR"));
   vkDestroyDevice(device,NULL); vkDestroyInstance(instance,NULL); dlclose(lib);
   printf("quasar_hints_probe=PASS mode=%s advertised=4 api=lifecycle_gating_frames_telemetry gpu=%s wrong=%u guard_violations=%u gpu_duration_ns=%llu\n",argv[2],gpu?"fill_readback":"none",wrong,guards,(unsigned long long)gpu_ns);
   return 0;
}
