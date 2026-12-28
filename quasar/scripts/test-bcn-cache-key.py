#!/usr/bin/env python3
"""Verify effective Xclipse 940 BCn cache-key inputs on the host."""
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
source = (root / "mesa/src/amd/vulkan/radv_physical_device.c").read_text(encoding="utf-8")
start = source.index("   const uint32_t bcn_carriers[3] =")
end = source.index('   if (pdev->info.xclipse_model == AC_XCLIPSE_940 &&\n       quasar_cached_integer("QUASAR_BC7_ASTC_8X8"', start)
body = source[start:end]
function = ("static struct digest storage_key(struct radv_physical_device *pdev)\n"
            "{\n   struct digest ctx = {0};\n" + body.replace("_mesa_blake3_update(&ctx,", "_mesa_blake3_update(&ctx,") +
            "   return ctx;\n}\n")
with tempfile.TemporaryDirectory(prefix="quasar-bcn-key-") as tmp:
    out = Path(tmp)
    (out / "tested_bcn_cache_key.inc").write_text(function, encoding="utf-8")
    binary = out / ("bcn-key.exe" if os.name == "nt" else "bcn-key")
    subprocess.run(compiler + ["-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", "-I" + str(out),
                    str(root / "quasar/tests/bcn-cache-key-host.c"), "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
print("bcn_cache_key=PASS")
