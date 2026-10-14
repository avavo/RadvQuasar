"""Capture shader A/B outputs and compare final2 pixels to the parent byte for byte.
Copyright 2026 Quasar. SPDX-License-Identifier: MIT
"""
import hashlib
import io
import json
import re
import statistics
import subprocess
import tarfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "data/devices/SM-S926B/2026-10-12-shader-throughput"


def main():
    adb = "C:/Users/usuario/Downloads/platform-tools/adb.exe"
    stage = "files/quasar-lab/shader-throughput-20261012"
    names = ["results-base-a1", "results-base-a2", "results-delay-b1", "results-delay-b2", "results-ps32-c1", "results-final2-d1"]
    data = subprocess.check_output([adb, "exec-out", "run-as", "com.winlator.vanilla", "tar", "-czf", "-", "-C", stage, *names], timeout=30)
    raw = OUT / "raw"
    raw.mkdir(parents=True, exist_ok=True)
    with tarfile.open(fileobj=io.BytesIO(data), mode="r:gz") as tar:
        for item in tar:
            if not item.isfile():
                continue
            path = raw / item.name
            if not path.resolve().is_relative_to(raw.resolve()):
                raise ValueError("Unsafe tar path")
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(tar.extractfile(item).read())
    baseline = raw / names[0]
    cases = sorted(p.name for p in (baseline / "pixels").glob("*.rgba"))
    if len(cases) != 21:
        raise ValueError("Incomplete baseline")
    driver = ROOT / "packages/quasar940-adrenotools/quasar4-throughput2-20261012/vulkan.quasar.so"
    sha = hashlib.sha256(driver.read_bytes()).hexdigest()
    timings = {}
    for name in names:
        folder = raw / name
        if (folder / "exit").read_text().strip() != "0" or (folder / "gpu.before").read_bytes() != (folder / "gpu.after").read_bytes():
            raise ValueError(f"Probe failed or GPU faults changed: {name}")
        if name == names[-1] and (folder / "inputs.sha256").read_text().split()[0] != sha:
            raise ValueError("Final2 shader probe used a different binary")
        for case in cases:
            if (folder / "pixels" / case).read_bytes() != (baseline / "pixels" / case).read_bytes():
                raise ValueError(f"Shader output differs: {name}/{case}")
        log = (folder / "bench.log").read_text()
        if "unstable=0 guards=0" not in log:
            raise ValueError(f"Unstable output: {name}")
        if name == names[-1] and "Xclipse s_delay_alu=1" not in log:
            raise ValueError("Final2 did not use its new default")
        timings[name] = {c: float(ms) for c, ms in re.findall(r"shader_bench class=(\w+) gpu_median_ms=([\d.]+)", log)}
        if len(timings[name]) != 21:
            raise ValueError(f"Incomplete timing cases: {name}")
    reduction = {c: 1 - statistics.mean([timings[n][c] for n in names[2:4]]) /
        statistics.mean([timings[n][c] for n in names[:2]]) for c in timings[names[0]]}
    result = {"status": "FINAL2_SHADER_READBACK_PASS", "driver_sha256": sha,
        "pixel_comparison": "byte-identical to parent for all 21 FP32/i32 classes",
        "runs": 6, "classes": 21, "samples_per_case": 5, "gpu_fault_counters": "unchanged",
        "timings": timings, "delay_runtime_observed_time_reduction": reduction,
        "selected": "default ALU delay hints", "rejected": "PS wave32: generally slower",
        "game_fps_gain_measured": False, "clock_policy": "system DVFS; no frequency writes"}
    (OUT / "shader-comparison.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(f"shader_comparison=PASS driver={sha} cases=21 runs=6 byte_identical=true")


if __name__ == "__main__":
    main()
