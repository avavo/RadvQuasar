"""Generate the private, opt-in QUASAR ABI and Mesa registry additions.

Copyright 2026 Quasar. SPDX-License-Identifier: MIT
Numbers in this prototype are local identifiers, NOT Khronos allocations.
"""
from pathlib import Path
import argparse
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parent
EXTENSIONS = ["performance_hints", "execution_hints", "frame_control", "performance_telemetry"]
ENUMS = {
    "VkQuasarPerformancePreferenceQUASAR": ["DEFAULT", "HIGH", "MAX", "INHERIT"],
    "VkQuasarEnergyGoalQUASAR": ["DEFAULT", "EFFICIENCY", "SUSTAINED"],
    "VkQuasarBackendOwnershipQUASAR": ["QUASAR_MANAGED", "APPLICATION_MANAGED"],
    "VkQuasarExecutionGoalQUASAR": ["DEFAULT", "LATENCY", "THROUGHPUT"],
    "VkQuasarFeedbackStatusQUASAR": ["RECEIVED", "FORWARDED", "NO_ACTION", "LIMITED", "EXPIRED"],
    "VkQuasarBottleneckQUASAR": ["UNKNOWN", "CPU_BOUND", "GPU_BOUND", "MIXED"],
}
PREFIXES = ["PERFORMANCE", "ENERGY", "OWNERSHIP", "EXECUTION", "FEEDBACK", "BOTTLENECK"]
FLAGS = {
    "WORKLOAD": ["GRAPHICS", "COMPUTE", "TRANSFER", "SHADER_HEAVY", "MEMORY_HEAVY", "FRAME_CRITICAL", "BACKGROUND", "BURST", "CONTINUOUS", "EMULATOR", "ASYNC_COMPUTE"],
    "FRAME_TARGET": ["PRODUCTION", "PERIOD", "WORK_BUDGET", "RENDER_DEADLINE"],
    "REPORT": ["TOTAL", "CPU", "GPU", "BOTTLENECK"],
    "TELEMETRY": ["POLICY", "COUNTERS", "WORK_REPORT", "THERMAL_STATUS", "GPU_FREQUENCY", "GPU_UTILIZATION", "GPU_POWER", "GPU_TEMPERATURE"],
    "REASON": ["BACKEND_UNAVAILABLE", "APPLICATION_MANAGED", "PERMISSION", "SERVICE_LOST", "COALESCED_REPORT", "EXPIRED", "SCHEDULER_UNAVAILABLE", "UNMEASURED", "THERMAL", "PARTIAL_BACKEND", "INACTIVE"],
}
# Each struct has its own private sType. None belongs to a registered extension.
STRUCTS = [
    ("VkPhysicalDeviceQuasarPerformanceHintsFeaturesQUASAR", "PHYSICAL_DEVICE_QUASAR_PERFORMANCE_HINTS_FEATURES_QUASAR", "VkPhysicalDeviceFeatures2,VkDeviceCreateInfo", [("VkBool32", "quasarPerformanceHints")]),
    ("VkPhysicalDeviceQuasarExecutionHintsFeaturesQUASAR", "PHYSICAL_DEVICE_QUASAR_EXECUTION_HINTS_FEATURES_QUASAR", "VkPhysicalDeviceFeatures2,VkDeviceCreateInfo", [("VkBool32", "quasarExecutionHints")]),
    ("VkPhysicalDeviceQuasarFrameControlFeaturesQUASAR", "PHYSICAL_DEVICE_QUASAR_FRAME_CONTROL_FEATURES_QUASAR", "VkPhysicalDeviceFeatures2,VkDeviceCreateInfo", [("VkBool32", "quasarFrameControl"), ("VkBool32", "quasarFramePacingAdvice")]),
    ("VkPhysicalDeviceQuasarPerformanceTelemetryFeaturesQUASAR", "PHYSICAL_DEVICE_QUASAR_PERFORMANCE_TELEMETRY_FEATURES_QUASAR", "VkPhysicalDeviceFeatures2,VkDeviceCreateInfo", [("VkBool32", "quasarPerformanceTelemetry")]),
    ("VkPhysicalDeviceQuasarPropertiesQUASAR", "PHYSICAL_DEVICE_QUASAR_PROPERTIES_QUASAR", "VkPhysicalDeviceProperties2", [("uint32_t", "quasarAbiVersion"), ("uint32_t", "quasarMaxSessions"), ("uint32_t", "quasarMaxFramesPerSession"), ("uint32_t", "quasarMaxSessionThreads"), ("uint64_t", "quasarMaxWorkDurationNs"), ("VkFlags", "quasarSupportedTelemetryMask"), ("VkBool32", "quasarDirectFrequencyControl"), ("VkBool32", "quasarPresentationControl")]),
    ("VkPerformanceSessionCreateInfoQUASAR", "PERFORMANCE_SESSION_CREATE_INFO_QUASAR", None, [("VkQuasarPerformancePreferenceQUASAR", "preference"), ("VkQuasarEnergyGoalQUASAR", "energyGoal"), ("VkQuasarBackendOwnershipQUASAR", "ownership"), ("uint64_t", "targetWorkDurationNs")]),
    ("VkPerformanceSessionAndroidInfoQUASAR", "PERFORMANCE_SESSION_ANDROID_INFO_QUASAR", "VkPerformanceSessionCreateInfoQUASAR", [("uint32_t", "threadCount"), ("const int32_t*", "pThreadIds")]),
    ("VkPerformanceHintInfoQUASAR", "PERFORMANCE_HINT_INFO_QUASAR", None, [("VkQuasarPerformancePreferenceQUASAR", "preference"), ("VkQuasarEnergyGoalQUASAR", "energyGoal"), ("uint64_t", "targetWorkDurationNs")]),
    ("VkExecutionHintInfoQUASAR", "EXECUTION_HINT_INFO_QUASAR", None, [("VkQuasarExecutionGoalQUASAR", "goal"), ("VkFlags", "workloadFlags"), ("uint64_t", "estimatedGpuDurationNs")]),
    ("VkFrameTargetInfoQUASAR", "FRAME_TARGET_INFO_QUASAR", None, [("uint64_t", "frameId"), ("VkTimeDomainKHR", "timeDomain"), ("VkFlags", "validMask"), ("uint64_t", "productionStartNs"), ("uint64_t", "targetPeriodNs"), ("uint64_t", "targetWorkDurationNs"), ("uint64_t", "renderDeadlineNs"), ("VkBool32", "lowLatency")]),
    ("VkFrameSubmitInfoQUASAR", "FRAME_SUBMIT_INFO_QUASAR", "VkSubmitInfo2", [("VkQuasarSessionIdQUASAR", "sessionId"), ("uint64_t", "frameId")]),
    ("VkExecutionHintSubmitInfoQUASAR", "EXECUTION_HINT_SUBMIT_INFO_QUASAR", "VkSubmitInfo2", [("VkQuasarSessionIdQUASAR", "sessionId"), ("VkQuasarExecutionGoalQUASAR", "goal"), ("VkFlags", "workloadFlags"), ("uint64_t", "estimatedGpuDurationNs")]),
    ("VkFrameWorkReportQUASAR", "FRAME_WORK_REPORT_QUASAR", None, [("uint64_t", "frameId"), ("VkFlags", "validMask"), ("uint64_t", "actualCriticalPathNs"), ("uint64_t", "actualCpuStageWallNs"), ("uint64_t", "actualGpuStageWallNs")]),
    ("VkFramePacingAdviceQUASAR", "FRAME_PACING_ADVICE_QUASAR", None, [("uint64_t", "frameId"), ("uint64_t", "recommendedStartNs"), ("uint64_t", "estimatedWorkDurationNs"), ("VkBool32", "deadlineAlreadyMissed"), ("VkBool32", "lowLatency"), ("VkQuasarFeedbackStatusQUASAR", "status")]),
    ("VkPerformanceTelemetryQUASAR", "PERFORMANCE_TELEMETRY_QUASAR", None, [("VkFlags", "validMask"), ("VkFlags", "reasonFlags"), ("VkQuasarFeedbackStatusQUASAR", "status"), ("VkQuasarPerformancePreferenceQUASAR", "requestedPreference"), ("VkQuasarPerformancePreferenceQUASAR", "lastSubmitPreference"), ("VkQuasarEnergyGoalQUASAR", "energyGoal"), ("VkQuasarExecutionGoalQUASAR", "lastExecutionGoal"), ("VkFlags", "lastWorkloadFlags"), ("uint64_t", "queryTimestampNs"), ("uint64_t", "sampleTimestampNs"), ("uint64_t", "backendTimestampNs"), ("uint64_t", "requestSequence"), ("uint64_t", "forwardedCount"), ("uint64_t", "submitCount"), ("uint64_t", "criticalSubmitCount"), ("uint64_t", "expiredDeadlineCount"), ("uint64_t", "coalescedReportCount"), ("uint64_t", "lastFrameId"), ("uint64_t", "actualCriticalPathNs"), ("uint64_t", "actualCpuStageWallNs"), ("uint64_t", "actualGpuStageWallNs"), ("int32_t", "systemThermalStatus"), ("uint64_t", "gpuFrequencyHz"), ("float", "gpuUtilization"), ("float", "gpuPowerWatts"), ("float", "gpuTemperatureCelsius")]),
]
# Metric timestamps and component validity are independent of policy updates.
STRUCTS[-1][3].extend([("VkFlags", "workReportValidMask"), ("uint64_t", "workReportTimestampNs"), ("uint64_t", "thermalTimestampNs")])
STRUCTS[-1][3].append(("VkQuasarBottleneckQUASAR", "reportedBottleneck"))
STRUCTS[12][3].append(("VkQuasarBottleneckQUASAR", "bottleneck"))
STRUCTS[4][3].append(("VkTimeDomainKHR", "quasarTimeDomain"))
# Commands are ordinary device/queue dispatch commands; IDs are opaque numeric
# tokens local to VkDevice, deliberately not Vulkan object handles.
COMMANDS = [
    ("vkCreatePerformanceSessionQUASAR", 0, [("VkDevice", "device"), ("const VkPerformanceSessionCreateInfoQUASAR*", "pCreateInfo"), ("VkQuasarSessionIdQUASAR*", "pSessionId")]),
    ("vkDestroyPerformanceSessionQUASAR", 0, [("VkDevice", "device"), ("VkQuasarSessionIdQUASAR", "sessionId")]),
    ("vkSetPerformanceHintQUASAR", 0, [("VkDevice", "device"), ("VkQuasarSessionIdQUASAR", "sessionId"), ("const VkPerformanceHintInfoQUASAR*", "pHint")]),
    ("vkQueueSetPerfHintQUASAR", 0, [("VkQueue", "queue"), ("VkQuasarPerformancePreferenceQUASAR", "preference")]),
    ("vkQueueSetExecutionHintQUASAR", 1, [("VkQueue", "queue"), ("const VkExecutionHintInfoQUASAR*", "pHint")]),
    ("vkSetFrameTargetQUASAR", 2, [("VkDevice", "device"), ("VkQuasarSessionIdQUASAR", "sessionId"), ("const VkFrameTargetInfoQUASAR*", "pTarget")]),
    ("vkReportFrameWorkQUASAR", 2, [("VkDevice", "device"), ("VkQuasarSessionIdQUASAR", "sessionId"), ("const VkFrameWorkReportQUASAR*", "pReport")]),
    ("vkCancelFrameQUASAR", 2, [("VkDevice", "device"), ("VkQuasarSessionIdQUASAR", "sessionId"), ("uint64_t", "frameId")]),
    ("vkGetFramePacingAdviceQUASAR", 2, [("VkDevice", "device"), ("VkQuasarSessionIdQUASAR", "sessionId"), ("uint64_t", "frameId"), ("VkFramePacingAdviceQUASAR*", "pAdvice")]),
    ("vkGetPerformanceTelemetryQUASAR", 3, [("VkDevice", "device"), ("VkQuasarSessionIdQUASAR", "sessionId"), ("VkPerformanceTelemetryQUASAR*", "pTelemetry")]),
]

