"""Prepare the isolated MAGELLAN + private QUASAR candidate, never the active checkout.
Copyright 2026 Quasar. SPDX-License-Identifier: MIT
"""
import argparse
import hashlib
import importlib.util
import subprocess
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

MODULE = Path(__file__).resolve().parents[1]
API = MODULE / "extensions"
PINNED_MAGELLAN_SHA256 = "12f761276eaba809814ff50bb22a379228d186caa3302e2ed56df8cd9a792be5"
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("source", type=Path)
parser.add_argument("--refresh-runtime", action="store_true")
args = parser.parse_args()
source = args.source.resolve()
candidate = MODULE / "radv-integration/magellan-quasar-hints"
candidate.mkdir(exist_ok=True)
subprocess.run([sys.executable, str(API / "generate_quasar_api.py")], check=True)

def read(path): return (source / path).read_text(encoding="utf-8")
def write(path, data):
    p = source / path
    p.parent.mkdir(parents=True, exist_ok=True)
    if p.exists() and p.read_text(encoding="utf-8") == data:
        return
    p.write_text(data, encoding="utf-8", newline="\n")
def replace(path, old, new, count=1):
    data = read(path)
    if data.count(old) != count:
        raise ValueError(f"Unexpected integration anchor in {path}: {old!r}")
    write(path, data.replace(old, new))

