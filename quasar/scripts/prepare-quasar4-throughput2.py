"""Prepare the separate throughput2 candidate with default ALU delay hints.
Copyright 2026 Quasar. SPDX-License-Identifier: MIT
"""
import argparse
import difflib
import hashlib
import importlib.util
import json
from pathlib import Path

MODULE = Path(__file__).resolve().parents[1]
PROFILE = MODULE / "radv-integration/magellan-quasar4-throughput2"
PARENT = MODULE / "radv-integration/magellan-quasar4-throughput/profile.json"
DELTA = "../magellan-quasar4-throughput2/0005-default-alu-delay-hints.patch"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("--verify-only", action="store_true")
    args = parser.parse_args()
    source = args.source.resolve()
    parent = json.loads(PARENT.read_text(encoding="utf-8"))
    spec = importlib.util.spec_from_file_location("replay", MODULE / "scripts/verify-mesa-series.py")
    replay = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(replay)
    replay.SERIES = parent["series"][:]
    patch_root = MODULE / "radv-integration/mesa-26.3-devel"
    for name, expected in parent["patch_sha256"].items():
        if hashlib.sha256((patch_root / name).read_bytes()).hexdigest() != expected:
            raise ValueError(f"Parent patch changed: {name}")
    PROFILE.mkdir(parents=True, exist_ok=True)
    if not args.verify_only:
        replay.verify(source)
        changes = {
            "src/amd/vulkan/radv_shader.c": [
                ('      cached = v > 0;\n      fprintf(stderr, "radv: Xclipse s_delay_alu=',
                 '      /* Candidate default; explicit env/property 0 retains the legacy compiler policy. */\n'
                 '      cached = v != 0;\n      fprintf(stderr, "radv: Xclipse s_delay_alu='),
            ],
            "src/amd/vulkan/radv_physical_device.c": [
                ('   if (pdev->info.pci_id == 0x73a0)\n      radv_xclipse_hash_knobs(&ctx);',
                 '   if (pdev->info.pci_id == 0x73a0) {\n'
                 '      /* Default code generation changed. Keep this separate even when\n'
                 '       * RADV_BUILD_ID_OVERRIDE pins the build identity across candidates. */\n'
                 '      static const char policy[] = "quasar940-alu-delay-default-v1";\n'
                 '      _mesa_blake3_update(&ctx, policy, sizeof(policy));\n'
                 '      radv_xclipse_hash_knobs(&ctx);\n'
                 '   }'),
            ],
        }
        delta = ""
        for name, replacements in changes.items():
            path = source / name
            before = path.read_text(encoding="utf-8")
            after = before
            for old, new in replacements:
                if after.count(old) != 1:
                    raise ValueError(f"Unexpected parent: {name}")
                after = after.replace(old, new, 1)
            delta += f"diff --git a/{name} b/{name}\n"
            delta += "".join(difflib.unified_diff(before.splitlines(True), after.splitlines(True),
                fromfile="a/" + name, tofile="b/" + name))
            path.write_text(after, encoding="utf-8", newline="\n")
        (patch_root / DELTA).write_text(delta, encoding="utf-8", newline="\n")
    replay.SERIES.append(DELTA)
    result = replay.verify(source)
    result.update({"profile": "quasar4-throughput2-alu-candidate", "experimental_abi_version": 1,
        "parent_profile_sha256": hashlib.sha256(PARENT.read_bytes()).hexdigest(),
        "default_hang_workaround": "TS boundary drain (2)", "default_cbflush": "meta draws",
        "default_alu_delay": True, "compute_wave_size": "unchanged", "pixel_wave_size": "unchanged",
        "cache_policy": "new default code-generation identity; old cache entries remain",
        "legacy_alu_override": "RADV_XCLIPSE_DELAY_ALU=0", "game_fps_gain_measured": False})
    (PROFILE / "profile.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(f"quasar4_throughput2_source=PASS patches={len(replay.SERIES)} files={len(result['files_lf_sha256'])}")


if __name__ == "__main__":
    main()
