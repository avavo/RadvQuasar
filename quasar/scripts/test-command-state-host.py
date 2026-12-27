#!/usr/bin/env python3
"""Compile the actual RADV state setters against a minimal host state."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--zig", default=os.environ.get("ZIG") or shutil.which("zig"))
parser.add_argument("--cc", default=os.environ.get("CC"))
args = parser.parse_args()
compiler = [args.zig, "cc"] if args.zig else [args.cc or shutil.which("clang") or shutil.which("cc")]
if not compiler[0]:
    parser.error("Install a C compiler or pass --zig")
root = Path(__file__).resolve().parents[2]
source = (root / "mesa/src/amd/vulkan/radv_cmd_buffer.c").read_text(encoding="utf-8")
names = ("line_width", "cull_mode", "front_face", "depth_test_enable",
         "depth_write_enable", "depth_compare_op", "viewport_with_count", "scissor_with_count")
functions = []
for name in names:
    start = source.index("ALWAYS_INLINE static void\nradv_cmd_set_" + name + "(")
    brace = source.index("{", start)
    end, depth = brace + 1, 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    functions.append(source[start:end])
with tempfile.TemporaryDirectory(prefix="quasar-command-state-") as tmp:
    out = Path(tmp)
    (out / "tested_command_state.inc").write_text("\n\n".join(functions), encoding="utf-8")
    binary = out / ("command-state.exe" if os.name == "nt" else "command-state")
    subprocess.run(compiler + ["-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
                   "-I" + str(out), str(root / "quasar/tests/command-state-host.c"), "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
print("command_state=PASS")
