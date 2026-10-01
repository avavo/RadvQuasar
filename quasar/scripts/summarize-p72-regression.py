"""Preserve scene hashes/logs and verify the recorded P7.2 regression verdicts."""
import argparse
import hashlib
import json
import re
import shutil
from pathlib import Path


def collect(root, output):
    output.mkdir(parents=True, exist_ok=True)
    result = {}
    for cohort in ("p72-stock", "p72-quasar", "p72-stock-repeat"):
        source = root / cohort
        destination = output / "raw" / "level1" / cohort
        destination.mkdir(parents=True, exist_ok=True)
        files = {}
        exits = (source / "exits.txt").read_text(encoding="utf-8")
        codes = {name: int(code) for name, code in re.findall(r"(\S+) exit=(\d+)", exits)}
        if len(codes) != 57 or sum(c == 0 for c in codes.values()) != 52 or sum(c == 3 for c in codes.values()) != 5:
            raise ValueError(f"Scene execution failure/incomplete cohort: {cohort}")
        for name, code in codes.items():
            log = (source / f"{name}.log").read_text(encoding="utf-8", errors="replace")
            if code == 3 and f"SCENE {name} status=SKIP" not in log:
                raise ValueError(f"Exit 3 without explicit SKIP: {cohort}/{name}")
        for path in sorted(source.iterdir()):
            if path.suffix == ".bin":
                files[path.name] = {"bytes": path.stat().st_size, "sha256": hashlib.sha256(path.read_bytes()).hexdigest()}
            elif path.suffix in (".log", ".txt"):
                shutil.copy2(path, destination / path.name)
        if len(files) != 220:
            raise ValueError(f"Expected 220 readbacks, got {len(files)}: {cohort}")
        result[cohort] = files
    (output / "level1-readback-hashes.json").write_text(json.dumps(result, indent=2)+"\n", encoding="utf-8")
    triangle = output / "raw" / "regression" / "triangle"
    counts = {}
    for label in ("stock", "quasar"):
        logs = list(triangle.glob(f"*-{label}.log"))
        if len(logs) != 10:
            raise ValueError("Incomplete triangle cohort")
        passed = sum("first_triangle=PASS wrong_pixels=0 guard_violations=0 gpu_completed=1" in p.read_text(encoding="utf-8", errors="replace") for p in logs)
        if passed != 10:
            raise ValueError(f"Triangle failure: {label} {passed}/10")
        counts[label] = passed
    for name, expected in (("compute-abi", "abi_device_matrix pass=9 unsupported=3 fail=0"),
                           ("compute-p6", "p6_device_matrix pass=35 unsupported=2 fail=0")):
        if expected not in (output / "raw" / f"{name}.log").read_text(encoding="utf-8-sig", errors="replace"):
            raise ValueError(f"Compute failure/incomplete log: {name}")
    print(json.dumps({"scene_readbacks": {k: len(v) for k, v in result.items()}, "triangle_pass": counts, "ABI": "9/3/0", "P6": "35/2/0"}))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path)
    parser.add_argument("evidence", type=Path)
    args = parser.parse_args()
    collect(args.build, args.evidence)
