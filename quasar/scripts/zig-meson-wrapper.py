"""Expose Zig cc/c++ to older Meson versions on Windows.

Zig 0.15 prints ``zig ld`` for ``-Wl,--version``. Meson 1.5 does not identify
that string as a linker even though Zig uses LLD. Only that probe is normalized;
all compilation and link commands are passed through unchanged.
"""

import subprocess
import sys


def main() -> int:
    if len(sys.argv) < 3 or sys.argv[2] not in {"cc", "c++"}:
        return 2
    args = sys.argv[3:]
    if args == ["-Wl,--version"]:
        print("LLD 20.1.2 (compatible with GNU linkers)")
        return 0
    command = [sys.argv[1], sys.argv[2], "-target", "x86_64-windows-gnu", *args]
    return subprocess.call(command)


if __name__ == "__main__":
    raise SystemExit(main())