if not args.refresh_runtime:
    if "VK_QUASAR_performance_hints" in read("src/vulkan/registry/vk.xml"):
        raise ValueError("Already prepared; use --refresh-runtime for private runtime changes")
    # Ensure source matches the existing profile before taking the delta baseline.
    spec = importlib.util.spec_from_file_location("replay", MODULE / "scripts/verify-mesa-series.py")
    replay = importlib.util.module_from_spec(spec); spec.loader.exec_module(replay)
    # This candidate pins the consolidated baseline tested on 2026-10-12.
    # Later active MAGELLAN deltas are independent work, not implicit inputs.
    replay.SERIES = ["../magellan-940/quasar-magellan.patch"]
    if hashlib.sha256((MODULE / "radv-integration/magellan-940/quasar-magellan.patch").read_bytes()).hexdigest() != PINNED_MAGELLAN_SHA256:
        raise ValueError("Pinned MAGELLAN baseline changed")
    baseline = replay.verify(source)
    subprocess.run(["git", "-C", str(source), "add", "--", *baseline["files_lf_sha256"]], check=True)
    registry = ET.parse(API / "quasar-registry.xml").getroot()
    xml = read("src/vulkan/registry/vk.xml")
    for tag in ("types", "commands", "extensions"):
        block = registry.find(tag)
        payload = "\n".join(ET.tostring(child, encoding="unicode") for child in block)
        xml = xml.replace(f"</{tag}>", f"<!-- QUASAR private prototype; no Khronos allocations. -->\n{payload}\n</{tag}>", 1)
    enum_blocks = "\n".join(ET.tostring(e, encoding="unicode") for e in registry.findall("enums"))
    xml = xml.replace("<commands>", enum_blocks + "\n<commands>", 1)
    xml = xml.replace("</tags>", '<tag name="QUASAR" author="Quasar private experimental ABI" contact="Local prototype"/>\n</tags>', 1)
    write("src/vulkan/registry/vk.xml", xml)
    header = read("include/vulkan/vulkan_core.h")
    header += '\n/* Quasar private experimental extension declarations. */\n#include "vulkan_quasar.h"\n'
    write("include/vulkan/vulkan_core.h", header)
    replace("src/vulkan/runtime/meson.build", "vulkan_lite_runtime_files = files(\n", "vulkan_lite_runtime_files = files(\n  'vk_quasar.c',\n  'vk_quasar_policy.c',\n  'vk_quasar_android.c',\n")
    replace("src/vulkan/runtime/vk_device.h", "   bool xclipse_adpf;", "   bool xclipse_adpf;\n   struct vk_quasar *quasar;")
    replace("src/vulkan/runtime/vk_device.c", '#include "vk_device.h"', '#include "vk_device.h"\n#include "vk_quasar.h"')
    replace("src/vulkan/runtime/vk_device.c", "   device->debug_output = stdout;\n\n   return VK_SUCCESS;", "   device->debug_output = stdout;\n\n   result = vk_quasar_device_init(device);\n   if (result != VK_SUCCESS)\n      vk_device_finish(device);\n   return result;")
    replace("src/vulkan/runtime/vk_device.c", "vk_device_finish(struct vk_device *device)\n{", "vk_device_finish(struct vk_device *device)\n{\n   vk_quasar_device_finish(device);")
    replace("src/vulkan/runtime/vk_queue.h", "   struct vk_object_base base;", "   struct vk_object_base base;\n   VkQuasarPerformancePreferenceQUASAR quasar_preference;\n   VkExecutionHintInfoQUASAR quasar_execution;")
    replace("src/vulkan/runtime/vk_queue.c", '#include "vk_queue.h"', '#include "vk_queue.h"\n#include "vk_quasar.h"')
    replace("src/vulkan/runtime/vk_queue.c", "   vk_object_base_init(device, &queue->base, VK_OBJECT_TYPE_QUEUE);", "   vk_object_base_init(device, &queue->base, VK_OBJECT_TYPE_QUEUE);\n   queue->quasar_preference = VK_QUASAR_PERFORMANCE_INHERIT;\n   queue->quasar_execution = (VkExecutionHintInfoQUASAR){ .sType = VK_STRUCTURE_TYPE_EXECUTION_HINT_INFO_QUASAR };")
    qtext = read("src/vulkan/runtime/vk_queue.c")
    begin = qtext.index("vk_common_QueueSubmit2(VkQueue")
    end = qtext.index("vk_common_QueueBindSparse", begin)
    part = qtext[begin:end]
    anchor = "   /* Frame boundary under a layered WSI"
    part = part.replace(anchor, "   struct vk_quasar_submit_snapshot *quasar_snapshot = NULL;\n   result = vk_quasar_prepare_submits(queue, submitCount, pSubmits, &quasar_snapshot);\n   if (result != VK_SUCCESS)\n      return result;\n\n" + anchor, 1)
    part = part.replace("      if (unlikely(result != VK_SUCCESS))\n         return result;", "      if (unlikely(result != VK_SUCCESS)) {\n         vk_quasar_discard_submits(quasar_snapshot);\n         return result;\n      }")
    ending = part.rindex("   return VK_SUCCESS;")
    part = part[:ending] + "   vk_quasar_commit_submits(queue, submitCount, quasar_snapshot);\n   vk_quasar_discard_submits(quasar_snapshot);\n" + part[ending:]
    write("src/vulkan/runtime/vk_queue.c", qtext[:begin] + part + qtext[end:])
    replace("src/vulkan/runtime/vk_xclipse_adpf.h", "void vk_xclipse_adpf_release(void);", "void vk_xclipse_adpf_release(void);\n/* Explicit sessions take ownership; inferred session resumes on a fresh device lifecycle. */\nvoid vk_xclipse_adpf_disable_inferred(void);")
    adpf = read("src/vulkan/runtime/vk_xclipse_adpf.c")
    marker = "\n#else /* !__ANDROID__ */"
    shutdown = '''
void
vk_xclipse_adpf_disable_inferred(void)
{
   pthread_mutex_lock(&adpf_mtx);
   p_atomic_set(&adpf_state, ADPF_OFF);
   adpf_worker_stop = true;
   pthread_cond_broadcast(&adpf_cond);
   if (adpf_session) {
      adpf.close_session(adpf_session);
      adpf_session = NULL;
   }
   pthread_mutex_unlock(&adpf_mtx);
}
'''
    adpf = adpf.replace(marker, shutdown + marker)
    adpf += "\n#ifndef __ANDROID__\nvoid vk_xclipse_adpf_disable_inferred(void) {}\n#endif\n"
    write("src/vulkan/runtime/vk_xclipse_adpf.c", adpf)
    pdev = "src/amd/vulkan/radv_physical_device.c"
    gate = '''static bool
radv_quasar_extensions_enabled(const struct radv_physical_device *pdev)
{
   if (pdev->info.xclipse_model != AC_XCLIPSE_940)
      return false;
   const char *option = getenv("RADV_QUASAR_EXPERIMENTAL_EXTENSIONS");
#ifdef __ANDROID__
   char value[PROP_VALUE_MAX];
   if (!option && __system_property_get("debug.radv_quasar_extensions", value) > 0)
      return strcmp(value, "1") == 0;
#endif
   return option && strcmp(option, "1") == 0;
}

'''
    replace(pdev, "static void\nradv_physical_device_get_supported_extensions", gate + "static void\nradv_physical_device_get_supported_extensions")
    # Extension discovery, supported features, properties all share the same gate.
    replace(pdev, "      .SEC_throttle_hint = pdev->info.xclipse_model == AC_XCLIPSE_940,", "      .SEC_throttle_hint = pdev->info.xclipse_model == AC_XCLIPSE_940,\n" + "\n".join(f"      .QUASAR_{suffix} = radv_quasar_extensions_enabled(pdev)," for suffix in ("performance_hints", "execution_hints", "frame_control", "performance_telemetry")))
    replace(pdev, "   *features = (struct vk_features){", "   *features = (struct vk_features){\n" + "\n".join(f"      .{field} = radv_quasar_extensions_enabled(pdev)," for field in ("quasarPerformanceHints", "quasarExecutionHints", "quasarFrameControl", "quasarFramePacingAdvice", "quasarPerformanceTelemetry")))
    replace(pdev, "   pdev->vk.properties = (struct vk_properties){", '''   pdev->vk.properties = (struct vk_properties){
      .quasarAbiVersion = radv_quasar_extensions_enabled(pdev) ? 1 : 0,
      .quasarMaxSessions = 16,
      .quasarMaxFramesPerSession = 64,
      .quasarMaxSessionThreads = 8,
      .quasarMaxWorkDurationNs = 2000000000ull,
      .quasarSupportedTelemetryMask = VK_QUASAR_TELEMETRY_POLICY_BIT | VK_QUASAR_TELEMETRY_COUNTERS_BIT |
                                      VK_QUASAR_TELEMETRY_WORK_REPORT_BIT | VK_QUASAR_TELEMETRY_THERMAL_STATUS_BIT,
      .quasarDirectFrequencyControl = false,
      .quasarPresentationControl = false,''')
    # The prior consolidated profile omitted this option required by its Meson file.
    if "quasar-source-dir" not in read("meson.options"):
        write("meson.options", read("meson.options") + "\noption('quasar-source-dir', type : 'string', value : '', description : 'Optional Quasar compute module source directory')\n")

