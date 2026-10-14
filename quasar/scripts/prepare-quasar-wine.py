"""Generate real QUASAR Windows/Unix Vulkan thunks in Wine 10.0 sources.
Copyright 2026 Quasar. SPDX-License-Identifier: MIT

Uses Wine's generator for handle conversion, feature pNext, command exports,
and Unix-call dispatch. Does not merely add extension names to a whitelist.
"""
import argparse
import hashlib
import json
import os
import re
import subprocess
import sys
import urllib.request
import xml.etree.ElementTree as ET
from pathlib import Path

MODULE = Path(__file__).resolve().parents[1]

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("registry", type=Path)
    parser.add_argument("--proton-reference", type=Path)
    args = parser.parse_args()
    wine_base = "wine-mirror/wine tag wine-10.0"
    if args.proton_reference:
        import shutil
        reference = json.loads((args.proton_reference / "source.json").read_text())
        if reference["commit"] != "3e255b997c306b83745193775bc8e1ef96a00ca7":
            raise ValueError("Unexpected Proton Vulkan reference")
        for name in ("vulkan.c", "vulkan_private.h", "loader.c", "vulkan_loader.h", "make_vulkan", "vk_custom.xml"):
            shutil.copyfile(args.proton_reference / "dlls/winevulkan" / name, args.source / "dlls/winevulkan" / name)
        shutil.copyfile(args.proton_reference / "include/wine/vulkan_driver.h", args.source / "include/wine/vulkan_driver.h")
        args.registry.mkdir(parents=True, exist_ok=True)
        for name in ("vk.xml", "video.xml"):
            shutil.copyfile(args.proton_reference / "dlls/winevulkan" / name, args.registry / name)
        wine_base += "; ValveSoftware/wine Vulkan module " + reference["commit"]
    args.registry.mkdir(parents=True, exist_ok=True)
    for name in ("vk.xml", "video.xml"):
        path = args.registry / name
        if not path.exists():
            url = f"https://raw.githubusercontent.com/KhronosGroup/Vulkan-Headers/v1.4.303/registry/{name}"
            path.write_bytes(urllib.request.urlopen(url, timeout=60).read())
    vk = args.registry / "vk-quasar.xml"
    xml = (args.registry / "vk.xml").read_text(encoding="utf-8")
    private = ET.parse(MODULE / "extensions/quasar-registry.xml").getroot()
    # Wine requires an explicit enum category; Mesa accepts these without it.
    for enum in private.findall("enums"):
        enum.set("type", "enum")
    for tag in ("types", "commands", "extensions"):
        xml = xml.replace(f"</{tag}>", "\n".join(ET.tostring(e, encoding="unicode") for e in private.find(tag)) + f"\n</{tag}>", 1)
    xml = xml.replace("</types>", "</types>\n" + "\n".join(ET.tostring(e, encoding="unicode") for e in private.findall("enums")), 1)
    xml = xml.replace("</tags>", '<tag name="QUASAR" author="Quasar private ABI" contact="Local prototype"/>\n</tags>', 1)
    # Wine 10's TRACE/conversion generator recognizes uint64_t directly but
    # lacks formatting rules for a new numeric basetype. This is ABI-identical
    # to the public SDK's uint64_t typedef; it is deliberately not a handle.
    xml = xml.replace("<type>VkQuasarSessionIdQUASAR</type>", "<type>uint64_t</type>")
    vk.write_text(xml, encoding="utf-8", newline="\n")
    env = os.environ.copy()
    env["XDG_CACHE_HOME"] = str(args.registry.resolve() / "cache")
    subprocess.run([sys.executable, str(args.source.resolve() / "dlls/winevulkan/make_vulkan"),
                    "--xml", str(vk.resolve()), "--video-xml", str((args.registry / "video.xml").resolve())], env=env, check=True)
    generated = ["include/wine/vulkan.h", "include/wine/vulkan_driver.h", "dlls/winevulkan/vulkan_thunks.c",
                 "dlls/winevulkan/vulkan_thunks.h", "dlls/winevulkan/loader_thunks.c", "dlls/winevulkan/loader_thunks.h",
                 "dlls/winevulkan/winevulkan.spec"]
    out = MODULE / "wine-integration/quasar4"
    out.mkdir(parents=True, exist_ok=True)
    registry_version = re.search(r'VK_XML_VERSION\s*=\s*"([^"]+)"', (args.source / "dlls/winevulkan/make_vulkan").read_text()).group(1)
    result = {"wine_source": wine_base, "vulkan_registry": "Vulkan-Headers v" + registry_version + " with Proton additions",
              "private_abi_version": 1, "status": "GENERATED",
              "generated_files_sha256": {p: hashlib.sha256((args.source / p).read_bytes()).hexdigest() for p in generated}}
    (out / "source-profile.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print("quasar4_wine_thunks=GENERATED", flush=True)

if __name__ == "__main__":
    main()
