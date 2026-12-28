#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Exercise the production DMA-BUF import failure branch with injected errors."""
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
source = (root / "mesa/src/amd/vulkan/radv_device_memory.c").read_text(encoding="utf-8")
start = source.index("      assert(import_info->handleType", source.index("   } else if (import_info) {"))
end = source.index("   } else if (mem->vk.host_ptr) {", start)
branch = source[start:end]
assert "radv_bo_destroy(" not in branch
assert "if (!device->ws->buffer_get_metadata(" in branch
fail = source[source.index("\nfail:\n", end):source.index("\nVKAPI_ATTR VkResult", end)]
assert fail.count("radv_free_memory(device, pAllocator, mem);") == 1
free = source[source.index("radv_free_memory(struct radv_device *device"):source.index("VkResult\nradv_alloc_memory(")]
assert free.count("radv_bo_destroy(device, &mem->vk.base, mem->bo);") == 1

android = (root / "mesa/src/amd/vulkan/radv_android.c").read_text(encoding="utf-8")
ahb = android[android.index("radv_import_ahb_memory(struct radv_device *device"):android.index("\nbool\nradv_android_gralloc_supports_format")]
assert "radv_bo_destroy(" not in ahb
assert "result = radv_import_ahb_memory(device, mem, priority);\n      if (result != VK_SUCCESS)\n         goto fail;" in source

with tempfile.TemporaryDirectory(prefix="quasar-import-cleanup-") as tmp:
    out = Path(tmp)
    (out / "tested_import_path.inc").write_text(branch, encoding="utf-8")
    binary = out / ("import-cleanup.exe" if os.name == "nt" else "import-cleanup")
    subprocess.run(compiler + ["-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", "-I" + str(out),
                              str(root / "quasar/tests/import-cleanup-host.c"), "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
