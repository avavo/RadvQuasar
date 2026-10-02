"""Check the native VOPD failure/control and the fixed seven-case compute matrix."""
import argparse
import json
import re
from pathlib import Path

CASES = ("robust_buffer", "null_buffer", "robust_texel", "null_texel",
         "robust_image", "null_image", "descriptor_array_dynamic")


def read(path):
    return Path(path).read_text(encoding="utf-8-sig")


def robust_result(text):
    found = re.search(r"RESULT robust mode=2 null_image=0 wrong=(\d+) guard_violations=(\d+)", text)
    if not found:
        raise ValueError("Missing robust_texel result")
    return tuple(map(int, found.groups()))


def timeout_count(path):
    found = re.search(r'"GTO_S":"(\d+)"', read(path))
    if not found:
        raise ValueError("Missing GTO counter")
    return int(found.group(1))


def verify(baseline, control, fixed, matrix):
    before, disabled, after = map(read, (baseline, control, fixed))
    if not re.search(r"\bv_dual_\w+", before) or robust_result(before) != (32, 0):
        raise ValueError("Baseline must reproduce the VOPD/sentinel failure")
    for name, text in (("nosched-vopd control", disabled), ("fixed driver", after)):
        if re.search(r"\bv_dual_\w+", text) or robust_result(text) != (0, 0):
            raise ValueError(f"{name}: VOPD present or incorrect readback")
    before_gto = timeout_count(str(Path(baseline).with_suffix("")) + "-before.txt")
    after_gto = timeout_count(str(Path(baseline).with_suffix("")) + "-after.txt")
    if after_gto != before_gto + 1:
        raise ValueError("Baseline must reproduce one GPU timeout")
    for path in (control, fixed):
        if timeout_count(str(Path(path).with_suffix("")) + "-after.txt") != after_gto:
            raise ValueError("Control/fixed GPU timeout counter changed")
    entries = []
    matrix = Path(matrix)
    for mode in ("default", "wave64"):
        for case in CASES:
            stem = matrix / f"{mode}-{case}"
            text = read(stem.with_suffix(".log"))
            if f"dxvk_probe case={case} status=PASS" not in text:
                raise ValueError(f"{mode}/{case}: missing PASS")
            if "wrong=0 guard_violations=0" not in text or "status=FAIL" in text:
                raise ValueError(f"{mode}/{case}: invalid readback")
            if case == "robust_image":
                for i in range(2):
                    value = f"0x{0x76543211 + i:08x}"
                    if f"IMAGE_STORE texel={i} got={value} expected={value}" not in text:
                        raise ValueError(f"{mode}/{case}: missing image-store readback")
            if read(str(stem) + ".gpu-before.txt") != read(str(stem) + ".gpu-after.txt"):
                raise ValueError(f"{mode}/{case}: GPU counters changed")
            entries.append({"mode": mode, "case": case, "status": "PASS"})
    return {"status": "PASS", "baseline_wrong": 32, "fixed_wrong": 0,
            "guard_violations": 0, "gpu_tested": 1, "game_tested": 0,
            "baseline_gto": [before_gto, after_gto], "control_fixed_gto": after_gto,
            "cases": entries, "transform_feedback": "FAIL / separate known limit"}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("baseline", "control", "fixed", "matrix", "output"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    result = verify(args.baseline, args.control, args.fixed, args.matrix)
    args.output.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print("vopd_fix=PASS compute_cases=14 gpu_tested=1 game_tested=0")