def typed(parent, tag, declaration, name, **attrs):
    elem = ET.SubElement(parent, tag, attrs)
    declaration = declaration.replace("*", " * ").split()
    base = next(x for x in declaration if x not in ("const", "*"))
    elem.text = "const " if "const" in declaration else None
    t = ET.SubElement(elem, "type")
    t.text = base
    t.tail = "* " if "*" in declaration else " "
    ET.SubElement(elem, "name").text = name
    return elem

def generate():
    header = ["/* Copyright 2026 Quasar. SPDX-License-Identifier: MIT */", "/* PRIVATE EXPERIMENTAL ABI v1. No Khronos registration or allocated IDs. */", "#ifndef VULKAN_QUASAR_H", "#define VULKAN_QUASAR_H", '#include "vulkan_core.h"', '#ifdef __cplusplus', 'extern "C" {', '#endif', '#define VK_QUASAR_EXPERIMENTAL_ABI_VERSION 1', 'typedef uint64_t VkQuasarSessionIdQUASAR;']
    types = ET.Element("types")
    base_type = typed(types, "type", "uint64_t", "VkQuasarSessionIdQUASAR", category="basetype")
    base_type.text = "typedef "
    base_type.find("name").tail = ";"
    for (enum, vals), prefix in zip(ENUMS.items(), PREFIXES):
        ET.SubElement(types, "type", category="enum", name=enum)
        header.append(f"typedef enum {enum} {{")
        for i, val in enumerate(vals):
            header.append(f"    VK_QUASAR_{prefix}_{val} = {i},")
        header.append(f"}} {enum};")
    for group, vals in FLAGS.items():
        for i, val in enumerate(vals):
            header.append(f"#define VK_QUASAR_{group}_{val}_BIT ((VkFlags)0x{1 << i:x}u)")
    for i, (name, stype, extends, members) in enumerate(STRUCTS):
        header += [f"#define VK_STRUCTURE_TYPE_{stype} ((VkStructureType)0x{0x7FFF0000 + i:x})", f"typedef struct {name} {{", "    VkStructureType sType;", "    void* pNext;" if name.startswith("VkPhysicalDevice") or name.endswith(("AdviceQUASAR", "TelemetryQUASAR")) else "    const void* pNext;"]
        header.extend(f"    {t} {n};" for t, n in members)
        header.append(f"}} {name};")
        attrs = {"category": "struct", "name": name}
        if extends:
            attrs["structextends"] = extends
        struct = ET.SubElement(types, "type", attrs)
        typed(struct, "member", "VkStructureType", "sType", values=f"VK_STRUCTURE_TYPE_{stype}")
        typed(struct, "member", "void*" if name.startswith("VkPhysicalDevice") else "const void*", "pNext", optional="true")
        for t, n in members:
            typed(struct, "member", t, n, **({"len": "threadCount"} if n == "pThreadIds" else {}))
    commands = ET.Element("commands")
    for name, _, params in COMMANDS:
        decl = ", ".join(f"{t} {n}" for t, n in params)
        header.append(f"typedef VkResult (VKAPI_PTR *PFN_{name})({decl});")
        header += ["#ifndef VK_NO_PROTOTYPES", f"VKAPI_ATTR VkResult VKAPI_CALL {name}({decl});", "#endif"]
        cmd = ET.SubElement(commands, "command", successcodes="VK_SUCCESS", errorcodes="VK_ERROR_OUT_OF_HOST_MEMORY,VK_ERROR_FEATURE_NOT_PRESENT,VK_ERROR_VALIDATION_FAILED,VK_ERROR_DEVICE_LOST,VK_ERROR_TOO_MANY_OBJECTS")
        typed(cmd, "proto", "VkResult", name)
        for t, n in params:
            typed(cmd, "param", t, n)
    extensions = ET.Element("extensions")
    struct_groups = [[0, 4, 5, 6, 7], [1, 8, 11], [2, 9, 10, 12, 13], [3, 14]]
    for i, suffix in enumerate(EXTENSIONS):
        upper = suffix.upper()
        header += [f"#define VK_QUASAR_{suffix} 1", f"#define VK_QUASAR_{upper}_SPEC_VERSION 1", f'#define VK_QUASAR_{upper}_EXTENSION_NAME "VK_QUASAR_{suffix}"']
        depends = "VK_VERSION_1_3" + ("+VK_QUASAR_performance_hints" if i in (1, 2) else "")
        ext = ET.SubElement(extensions, "extension", name=f"VK_QUASAR_{suffix}", number=str(900001 + i), type="device", author="QUASAR", contact="Quasar experimental local prototype", supported="vulkan", depends=depends)
        req = ET.SubElement(ext, "require")
        ET.SubElement(req, "enum", value="1", name=f"VK_QUASAR_{upper}_SPEC_VERSION")
        ET.SubElement(req, "enum", value=f'"VK_QUASAR_{suffix}"', name=f"VK_QUASAR_{upper}_EXTENSION_NAME")
        ET.SubElement(req, "type", name="VkQuasarSessionIdQUASAR")
        for enum in ENUMS:
            ET.SubElement(req, "type", name=enum)
        for j in struct_groups[i]:
            name, stype, _, _ = STRUCTS[j]
            ET.SubElement(req, "type", name=name)
            ET.SubElement(req, "enum", extends="VkStructureType", value=str(0x7FFF0000 + j), name=f"VK_STRUCTURE_TYPE_{stype}")
        for name, group, _ in COMMANDS:
            if group == i:
                ET.SubElement(req, "command", name=name)
    header += ["#ifdef __cplusplus", "}", "#endif", "#endif"]
    (ROOT / "vulkan_quasar.h").write_text("\n".join(header) + "\n", newline="\n")
    fragments = [types]
    for (name, vals), prefix in zip(ENUMS.items(), PREFIXES):
        block = ET.Element("enums", name=name, type="enum")
        for i, val in enumerate(vals):
            ET.SubElement(block, "enum", value=str(i), name=f"VK_QUASAR_{prefix}_{val}")
        fragments.append(block)
    fragments += [commands, extensions]
    root = ET.Element("registry")
    root.extend(fragments)
    ET.indent(root)
    (ROOT / "quasar-registry.xml").write_text(ET.tostring(root, encoding="unicode") + "\n", newline="\n")

if __name__ == "__main__":
    generate()
