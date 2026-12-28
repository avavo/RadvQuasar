#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Test the production BO mapping rollback with an injected VA ioctl."""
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
source = (root / "mesa/src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c").read_text(encoding="utf-8")
start = source.index("static void\nradv_amdgpu_bo_unmap_va(")
brace = source.index("{", start)
end, depth = brace + 1, 1
while depth:
    depth += (source[end] == "{") - (source[end] == "}")
    end += 1
create_start = source.index("static VkResult\nradv_amdgpu_winsys_bo_create(", end)
create_end = source.index("\nstatic void *\nradv_amdgpu_winsys_bo_map(", create_start)
create = source[create_start:create_end]
assert create.count("goto error_unmap_va;") == 3
assert create.count("radv_amdgpu_bo_unmap_va(") == 1
destroy_start = source.index("static void\nradv_amdgpu_winsys_bo_destroy(")
destroy_end = source.index("static VkResult\nradv_amdgpu_init_null_prt_bo(", destroy_start)
destroy = source[destroy_start:destroy_end]
assert destroy.count("radv_amdgpu_bo_unmap_va(") == 1
assert "bo->base.size, true," in destroy
assert create.index("quasar_memory_track(size, true)") > create.index("goto error_unmap_va;", create.index("radv_amdgpu_global_bo_list_add"))
with tempfile.TemporaryDirectory(prefix="quasar-bo-rollback-") as tmp:
    out = Path(tmp)
    (out / "tested_bo_rollback.inc").write_text(source[start:end], encoding="utf-8")
    binary = out / ("bo-rollback.exe" if os.name == "nt" else "bo-rollback")
    subprocess.run(compiler + ["-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", "-I" + str(out),
                              str(root / "quasar/tests/bo-va-rollback-host.c"), "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
print("bo_va_rollback=PASS")
