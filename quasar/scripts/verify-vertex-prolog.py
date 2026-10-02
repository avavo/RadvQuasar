"""Check the bounded vertex-prolog A/B, not game stability."""
import argparse
import json
import re
from pathlib import Path

PATTERN = re.compile(
    r"^vertex_stall=(PASS|FAIL) dynamic=(\d+) (?:library=(\d+) )?unaligned=(\d+) "
    r"draws=(\d+) wrong=(\d+) guard_violations=(\d+) first=(0x[0-9a-f]+) gpu_tested=1 game_tested=0$",
    re.MULTILINE,
)


def check_log(path, mode, unaligned, success):
    text = path.read_text(encoding="utf-8-sig", errors="replace")
    rows = PATTERN.findall(text)
    draws = [int(row[4]) for row in rows]
    if draws != ([1, 512] if success else [1]):
        raise ValueError(f"Missing or duplicate draws: {path}")
    for status, dynamic, library, alignment, _, wrong, guards, first in rows:
        if bool(int(dynamic)) != (mode == "dynamic") or bool(int(library or 0)) != (mode == "library"):
            raise ValueError(f"Wrong pipeline mode: {path}")
        if int(alignment) != unaligned or int(guards):
            raise ValueError(f"Alignment/guard mismatch: {path}")
        if success:
            if status != "PASS" or int(wrong) or int(first, 16):
                raise ValueError(f"Expected PASS: {path}")
        elif status != "FAIL" or int(wrong) != 16384 or int(first, 16) != 0xff000000:
            raise ValueError(f"Expected black-frame positive control: {path}")
    before = path.with_suffix(".gpu-before.txt").read_text().strip()
    after = path.with_suffix(".gpu-after.txt").read_text().strip()
    if not before or before != after or '"GTO_S":"214"' not in before or '"GPF_S":"0"' not in before:
        raise ValueError(f"GPU counters changed/unavailable: {path}")
    return len(rows)


def verify(root):
    checks = 0
    for label in ("stock-gpl-02", "both-desc-01"):
        for mode in ("static", "library", "dynamic"):
            for alignment in range(2):
                suffix = "unaligned" if alignment else "aligned"
                checks += check_log(root / label / f"{mode}-{suffix}.log", mode, alignment, True)
    for label, mode in (("quasar21-valid-03", "dynamic"), ("quasar21-gpl-01", "library"),
                        ("dynamic-only-gpl-01", "library")):
        check_log(root / label / f"{mode}-aligned.log", mode, 0, False)
    for alignment in range(2):
        suffix = "unaligned" if alignment else "aligned"
        check_log(root / "dynamic-desc-only-01" / f"dynamic-{suffix}.log", "dynamic", alignment, True)
    return {"status": "PASS", "stock_and_fixed_readbacks": checks, "negative_controls": 3,
            "dynamic_only_control": "PASS dynamic / FAIL GPL", "gto": 214, "gpf": 0,
            "gpu_tested": 1, "game_tested": 0, "hang_fix_proven": False,
            "scope": "float4 position/color; static, GPL and dynamic input; 1 and 512 draws"}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    result = verify(args.logs)
    args.output.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print("vertex_prolog_verify=PASS stock_fixed_readbacks=24 negative_controls=3 game_tested=0 hang_fix_proven=0")
