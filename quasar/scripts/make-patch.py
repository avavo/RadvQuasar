#!/usr/bin/env python3
"""Unified diff (git-style a/ b/ paths) between two Mesa source trees.

    make-patch.py <base-src-dir> <new-src-dir> <prefix-in-mesa> [file ...] > out.patch

<prefix-in-mesa> is where the compared directories sit inside the Mesa tree
(e.g. src/amd). Without file arguments every differing file is included.
"""
import difflib
import os
import sys

base, new, prefix = sys.argv[1], sys.argv[2], sys.argv[3].strip("/")
files = sys.argv[4:]
if not files:
    for root, _, names in os.walk(new):
        for n in names:
            rel = os.path.relpath(os.path.join(root, n), new).replace("\\", "/")
            if "__pycache__" in rel:
                continue
            b = os.path.join(base, rel)
            if not os.path.exists(b) or open(b, "rb").read() != open(os.path.join(new, rel), "rb").read():
                files.append(rel)
out = sys.stdout
out.reconfigure(newline="\n")
for rel in sorted(files):
    a_path = os.path.join(base, rel)
    b_path = os.path.join(new, rel)
    a = open(a_path, encoding="utf-8").read().splitlines(keepends=True) if os.path.exists(a_path) else []
    b = open(b_path, encoding="utf-8").read().splitlines(keepends=True)
    name = f"{prefix}/{rel}"
    diff = list(difflib.unified_diff(a, b, f"a/{name}", f"b/{name}", n=3))
    if diff:
        out.write(f"diff --git a/{name} b/{name}\n")
        out.writelines(diff)
