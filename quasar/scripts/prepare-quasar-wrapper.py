"""Add the private QUASAR ABI to a pinned native Vulkan Wrapper checkout.
Copyright 2026 Quasar. SPDX-License-Identifier: MIT

The Wrapper's generated trampolines unwrap VkDevice/VkQueue, forwarding the
ten commands to the real ICD. Its generated feature table queries the ICD;
extension discovery remains conditional on the ICD advertising support.
"""
import argparse
import hashlib
import json
import subprocess
import xml.etree.ElementTree as ET
import zipfile
from pathlib import Path

MODULE = Path(__file__).resolve().parents[1]
BASE = "b8663654f7eacad900d2a23958422c64878fdf79"

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("--archive", action="store_true", help="Source came from the pinned GitHub commit archive")
    parser.add_argument("--refresh", action="store_true", help="Re-create the patch against the pinned archive baseline")
    args = parser.parse_args()
    source = args.source.resolve()
    if not args.archive:
        commit = subprocess.check_output(["git", "-C", str(source), "rev-parse", "HEAD"], text=True).strip()
        if commit != BASE:
            raise ValueError(f"Unexpected Wrapper base: {commit}")
    paths = ["include/vulkan/vulkan_core.h", "src/vulkan/registry/vk.xml", "include/vulkan/vulkan_quasar.h", "src/vulkan/wrapper/wrapper_device.c", "src/vulkan/wrapper/wrapper_instance.c"]
    originals = {p: (source / p).read_bytes() if (source / p).exists() else None for p in paths}
    if args.refresh:
        archive = source.parent / "wrapper-quasar4-b8663654-source.zip"
        if hashlib.sha256(archive.read_bytes()).hexdigest() != "14a8774013e47ba1aa9fa94454f7fc0ef6e3214039a8d8a6af62329ef085d9f3":
            raise ValueError("Unexpected source archive")
        with zipfile.ZipFile(archive) as z:
            for path in paths:
                key = "gamenative-wrapper-" + BASE + "/" + path
                originals[path] = z.read(key) if key in z.namelist() else None
                if originals[path] is not None:
                    (source / path).write_bytes(originals[path])
    xml = (source / paths[1]).read_text(encoding="utf-8")
    if "VK_QUASAR_performance_hints" in xml:
        raise ValueError("Wrapper already prepared")
    registry = ET.parse(MODULE / "extensions/quasar-registry.xml").getroot()
    for tag in ("types", "commands", "extensions"):
        payload = "\n".join(ET.tostring(e, encoding="unicode") for e in registry.find(tag))
        xml = xml.replace(f"</{tag}>", f"<!-- QUASAR private experimental ABI v1 -->\n{payload}\n</{tag}>", 1)
    enums = "\n".join(ET.tostring(e, encoding="unicode") for e in registry.findall("enums"))
    xml = xml.replace("</types>", "</types>\n" + enums, 1)
    xml = xml.replace("</tags>", '<tag name="QUASAR" author="Quasar private prototype" contact="Local ABI v1"/>\n</tags>', 1)
    (source / paths[1]).write_text(xml, encoding="utf-8", newline="\n")
    header = (source / paths[0]).read_text(encoding="utf-8")
    header += '\n/* Private experimental QUASAR ABI, no Khronos allocation. */\n#include "vulkan_quasar.h"\n'
    (source / paths[0]).write_text(header, encoding="utf-8", newline="\n")
    private_header = (MODULE / "extensions/vulkan_quasar.h").read_text(encoding="utf-8")
    # Mesa's enum-string generator emits the registry's usual MAX_ENUM case.
    # These sentinels do not add valid hint values or change the private ABI.
    for name in ("BACKEND_OWNERSHIP", "BOTTLENECK", "ENERGY_GOAL", "EXECUTION_GOAL", "FEEDBACK_STATUS", "PERFORMANCE_PREFERENCE"):
        private_header += f"\n#define VK_QUASAR_{name}_QUASAR_MAX_ENUM 0x7fffffff\n"
    (source / paths[2]).write_text(private_header, encoding="utf-8", newline="\n")
    # QueueSubmit2 copies each complete VkSubmitInfo2, preserving the original
    # pNext. QUASAR submit records only contain numeric IDs and scalar fields.
    queue_source = (source / "src/vulkan/wrapper/wrapper_device.c").read_text(encoding="utf-8")
    if "wrapper_submits[i] = pSubmits[i];" not in queue_source:
        raise ValueError("Expected QueueSubmit2 metadata-preservation path missing")
    # The legacy 'safe create' path retries unsupported features with an empty
    # pNext. Explicit private requests must retain their validation result.
    fallback = "if (wrapper_safe_create_device)"
    if fallback not in queue_source:
        raise ValueError("Expected safe-create fallback anchor missing")
    quasar = " || ".join("device->vk.enabled_extensions.QUASAR_" + e for e in ("performance_hints", "execution_hints", "frame_control", "performance_telemetry"))
    queue_source = queue_source.replace(fallback, "if (wrapper_safe_create_device && !(" + quasar + "))", 1)
    (source / paths[3]).write_text(queue_source, encoding="utf-8", newline="\n")
    instance_source = (source / paths[4]).read_text(encoding="utf-8")
    anchor = "static void *get_vulkan_handle() \n{"
    if anchor not in instance_source:
        raise ValueError("Expected loader initialization anchor missing")
    instance_source = instance_source.replace(anchor, anchor + '\n   /* Selecting this experimental Wrapper opts into the matching private ICD API. */\n   if (!getenv("RADV_QUASAR_EXPERIMENTAL_EXTENSIONS"))\n      setenv("RADV_QUASAR_EXPERIMENTAL_EXTENSIONS", "1", 0);', 1)
    (source / paths[4]).write_text(instance_source, encoding="utf-8", newline="\n")
    out = MODULE / "wrapper-integration/quasar4"
    out.mkdir(parents=True, exist_ok=True)
    import difflib
    delta = []
    for path in paths:
        old = originals[path].decode("utf-8").replace("\r\n", "\n") if originals[path] is not None else ""
        new = (source / path).read_text(encoding="utf-8")
        delta.append(f"diff --git a/{path} b/{path}\n")
        if originals[path] is None:
            delta.append("new file mode 100644\n")
        delta.extend(difflib.unified_diff(old.splitlines(True), new.splitlines(True),
                     fromfile=f"a/{path}" if old else "/dev/null", tofile=f"b/{path}"))
    patch = "".join(delta).encode()
    (out / "0001-quasar4-private-api.patch").write_bytes(patch)
    manifest = {"base": BASE, "private_abi_version": 1, "status": "PREPARED",
                "patch_sha256": hashlib.sha256(patch).hexdigest(),
                "files_lf_sha256": {p: hashlib.sha256((source / p).read_bytes().replace(b"\r\n", b"\n")).hexdigest() for p in paths},
                "forwarding": "generated device/queue trampolines, underlying ICD sessions; no duplicate controller"}
    (out / "source-profile.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    print("quasar4_wrapper_source=PREPARED", manifest["patch_sha256"])

if __name__ == "__main__":
    main()
