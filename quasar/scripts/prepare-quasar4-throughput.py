"""Replay the compat parent and prepare the Xclipse 940 throughput candidate.
Copyright 2026 Quasar. SPDX-License-Identifier: MIT
"""
import argparse
import difflib
import hashlib
import importlib.util
import json
from pathlib import Path

MODULE = Path(__file__).resolve().parents[1]
PROFILE = MODULE / "radv-integration/magellan-quasar4-throughput"
PARENT = MODULE / "radv-integration/magellan-quasar4-compat/profile.json"
DELTA = "../magellan-quasar4-throughput/0004-boundary-drain-meta-flush.patch"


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
        path = source / "src/amd/vulkan/radv_cmd_buffer.c"
        before = path.read_text(encoding="utf-8")
        replacements = [
            (' *   RADV_XCLIPSE_HANG_WA=1 (default on the 940): the validated syncshaders behaviour, 940 only.\n'
             ' *   RADV_XCLIPSE_HANG_WA=2: only drain VS/PS/CS right before each CB/DB timestamp flush. Much\n'
             ' *                           cheaper; NOT validated yet, kept to test as the optimisation.',
             ' *   RADV_XCLIPSE_HANG_WA=1: legacy drain after every draw/dispatch, retained as an override.\n'
             ' *   RADV_XCLIPSE_HANG_WA=2 (candidate default on the 940): drain VS/PS/CS before CB/DB\n'
             ' *                           timestamp flushes. Device probes pass; game validation pending.'),
            ('         v = RADV_XCLIPSE_HANG_WA_DRAW;', '         v = RADV_XCLIPSE_HANG_WA_TS;'),
            (' * by draw. Default unchanged until a game run validates `meta`.',
             ' * by draw. This candidate defaults to `meta`; game validation remains pending.'),
            (' *     all  (default) after every draw, as before\n'
             ' *     meta           only after RADV\'s internal draws (clears, blits, resolves), as the Samsung stream',
             ' *     all            legacy policy after every draw\n'
             ' *     meta (default) only after RADV\'s internal draws (clears, blits, resolves)'),
            ('      int v = XCLIPSE_CBFLUSH_ALL;', '      int v = XCLIPSE_CBFLUSH_META;'),
            ('         else if (!strcmp(e, "off") || !strcmp(e, "0"))\n'
             '            v = XCLIPSE_CBFLUSH_OFF;',
             '         else if (!strcmp(e, "off") || !strcmp(e, "0"))\n'
             '            v = XCLIPSE_CBFLUSH_OFF;\n'
             '         else\n'
             '            v = XCLIPSE_CBFLUSH_ALL; /* all/2 and unknown explicit values stay conservative. */'),
            ('   /* The Samsung M2 stream flushes CB metadata and pixel data after its clear\n'
             '    * draw before programming the application draw.  Keep the bring-up path\n'
             '    * conservative until the exact meta-draw boundary is modeled. */',
             '   /* Preserve CB metadata/pixel flushes after internal meta draws. Application\n'
             '    * draw dependencies still use the normal Vulkan cache-flush/barrier paths;\n'
             '    * RADV_XCLIPSE_CBFLUSH=all retains the legacy per-draw workaround. */'),
        ]
        after = before
        for old, new in replacements:
            if after.count(old) != 1:
                raise ValueError(f"Unexpected parent code: {old[:90]}")
            after = after.replace(old, new, 1)
        delta = "diff --git a/src/amd/vulkan/radv_cmd_buffer.c b/src/amd/vulkan/radv_cmd_buffer.c\n"
        delta += "".join(difflib.unified_diff(before.splitlines(True), after.splitlines(True),
                    fromfile="a/src/amd/vulkan/radv_cmd_buffer.c", tofile="b/src/amd/vulkan/radv_cmd_buffer.c"))
        (patch_root / DELTA).write_text(delta, encoding="utf-8", newline="\n")
        path.write_text(after, encoding="utf-8", newline="\n")
    replay.SERIES.append(DELTA)
    result = replay.verify(source)
    result.update({"profile": "quasar4-compat-throughput-candidate", "experimental_abi_version": 1,
        "parent_profile_sha256": hashlib.sha256(PARENT.read_bytes()).hexdigest(),
        "default_hang_workaround": "Xclipse940: TS boundary drain, mode 2",
        "default_cbflush": "Xclipse940: internal meta draws; Vulkan barriers retained",
        "legacy_override": "RADV_XCLIPSE_HANG_WA=1 RADV_XCLIPSE_CBFLUSH=all",
        "direct_frequency_control": False, "game_validation": "pending"})
    (PROFILE / "profile.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(f"quasar4_throughput_source=PASS patches={len(replay.SERIES)} files={len(result['files_lf_sha256'])}")


if __name__ == "__main__":
    main()
