/* Copyright 2026 Quasar. SPDX-License-Identifier: MIT */
/* PRIVATE EXPERIMENTAL ABI v1. No Khronos registration or allocated IDs. */
#ifndef VULKAN_QUASAR_H
#define VULKAN_QUASAR_H
#include "vulkan_core.h"
#ifdef __cplusplus
extern "C" {
#endif
#define VK_QUASAR_EXPERIMENTAL_ABI_VERSION 1
typedef uint64_t VkQuasarSessionIdQUASAR;
typedef enum VkQuasarPerformancePreferenceQUASAR {
    VK_QUASAR_PERFORMANCE_DEFAULT = 0,
    VK_QUASAR_PERFORMANCE_HIGH = 1,
    VK_QUASAR_PERFORMANCE_MAX = 2,
    VK_QUASAR_PERFORMANCE_INHERIT = 3,
} VkQuasarPerformancePreferenceQUASAR;
typedef enum VkQuasarEnergyGoalQUASAR {
    VK_QUASAR_ENERGY_DEFAULT = 0,
    VK_QUASAR_ENERGY_EFFICIENCY = 1,
    VK_QUASAR_ENERGY_SUSTAINED = 2,
} VkQuasarEnergyGoalQUASAR;
typedef enum VkQuasarBackendOwnershipQUASAR {
    VK_QUASAR_OWNERSHIP_QUASAR_MANAGED = 0,
    VK_QUASAR_OWNERSHIP_APPLICATION_MANAGED = 1,
} VkQuasarBackendOwnershipQUASAR;
typedef enum VkQuasarExecutionGoalQUASAR {
    VK_QUASAR_EXECUTION_DEFAULT = 0,
    VK_QUASAR_EXECUTION_LATENCY = 1,
    VK_QUASAR_EXECUTION_THROUGHPUT = 2,
} VkQuasarExecutionGoalQUASAR;
typedef enum VkQuasarFeedbackStatusQUASAR {
    VK_QUASAR_FEEDBACK_RECEIVED = 0,
    VK_QUASAR_FEEDBACK_FORWARDED = 1,
    VK_QUASAR_FEEDBACK_NO_ACTION = 2,
    VK_QUASAR_FEEDBACK_LIMITED = 3,
    VK_QUASAR_FEEDBACK_EXPIRED = 4,
} VkQuasarFeedbackStatusQUASAR;
typedef enum VkQuasarBottleneckQUASAR {
    VK_QUASAR_BOTTLENECK_UNKNOWN = 0,
    VK_QUASAR_BOTTLENECK_CPU_BOUND = 1,
    VK_QUASAR_BOTTLENECK_GPU_BOUND = 2,
    VK_QUASAR_BOTTLENECK_MIXED = 3,
} VkQuasarBottleneckQUASAR;
#define VK_QUASAR_WORKLOAD_GRAPHICS_BIT ((VkFlags)0x1u)
#define VK_QUASAR_WORKLOAD_COMPUTE_BIT ((VkFlags)0x2u)
#define VK_QUASAR_WORKLOAD_TRANSFER_BIT ((VkFlags)0x4u)
#define VK_QUASAR_WORKLOAD_SHADER_HEAVY_BIT ((VkFlags)0x8u)
#define VK_QUASAR_WORKLOAD_MEMORY_HEAVY_BIT ((VkFlags)0x10u)
#define VK_QUASAR_WORKLOAD_FRAME_CRITICAL_BIT ((VkFlags)0x20u)
#define VK_QUASAR_WORKLOAD_BACKGROUND_BIT ((VkFlags)0x40u)
#define VK_QUASAR_WORKLOAD_BURST_BIT ((VkFlags)0x80u)
#define VK_QUASAR_WORKLOAD_CONTINUOUS_BIT ((VkFlags)0x100u)
#define VK_QUASAR_WORKLOAD_EMULATOR_BIT ((VkFlags)0x200u)
#define VK_QUASAR_WORKLOAD_ASYNC_COMPUTE_BIT ((VkFlags)0x400u)
#define VK_QUASAR_FRAME_TARGET_PRODUCTION_BIT ((VkFlags)0x1u)
#define VK_QUASAR_FRAME_TARGET_PERIOD_BIT ((VkFlags)0x2u)
#define VK_QUASAR_FRAME_TARGET_WORK_BUDGET_BIT ((VkFlags)0x4u)
#define VK_QUASAR_FRAME_TARGET_RENDER_DEADLINE_BIT ((VkFlags)0x8u)
#define VK_QUASAR_REPORT_TOTAL_BIT ((VkFlags)0x1u)
#define VK_QUASAR_REPORT_CPU_BIT ((VkFlags)0x2u)
#define VK_QUASAR_REPORT_GPU_BIT ((VkFlags)0x4u)
#define VK_QUASAR_REPORT_BOTTLENECK_BIT ((VkFlags)0x8u)
#define VK_QUASAR_TELEMETRY_POLICY_BIT ((VkFlags)0x1u)
#define VK_QUASAR_TELEMETRY_COUNTERS_BIT ((VkFlags)0x2u)
#define VK_QUASAR_TELEMETRY_WORK_REPORT_BIT ((VkFlags)0x4u)
#define VK_QUASAR_TELEMETRY_THERMAL_STATUS_BIT ((VkFlags)0x8u)
#define VK_QUASAR_TELEMETRY_GPU_FREQUENCY_BIT ((VkFlags)0x10u)
#define VK_QUASAR_TELEMETRY_GPU_UTILIZATION_BIT ((VkFlags)0x20u)
#define VK_QUASAR_TELEMETRY_GPU_POWER_BIT ((VkFlags)0x40u)
#define VK_QUASAR_TELEMETRY_GPU_TEMPERATURE_BIT ((VkFlags)0x80u)
#define VK_QUASAR_REASON_BACKEND_UNAVAILABLE_BIT ((VkFlags)0x1u)
#define VK_QUASAR_REASON_APPLICATION_MANAGED_BIT ((VkFlags)0x2u)
#define VK_QUASAR_REASON_PERMISSION_BIT ((VkFlags)0x4u)
#define VK_QUASAR_REASON_SERVICE_LOST_BIT ((VkFlags)0x8u)
#define VK_QUASAR_REASON_COALESCED_REPORT_BIT ((VkFlags)0x10u)
#define VK_QUASAR_REASON_EXPIRED_BIT ((VkFlags)0x20u)
#define VK_QUASAR_REASON_SCHEDULER_UNAVAILABLE_BIT ((VkFlags)0x40u)
#define VK_QUASAR_REASON_UNMEASURED_BIT ((VkFlags)0x80u)
#define VK_QUASAR_REASON_THERMAL_BIT ((VkFlags)0x100u)
#define VK_QUASAR_REASON_PARTIAL_BACKEND_BIT ((VkFlags)0x200u)
#define VK_QUASAR_REASON_INACTIVE_BIT ((VkFlags)0x400u)
#define VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_QUASAR_PERFORMANCE_HINTS_FEATURES_QUASAR ((VkStructureType)0x7fff0000)
typedef struct VkPhysicalDeviceQuasarPerformanceHintsFeaturesQUASAR {
    VkStructureType sType;
    void* pNext;
    VkBool32 quasarPerformanceHints;
} VkPhysicalDeviceQuasarPerformanceHintsFeaturesQUASAR;
#define VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_QUASAR_EXECUTION_HINTS_FEATURES_QUASAR ((VkStructureType)0x7fff0001)
typedef struct VkPhysicalDeviceQuasarExecutionHintsFeaturesQUASAR {
    VkStructureType sType;
    void* pNext;
    VkBool32 quasarExecutionHints;
} VkPhysicalDeviceQuasarExecutionHintsFeaturesQUASAR;
#define VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_QUASAR_FRAME_CONTROL_FEATURES_QUASAR ((VkStructureType)0x7fff0002)
typedef struct VkPhysicalDeviceQuasarFrameControlFeaturesQUASAR {
    VkStructureType sType;
    void* pNext;
    VkBool32 quasarFrameControl;
    VkBool32 quasarFramePacingAdvice;
} VkPhysicalDeviceQuasarFrameControlFeaturesQUASAR;
#define VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_QUASAR_PERFORMANCE_TELEMETRY_FEATURES_QUASAR ((VkStructureType)0x7fff0003)
typedef struct VkPhysicalDeviceQuasarPerformanceTelemetryFeaturesQUASAR {
    VkStructureType sType;
    void* pNext;
    VkBool32 quasarPerformanceTelemetry;
} VkPhysicalDeviceQuasarPerformanceTelemetryFeaturesQUASAR;
#define VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_QUASAR_PROPERTIES_QUASAR ((VkStructureType)0x7fff0004)
typedef struct VkPhysicalDeviceQuasarPropertiesQUASAR {
    VkStructureType sType;
    void* pNext;
    uint32_t quasarAbiVersion;
    uint32_t quasarMaxSessions;
    uint32_t quasarMaxFramesPerSession;
    uint32_t quasarMaxSessionThreads;
    uint64_t quasarMaxWorkDurationNs;
    VkFlags quasarSupportedTelemetryMask;
    VkBool32 quasarDirectFrequencyControl;
    VkBool32 quasarPresentationControl;
    VkTimeDomainKHR quasarTimeDomain;
} VkPhysicalDeviceQuasarPropertiesQUASAR;
#define VK_STRUCTURE_TYPE_PERFORMANCE_SESSION_CREATE_INFO_QUASAR ((VkStructureType)0x7fff0005)
typedef struct VkPerformanceSessionCreateInfoQUASAR {
    VkStructureType sType;
    const void* pNext;
    VkQuasarPerformancePreferenceQUASAR preference;
    VkQuasarEnergyGoalQUASAR energyGoal;
    VkQuasarBackendOwnershipQUASAR ownership;
    uint64_t targetWorkDurationNs;
} VkPerformanceSessionCreateInfoQUASAR;
#define VK_STRUCTURE_TYPE_PERFORMANCE_SESSION_ANDROID_INFO_QUASAR ((VkStructureType)0x7fff0006)
typedef struct VkPerformanceSessionAndroidInfoQUASAR {
    VkStructureType sType;
    const void* pNext;
    uint32_t threadCount;
    const int32_t* pThreadIds;
} VkPerformanceSessionAndroidInfoQUASAR;
#define VK_STRUCTURE_TYPE_PERFORMANCE_HINT_INFO_QUASAR ((VkStructureType)0x7fff0007)
typedef struct VkPerformanceHintInfoQUASAR {
    VkStructureType sType;
    const void* pNext;
    VkQuasarPerformancePreferenceQUASAR preference;
    VkQuasarEnergyGoalQUASAR energyGoal;
    uint64_t targetWorkDurationNs;
} VkPerformanceHintInfoQUASAR;
#define VK_STRUCTURE_TYPE_EXECUTION_HINT_INFO_QUASAR ((VkStructureType)0x7fff0008)
typedef struct VkExecutionHintInfoQUASAR {
    VkStructureType sType;
    const void* pNext;
    VkQuasarExecutionGoalQUASAR goal;
    VkFlags workloadFlags;
    uint64_t estimatedGpuDurationNs;
} VkExecutionHintInfoQUASAR;
#define VK_STRUCTURE_TYPE_FRAME_TARGET_INFO_QUASAR ((VkStructureType)0x7fff0009)
typedef struct VkFrameTargetInfoQUASAR {
    VkStructureType sType;
    const void* pNext;
    uint64_t frameId;
    VkTimeDomainKHR timeDomain;
    VkFlags validMask;
    uint64_t productionStartNs;
    uint64_t targetPeriodNs;
    uint64_t targetWorkDurationNs;
    uint64_t renderDeadlineNs;
    VkBool32 lowLatency;
} VkFrameTargetInfoQUASAR;
#define VK_STRUCTURE_TYPE_FRAME_SUBMIT_INFO_QUASAR ((VkStructureType)0x7fff000a)
typedef struct VkFrameSubmitInfoQUASAR {
    VkStructureType sType;
    const void* pNext;
    VkQuasarSessionIdQUASAR sessionId;
    uint64_t frameId;
} VkFrameSubmitInfoQUASAR;
#define VK_STRUCTURE_TYPE_EXECUTION_HINT_SUBMIT_INFO_QUASAR ((VkStructureType)0x7fff000b)
typedef struct VkExecutionHintSubmitInfoQUASAR {
    VkStructureType sType;
    const void* pNext;
    VkQuasarSessionIdQUASAR sessionId;
    VkQuasarExecutionGoalQUASAR goal;
    VkFlags workloadFlags;
    uint64_t estimatedGpuDurationNs;
} VkExecutionHintSubmitInfoQUASAR;
#define VK_STRUCTURE_TYPE_FRAME_WORK_REPORT_QUASAR ((VkStructureType)0x7fff000c)
typedef struct VkFrameWorkReportQUASAR {
    VkStructureType sType;
    const void* pNext;
    uint64_t frameId;
    VkFlags validMask;
    uint64_t actualCriticalPathNs;
    uint64_t actualCpuStageWallNs;
    uint64_t actualGpuStageWallNs;
    VkQuasarBottleneckQUASAR bottleneck;
} VkFrameWorkReportQUASAR;
#define VK_STRUCTURE_TYPE_FRAME_PACING_ADVICE_QUASAR ((VkStructureType)0x7fff000d)
typedef struct VkFramePacingAdviceQUASAR {
    VkStructureType sType;
    void* pNext;
    uint64_t frameId;
    uint64_t recommendedStartNs;
    uint64_t estimatedWorkDurationNs;
    VkBool32 deadlineAlreadyMissed;
    VkBool32 lowLatency;
    VkQuasarFeedbackStatusQUASAR status;
} VkFramePacingAdviceQUASAR;
#define VK_STRUCTURE_TYPE_PERFORMANCE_TELEMETRY_QUASAR ((VkStructureType)0x7fff000e)
typedef struct VkPerformanceTelemetryQUASAR {
    VkStructureType sType;
    void* pNext;
    VkFlags validMask;
    VkFlags reasonFlags;
    VkQuasarFeedbackStatusQUASAR status;
    VkQuasarPerformancePreferenceQUASAR requestedPreference;
    VkQuasarPerformancePreferenceQUASAR lastSubmitPreference;
    VkQuasarEnergyGoalQUASAR energyGoal;
    VkQuasarExecutionGoalQUASAR lastExecutionGoal;
    VkFlags lastWorkloadFlags;
    uint64_t queryTimestampNs;
    uint64_t sampleTimestampNs;
    uint64_t backendTimestampNs;
    uint64_t requestSequence;
    uint64_t forwardedCount;
    uint64_t submitCount;
    uint64_t criticalSubmitCount;
    uint64_t expiredDeadlineCount;
    uint64_t coalescedReportCount;
    uint64_t lastFrameId;
    uint64_t actualCriticalPathNs;
    uint64_t actualCpuStageWallNs;
    uint64_t actualGpuStageWallNs;
    int32_t systemThermalStatus;
    uint64_t gpuFrequencyHz;
    float gpuUtilization;
    float gpuPowerWatts;
    float gpuTemperatureCelsius;
    VkFlags workReportValidMask;
    uint64_t workReportTimestampNs;
    uint64_t thermalTimestampNs;
    VkQuasarBottleneckQUASAR reportedBottleneck;
} VkPerformanceTelemetryQUASAR;
typedef VkResult (VKAPI_PTR *PFN_vkCreatePerformanceSessionQUASAR)(VkDevice device, const VkPerformanceSessionCreateInfoQUASAR* pCreateInfo, VkQuasarSessionIdQUASAR* pSessionId);
#ifndef VK_NO_PROTOTYPES
VKAPI_ATTR VkResult VKAPI_CALL vkCreatePerformanceSessionQUASAR(VkDevice device, const VkPerformanceSessionCreateInfoQUASAR* pCreateInfo, VkQuasarSessionIdQUASAR* pSessionId);
#endif
typedef VkResult (VKAPI_PTR *PFN_vkDestroyPerformanceSessionQUASAR)(VkDevice device, VkQuasarSessionIdQUASAR sessionId);
#ifndef VK_NO_PROTOTYPES
VKAPI_ATTR VkResult VKAPI_CALL vkDestroyPerformanceSessionQUASAR(VkDevice device, VkQuasarSessionIdQUASAR sessionId);
#endif
typedef VkResult (VKAPI_PTR *PFN_vkSetPerformanceHintQUASAR)(VkDevice device, VkQuasarSessionIdQUASAR sessionId, const VkPerformanceHintInfoQUASAR* pHint);
#ifndef VK_NO_PROTOTYPES
VKAPI_ATTR VkResult VKAPI_CALL vkSetPerformanceHintQUASAR(VkDevice device, VkQuasarSessionIdQUASAR sessionId, const VkPerformanceHintInfoQUASAR* pHint);
#endif
typedef VkResult (VKAPI_PTR *PFN_vkQueueSetPerfHintQUASAR)(VkQueue queue, VkQuasarPerformancePreferenceQUASAR preference);
#ifndef VK_NO_PROTOTYPES
VKAPI_ATTR VkResult VKAPI_CALL vkQueueSetPerfHintQUASAR(VkQueue queue, VkQuasarPerformancePreferenceQUASAR preference);
#endif
typedef VkResult (VKAPI_PTR *PFN_vkQueueSetExecutionHintQUASAR)(VkQueue queue, const VkExecutionHintInfoQUASAR* pHint);
#ifndef VK_NO_PROTOTYPES
VKAPI_ATTR VkResult VKAPI_CALL vkQueueSetExecutionHintQUASAR(VkQueue queue, const VkExecutionHintInfoQUASAR* pHint);
#endif
typedef VkResult (VKAPI_PTR *PFN_vkSetFrameTargetQUASAR)(VkDevice device, VkQuasarSessionIdQUASAR sessionId, const VkFrameTargetInfoQUASAR* pTarget);
#ifndef VK_NO_PROTOTYPES
VKAPI_ATTR VkResult VKAPI_CALL vkSetFrameTargetQUASAR(VkDevice device, VkQuasarSessionIdQUASAR sessionId, const VkFrameTargetInfoQUASAR* pTarget);
#endif
typedef VkResult (VKAPI_PTR *PFN_vkReportFrameWorkQUASAR)(VkDevice device, VkQuasarSessionIdQUASAR sessionId, const VkFrameWorkReportQUASAR* pReport);
#ifndef VK_NO_PROTOTYPES
VKAPI_ATTR VkResult VKAPI_CALL vkReportFrameWorkQUASAR(VkDevice device, VkQuasarSessionIdQUASAR sessionId, const VkFrameWorkReportQUASAR* pReport);
#endif
typedef VkResult (VKAPI_PTR *PFN_vkCancelFrameQUASAR)(VkDevice device, VkQuasarSessionIdQUASAR sessionId, uint64_t frameId);
#ifndef VK_NO_PROTOTYPES
VKAPI_ATTR VkResult VKAPI_CALL vkCancelFrameQUASAR(VkDevice device, VkQuasarSessionIdQUASAR sessionId, uint64_t frameId);
#endif
typedef VkResult (VKAPI_PTR *PFN_vkGetFramePacingAdviceQUASAR)(VkDevice device, VkQuasarSessionIdQUASAR sessionId, uint64_t frameId, VkFramePacingAdviceQUASAR* pAdvice);
#ifndef VK_NO_PROTOTYPES
VKAPI_ATTR VkResult VKAPI_CALL vkGetFramePacingAdviceQUASAR(VkDevice device, VkQuasarSessionIdQUASAR sessionId, uint64_t frameId, VkFramePacingAdviceQUASAR* pAdvice);
#endif
typedef VkResult (VKAPI_PTR *PFN_vkGetPerformanceTelemetryQUASAR)(VkDevice device, VkQuasarSessionIdQUASAR sessionId, VkPerformanceTelemetryQUASAR* pTelemetry);
#ifndef VK_NO_PROTOTYPES
VKAPI_ATTR VkResult VKAPI_CALL vkGetPerformanceTelemetryQUASAR(VkDevice device, VkQuasarSessionIdQUASAR sessionId, VkPerformanceTelemetryQUASAR* pTelemetry);
#endif
#define VK_QUASAR_performance_hints 1
#define VK_QUASAR_PERFORMANCE_HINTS_SPEC_VERSION 1
#define VK_QUASAR_PERFORMANCE_HINTS_EXTENSION_NAME "VK_QUASAR_performance_hints"
#define VK_QUASAR_execution_hints 1
#define VK_QUASAR_EXECUTION_HINTS_SPEC_VERSION 1
#define VK_QUASAR_EXECUTION_HINTS_EXTENSION_NAME "VK_QUASAR_execution_hints"
#define VK_QUASAR_frame_control 1
#define VK_QUASAR_FRAME_CONTROL_SPEC_VERSION 1
#define VK_QUASAR_FRAME_CONTROL_EXTENSION_NAME "VK_QUASAR_frame_control"
#define VK_QUASAR_performance_telemetry 1
#define VK_QUASAR_PERFORMANCE_TELEMETRY_SPEC_VERSION 1
#define VK_QUASAR_PERFORMANCE_TELEMETRY_EXTENSION_NAME "VK_QUASAR_performance_telemetry"
#ifdef __cplusplus
}
#endif
#endif