for name in ("vk_quasar.c", "vk_quasar.h", "vk_quasar_policy.c", "vk_quasar_policy.h", "vk_quasar_android.c", "vk_quasar_android.h"):
    write("src/vulkan/runtime/" + name, (API / name).read_text(encoding="utf-8"))
write("include/vulkan/vulkan_quasar.h", (API / "vulkan_quasar.h").read_text(encoding="utf-8"))
if args.refresh_runtime:
    queue_text = read("src/vulkan/runtime/vk_queue.c")
    if "vk_quasar_validate_submits(queue" in queue_text:
        begin = queue_text.index("vk_common_QueueSubmit2(VkQueue")
        end = queue_text.index("vk_common_QueueBindSparse", begin)
        part = queue_text[begin:end]
        part = part.replace("   result = vk_quasar_validate_submits(queue, submitCount, pSubmits);", "   struct vk_quasar_submit_snapshot *quasar_snapshot = NULL;\n   result = vk_quasar_prepare_submits(queue, submitCount, pSubmits, &quasar_snapshot);")
        part = part.replace("      if (unlikely(result != VK_SUCCESS))\n         return result;", "      if (unlikely(result != VK_SUCCESS)) {\n         vk_quasar_discard_submits(quasar_snapshot);\n         return result;\n      }")
        part = part.replace("   vk_quasar_record_submits(queue, submitCount, pSubmits);", "   vk_quasar_commit_submits(queue, submitCount, quasar_snapshot);\n   vk_quasar_discard_submits(quasar_snapshot);")
        write("src/vulkan/runtime/vk_queue.c", queue_text[:begin] + part + queue_text[end:])
    device_text = read("src/vulkan/runtime/vk_device.c")
    if "   return vk_quasar_device_init(device);" in device_text:
        write("src/vulkan/runtime/vk_device.c", device_text.replace("   return vk_quasar_device_init(device);", "   result = vk_quasar_device_init(device);\n   if (result != VK_SUCCESS)\n      vk_device_finish(device);\n   return result;"))
    # Re-render the registry from the staged MAGELLAN baseline, avoiding drift
    # between a refreshed header and command/structure generator inputs.
    xml = subprocess.check_output(["git", "-C", str(source), "show", ":src/vulkan/registry/vk.xml"]).decode("utf-8")
    registry = ET.parse(API / "quasar-registry.xml").getroot()
    for tag in ("types", "commands", "extensions"):
        payload = "\n".join(ET.tostring(child, encoding="unicode") for child in registry.find(tag))
        xml = xml.replace(f"</{tag}>", f"<!-- QUASAR private prototype; no Khronos allocations. -->\n{payload}\n</{tag}>", 1)
    enum_blocks = "\n".join(ET.tostring(e, encoding="unicode") for e in registry.findall("enums"))
    xml = xml.replace("<commands>", enum_blocks + "\n<commands>", 1)
    xml = xml.replace("</tags>", '<tag name="QUASAR" author="Quasar private experimental ABI" contact="Local prototype"/>\n</tags>', 1)
    write("src/vulkan/registry/vk.xml", xml)
if ".quasarTimeDomain" not in read("src/amd/vulkan/radv_physical_device.c"):
    replace("src/amd/vulkan/radv_physical_device.c", "      .quasarPresentationControl = false,", "      .quasarPresentationControl = false,\n      .quasarTimeDomain = VK_TIME_DOMAIN_CLOCK_MONOTONIC_KHR,")
# Include all new inputs in the delta, without committing the isolated worktree.
subprocess.run(["git", "-C", str(source), "add", "-N", "--", "src/vulkan/runtime", "include/vulkan/vulkan_quasar.h"], check=True)
patch = subprocess.check_output(["git", "-C", str(source), "diff", "--no-ext-diff", "--", "src", "include", "meson.options"])
(candidate / "0001-quasar-four-private-extensions.patch").write_bytes(patch)
print(f"candidate_delta=GENERATED sha256={hashlib.sha256(patch).hexdigest()}")
