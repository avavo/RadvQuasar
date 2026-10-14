"""Prepare a runtime-only ADPF loader fix over the validated throughput2 parent.
Copyright 2026 Quasar. SPDX-License-Identifier: MIT
"""
import argparse
import difflib
import hashlib
import importlib.util
import json
from pathlib import Path

MODULE = Path(__file__).resolve().parents[1]
PROFILE = MODULE / "radv-integration/magellan-quasar4-throughput3"
PARENT = MODULE / "radv-integration/magellan-quasar4-throughput2/profile.json"
DELTA = "../magellan-quasar4-throughput3/0006-android-adpf-library-loading.patch"
RUNTIME_FILES = {"src/vulkan/runtime/vk_xclipse_adpf.c", "src/vulkan/runtime/vk_quasar_android.c",
                 "src/vulkan/runtime/vk_android_performance_loader.h"}
PARENT_CACHE_BUILD_ID = "82f8f218bd4bb5fff31c9b4a250ab0f9fd8ef72a"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("--verify-only", action="store_true")
    args = parser.parse_args()
    source = args.source.resolve()
    parent = json.loads(PARENT.read_text(encoding="utf-8"))
    spec = importlib.util.spec_from_file_location("replay", MODULE / "scripts/verify-mesa-series.py")
    replay = importlib.util.module_from_spec(spec); spec.loader.exec_module(replay)
    replay.SERIES = parent["series"][:]
    patch_root = MODULE / "radv-integration/mesa-26.3-devel"
    for name, expected in parent["patch_sha256"].items():
        if hashlib.sha256((patch_root / name).read_bytes()).hexdigest() != expected:
            raise ValueError(f"Parent patch changed: {name}")
    if not args.verify_only:
        replay.verify(source)
        changes = {
            "src/vulkan/runtime/vk_xclipse_adpf.c": [
                ('#include "util/u_atomic.h"', '#include "util/u_atomic.h"\n#include "vk_android_performance_loader.h"'),
                ('static void *adpf_library;', 'static void *adpf_library;\nstatic void *adpf_dependency;'),
                ('   void *lib = dlopen("libandroid.so", RTLD_NOW | RTLD_LOCAL);',
                 '   void *lib = vk_android_performance_open(&adpf_dependency);'),
                ('      adpf_log("unavailable: libandroid.so not loadable (%s)", dlerror());',
                 '      adpf_log("unavailable: native Android performance library/dependency not loadable");'),
                ('   adpf_library = lib;',
                 '   adpf_library = lib;\n   if (adpf_dependency)\n      adpf_log("using local Android crypto dependency after loader conflict");'),
                ('   if (adpf_library)\n      dlclose(adpf_library);\n   adpf_library = NULL;',
                 '   vk_android_performance_close(adpf_library, adpf_dependency);\n'
                 '   adpf_library = NULL;\n   adpf_dependency = NULL;'),
            ],
            "src/vulkan/runtime/vk_quasar_android.c": [
                ('#include <sys/syscall.h>', '#include <sys/syscall.h>\n#include "vk_android_performance_loader.h"'),
                ('   void *library;', '   void *library;\n   void *dependency;'),
                ('   a->library = dlopen("libandroid.so", RTLD_NOW | RTLD_LOCAL | RTLD_NODELETE);',
                 '   a->library = vk_android_performance_open(&a->dependency);'),
                ('   if (a->library) dlclose(a->library);',
                 '   vk_android_performance_close(a->library, a->dependency);'),
            ],
        }
        delta = ""
        for name, replacements in changes.items():
            path = source / name; before = path.read_text(encoding="utf-8"); after = before
            for old, new in replacements:
                if after.count(old) != 1:
                    raise ValueError(f"Unexpected parent code: {name}")
                after = after.replace(old, new, 1)
            delta += f"diff --git a/{name} b/{name}\n"
            delta += "".join(difflib.unified_diff(before.splitlines(True), after.splitlines(True), fromfile="a/"+name, tofile="b/"+name))
            path.write_text(after, encoding="utf-8", newline="\n")
        name = "src/vulkan/runtime/vk_android_performance_loader.h"
        header = (PROFILE / "vk_android_performance_loader.h").read_text(encoding="utf-8")
        delta += f"diff --git a/{name} b/{name}\nnew file mode 100644\n"
        delta += "".join(difflib.unified_diff([], header.splitlines(True), fromfile="/dev/null", tofile="b/"+name))
        (source / name).write_text(header, encoding="utf-8", newline="\n")
        (patch_root / DELTA).write_text(delta, encoding="utf-8", newline="\n")
    replay.SERIES.append(DELTA)
    result = replay.verify(source)
    for name, expected in parent["files_lf_sha256"].items():
        if name not in RUNTIME_FILES and result["files_lf_sha256"][name] != expected:
            raise ValueError(f"Runtime candidate changed a shader/GPU input: {name}")
    result.update({"profile": "quasar4-throughput3-adpf-loader", "experimental_abi_version": 1,
        "parent_profile_sha256": hashlib.sha256(PARENT.read_bytes()).hexdigest(),
        "runtime_only_files": sorted(RUNTIME_FILES), "shader_gpu_inputs_vs_parent": "identical",
        "radv_build_id_override": PARENT_CACHE_BUILD_ID, "cache_compatibility": "throughput2; device UUID comparison required",
        "loader_fallback": "observed sqlite/OpenSSL conflict only; RTLD_LOCAL platform dependency",
        "clock_writes": False, "game_fps_gain_measured": False})
    (PROFILE / "profile.json").write_text(json.dumps(result, indent=2)+"\n", encoding="utf-8")
    print(f"quasar4_throughput3_source=PASS patches={len(replay.SERIES)} files={len(result['files_lf_sha256'])} shader_gpu_inputs=identical")


if __name__ == "__main__":
    main()
