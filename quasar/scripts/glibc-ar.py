#!/usr/bin/env python3
"""Use regular archives for Zig's glibc linker, including on Windows hosts."""
import re
import subprocess
import sys

zig, *args = sys.argv[1:]
if args and re.fullmatch(r"[a-zA-Z]+", args[0]):
    args[0] = args[0].replace("T", "")
raise SystemExit(subprocess.call([zig, "ar", *args]))
