#!/usr/bin/env python3
"""Run the Xclipse policy and extracted command-packet tests on the host."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

parser = argparse.ArgumentParser(description=__doc__)
compilers = parser.add_mutually_exclusive_group()
compilers.add_argument("--zig", default=os.environ.get("ZIG") or shutil.which("zig"))
compilers.add_argument("--cc", default=os.environ.get("CC"))
args = parser.parse_args()
compiler = [args.zig, "cc"] if args.zig else [args.cc or shutil.which("clang") or shutil.which("cc")]
if not compiler[0]:
    parser.error("Install Zig or a C compiler, or pass --zig or --cc")
root = Path(__file__).resolve().parents[2]
source = root / "mesa/src/amd/vulkan/radv_cmd_buffer.c"
text = source.read_text(encoding="utf-8")
start = text.index("static void\nradv_emit_indirect_taskmesh_draw_packets(")
brace = text.index("{", start)
end, depth = brace + 1, 1
while depth:
    depth += (text[end] == "{") - (text[end] == "}")
    end += 1
query_text = (root / "mesa/src/amd/vulkan/radv_query.c").read_text(encoding="utf-8")
query_start = query_text.index("static enum ac_barrier_flags\nget_query_flush_bits(")
query_end = query_text.index("\n}", query_start) + 2
with tempfile.TemporaryDirectory(prefix="quasar-xclipse-test-") as temp:
    out = Path(temp)
    (out / "tested_taskmesh_count.inc").write_text(text[start:end] + "\n", encoding="utf-8")
    (out / "tested_query_sync.inc").write_text(query_text[query_start:query_end] + "\n", encoding="utf-8")
    for name in ("xclipse-a56-policy-host", "taskmesh-count-guard-host", "zpp-model-policy-host",
                 "vrs-model-policy-host", "render-regressions-host", "bc6h-view-policy-host", "query-sync-host",
                 "taskmesh-batch-host", "port-contract-host"):
        binary = out / (name + (".exe" if os.name == "nt" else ""))
        subprocess.run(compiler + ["-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
                        "-I" + str(root / "quasar/include"), "-I" + str(root / "mesa/include"), "-I" + str(out),
                        str(root / "quasar/tests" / (name + ".c")), "-o", str(binary)], check=True)
        subprocess.run([str(binary)], check=True)
