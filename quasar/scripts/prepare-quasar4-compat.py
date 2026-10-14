"""Combine the pinned Quasar4 driver with the previously tested P0-P3 patches.
Copyright 2026 Quasar. SPDX-License-Identifier: MIT

Only an isolated Quasar4 candidate checkout is modified. Existing release
profiles and binaries are preserved. The combined binary needs its own tests.
"""
import argparse
import difflib
import hashlib
import importlib.util
import json
import subprocess
from pathlib import Path

MODULE = Path(__file__).resolve().parents[1]
PROFILE = MODULE / "radv-integration/magellan-quasar4-compat"
PINNED = {
    "../magellan-940/quasar-magellan.patch": "12f761276eaba809814ff50bb22a379228d186caa3302e2ed56df8cd9a792be5",
    "../magellan-940/format-p01-20261012.patch": "9bdd2e123aaa955640d1bd342b62b65eb5445452c0786da8ae8d9b5fe45f4155",
    "../magellan-940/format-p23-20261012.patch": "406de8edff208810b1f8e1269259935a6e5cf7418ef1b07817df7f9ae47153a5",
}
PATCH_ROOT = MODULE / "radv-integration/mesa-26.3-devel"
QUASAR = "../magellan-quasar-hints/0001-quasar-four-private-extensions.patch"
SERIES = [
    "../magellan-940/quasar-magellan.patch",
    QUASAR,
    "../magellan-quasar4-compat/0002-format-p01-after-quasar4.patch",
    "../magellan-940/format-p23-20261012.patch",
    "../magellan-quasar4-compat/0003-quasar4-default-discovery.patch",
]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("--verify-only", action="store_true")
    args = parser.parse_args()
    source = args.source.resolve()
    spec = importlib.util.spec_from_file_location("replay", MODULE / "scripts/verify-mesa-series.py")
    replay = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(replay)
    for name, expected in PINNED.items():
        if hashlib.sha256((PATCH_ROOT / name).read_bytes()).hexdigest() != expected:
            raise ValueError(f"Pinned input changed: {name}")
    old_profile = json.loads((MODULE / "radv-integration/magellan-quasar-hints/profile.json").read_text())
    if hashlib.sha256((PATCH_ROOT / QUASAR).read_bytes()).hexdigest() != old_profile["patch_sha256"][QUASAR]:
        raise ValueError("Quasar4 patch differs from its validated source profile")

    PROFILE.mkdir(parents=True, exist_ok=True)
    if not args.verify_only:
        replay.SERIES = SERIES[:2]
        replay.verify(source)
        # Both parents declare the same Meson option. Retain the Quasar4
        # declaration and apply every actual P0/P1 driver change unchanged.
        original = (PATCH_ROOT / "../magellan-940/format-p01-20261012.patch").read_text(encoding="utf-8")
        next_diff = original.index("diff --git ", len("diff --git "))
        (PROFILE / "0002-format-p01-after-quasar4.patch").write_text(original[next_diff:], encoding="utf-8", newline="\n")
        for name in SERIES[2:4]:
            patch = str((PATCH_ROOT / name).resolve())
            subprocess.run(["git", "-C", str(source), "apply", "--check", patch], check=True)
            subprocess.run(["git", "-C", str(source), "apply", patch], check=True)
        pdev = source / "src/amd/vulkan/radv_physical_device.c"
        before = pdev.read_text(encoding="utf-8")
        old = '   return option && strcmp(option, "1") == 0;'
        if before.count(old) != 1:
            raise ValueError("Unexpected Quasar4 discovery gate")
        after = before.replace(old, '   /* This package explicitly opts in on Xclipse 940; explicit 0 still disables. */\n   return !option || strcmp(option, "1") == 0;', 1)
        delta = "diff --git a/src/amd/vulkan/radv_physical_device.c b/src/amd/vulkan/radv_physical_device.c\n"
        delta += "".join(difflib.unified_diff(before.splitlines(True), after.splitlines(True),
                                            fromfile="a/src/amd/vulkan/radv_physical_device.c",
                                            tofile="b/src/amd/vulkan/radv_physical_device.c"))
        (PROFILE / "0003-quasar4-default-discovery.patch").write_text(delta, encoding="utf-8", newline="\n")
        pdev.write_text(after, encoding="utf-8", newline="\n")

    replay.SERIES = SERIES
    result = replay.verify(source)
    result.update({
        "profile": "quasar4-compat-p0-p3",
        "experimental_abi_version": 1,
        "parent_format_patches_sha256": PINNED,
        "default_quasar4_discovery": "Xclipse 940 only; env or Android property 0 can disable",
        "p01_adaptation": "Meson option already present; all driver hunks unchanged",
        "pvrtc_driver_support": False,
        "device_validation": "pending for the combined binary",
    })
    (PROFILE / "profile.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(f"quasar4_compat_replay=PASS patches={len(SERIES)} files={len(result['files_lf_sha256'])}")


if __name__ == "__main__":
    main()
