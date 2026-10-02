"""Verify full native/Wrapper layout matrices and their bounded GPU counters."""
import argparse
import json
import re
from pathlib import Path

CASES = {"optimal_rgba": 10, "optimal_bgra": 10, "linear_rgba": 15,
         "linear_bgra": 15, "render_sample": 15, "linear_render": 15, "shared_mixed": 9}


def gpu(path):
    return json.loads("{" + path.read_text(encoding="utf-8-sig").strip().rstrip(",") + "}")


def verify_matrix(root, wrapper=False):
    exits = (root / "exits.txt").read_text(encoding="utf-8-sig").splitlines()
    if sorted(exits) != sorted(f"{name} exit=0" for name in CASES):
        raise ValueError("Incomplete or failed case list")
    rows = []
    for name, count in CASES.items():
        log = (root / f"{name}.log").read_text(encoding="utf-8-sig")
        summaries = re.findall(r"^image_layout_probe=(\w+) case=(\w+) checked=(\d+) skipped=(\d+) wrong=(\d+) guard_violations=(\d+) gpu_tested=(\d+) game_tested=(\d+)$", log, re.M)
        if summaries != [("PASS", name, str(count), "0", "0", "0", "1", "0")]:
            raise ValueError(f"Invalid summary: {name}")
        pixels = re.findall(r"^LAYOUT .* wrong=(\d+) ", log, re.M)
        if len(pixels) != count or any(int(n) for n in pixels):
            raise ValueError(f"Missing or incorrect readback: {name}")
        if "FAIL " in log or "SKIP " in log or re.search(r"guard_violations=[1-9]", log):
            raise ValueError(f"Failure hidden in log: {name}")
        before, after = gpu(root / f"{name}.gpu-before.txt"), gpu(root / f"{name}.gpu-after.txt")
        if before != after:
            raise ValueError(f"GPU error counters changed: {name}")
        if "GTO_S" not in before or "GPF_S" not in before:
            raise ValueError("GPU counters unavailable")
        if wrapper and ('Insert instance layer "VK_LAYER_BCN_BCnLayer"' not in log or
                        'device="Wrapper(' not in log):
            raise ValueError("Wrapper/BCn not activated")
        rows.append({"case": name, "readbacks": count, "gto": int(after["GTO_S"]), "status": "PASS"})
    return {"status": "PASS", "readbacks": sum(CASES.values()), "wrapper": wrapper,
            "gpu_tested": 1, "game_tested": 0, "cases": rows}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--wrapper", action="store_true")
    args = parser.parse_args()
    result = verify_matrix(args.root, args.wrapper)
    args.output.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(f"image_layout_verify=PASS readbacks={result['readbacks']} wrapper={int(args.wrapper)} game_tested=0")
