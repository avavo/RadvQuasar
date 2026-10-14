"""Small pkg-config adapter for the pinned Wrapper's simple Android shim .pc files.
Copyright 2026 Quasar. SPDX-License-Identifier: MIT

This is a build-local adapter, not a replacement for a system pkg-config.
The bundled files have no transitive Requires clauses or variable expansion.
"""
import sys
from pathlib import Path

root = Path(sys.argv[1]).resolve()
args = sys.argv[2:]
if args == ["--version"]:
    print("1.8.0")
    raise SystemExit(0)
names = [s for s in args if not s.startswith("-") and s not in (">=", "<=", "=", ">", "<") and not s[0].isdigit()]
if not names:
    raise SystemExit(1)
records = []
for name in names:
    path = root / (name + ".pc")
    if not path.is_file():
        raise SystemExit(1)
    values = {}
    for line in path.read_text().splitlines():
        if ":" in line:
            key, value = line.split(":", 1)
            values[key] = value.strip()
    if values.get("Requires") or "${" in "".join(values.values()):
        raise SystemExit("Complex .pc file requires real pkg-config")
    records.append(values)
if "--modversion" in args:
    print("\n".join(v["Version"] for v in records))
elif any(a.startswith("--variable=") for a in args):
    variable = next(a.split("=", 1)[1] for a in args if a.startswith("--variable="))
    print({"prefix": str(root), "libdir": str(root), "includedir": str(root / "include")}.get(variable, ""))
elif "--cflags" in args or "--cflags-only-I" in args:
    print(f"-I{root.as_posix()}/include -I{root.as_posix()}/include/libdrm")
elif "--libs" in args:
    print("-L" + root.as_posix() + " " + " ".join(v.get("Libs", "") for v in records))
elif "--exists" in args:
    pass
else:
    raise SystemExit(1)
