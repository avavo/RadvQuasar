#!/usr/bin/env python3
"""Exercise RADV shader-arena allocation and split failures on the host."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--zig", default=os.environ.get("ZIG") or shutil.which("zig"))
parser.add_argument("--cc", default=os.environ.get("CC"))
parser.add_argument("--source", type=Path, help="Test a different RADV shader source")
args = parser.parse_args()
compiler = [args.zig, "cc"] if args.zig else [args.cc or shutil.which("clang") or shutil.which("cc")]
if not compiler[0]:
    parser.error("Install a C compiler or pass --zig")
root = Path(__file__).resolve().parents[2]
source = (args.source or root / "mesa/src/amd/vulkan/radv_shader.c").read_text(encoding="utf-8")

def extract(marker):
    start = source.index(marker)
    brace = source.index("{", start)
    end, depth = brace + 1, 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[start:end]

functions = [
    extract("static union radv_shader_arena_block *\ninsert_block("),
    extract("union radv_shader_arena_block *\nradv_alloc_shader_memory("),
]
with tempfile.TemporaryDirectory(prefix="quasar-shader-arena-") as tmp:
    out = Path(tmp)
    (out / "tested_shader_arena.inc").write_text("\n\n".join(functions), encoding="utf-8")
    binary = out / ("shader-arena.exe" if os.name == "nt" else "shader-arena")
    subprocess.run(compiler + ["-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", "-I" + str(out),
                    str(root / "quasar/tests/shader-arena-oom-host.c"), "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
print("shader_arena_oom=PASS")
