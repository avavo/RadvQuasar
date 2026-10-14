"""Capture completed Android GPU probes and validate the final driver evidence.
Copyright 2026 Quasar. SPDX-License-Identifier: MIT
"""
import argparse
import hashlib
import io
import json
import re
import subprocess
import tarfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
STAGE = "files/quasar-lab/gpu-throughput-20261012"
OUT = ROOT / "data/devices/SM-S926B/2026-10-12-gpu-throughput"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--adb", type=Path, default=Path("C:/Users/usuario/Downloads/platform-tools/adb.exe"))
    parser.add_argument("--revision", type=int, choices=(1, 2), default=1)
    args = parser.parse_args()
    revision = "" if args.revision == 1 else "2"
    policy = "release" + revision
    out_dir = OUT if args.revision == 1 else ROOT / "data/devices/SM-S926B/2026-10-12-shader-throughput"
    def adb(*cmd):
        return subprocess.check_output([str(args.adb), *cmd], timeout=30)
    names = adb("shell", "run-as", "com.winlator.vanilla", "ls", STAGE).decode().splitlines()
    names = [n for n in names if re.fullmatch(r"results-[a-zA-Z0-9_-]+", n)]
    if not names:
        raise ValueError("No results on device")
    data = adb("exec-out", "run-as", "com.winlator.vanilla", "tar", "-cf", "-", "-C", STAGE, *names)
    raw = out_dir / "gpu-raw" if args.revision == 2 else out_dir / "raw"
    raw.mkdir(parents=True, exist_ok=True)
    with tarfile.open(fileobj=io.BytesIO(data)) as tar:
        for item in tar:
            if not item.isfile():
                continue
            path = raw / item.name
            if not path.resolve().is_relative_to(raw.resolve()):
                raise ValueError("Unsafe tar path")
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(tar.extractfile(item).read())
    final = ROOT / f"packages/quasar940-adrenotools/quasar4-throughput{revision}-20261012/vulkan.quasar.so"
    sha = hashlib.sha256(final.read_bytes()).hexdigest()
    suites = {}
    for suite in ("bench", "sync", "image", "geo", "api", "formats", "stress"):
        folder = raw / f"results-{policy}-{suite}"
        if not folder.is_dir():
            raise ValueError(f"Missing final binary suite {suite}")
        if (folder / "driver.sha256").read_text().split()[0] != sha:
            raise ValueError(f"Tested a different driver: {suite}")
        runs = []
        for path in sorted(folder.glob("*.exit")):
            stem = path.stem
            if path.read_text().strip() != "0":
                raise ValueError(f"Probe failed: {suite}/{stem}")
            if (folder / f"{stem}.before").read_bytes() != (folder / f"{stem}.after").read_bytes():
                raise ValueError(f"GPU fault counters changed: {suite}/{stem}")
            log = (folder / f"{stem}.log").read_text(errors="replace")
            if not re.search(r"(?:=PASS|status=PASS)", log):
                raise ValueError(f"Missing PASS marker: {suite}/{stem}")
            if re.search(r"(?:wrong(?:_pixels|_frames|_submits)?|guards|guard_violations)=[1-9]", log):
                raise ValueError(f"Readback errors: {suite}/{stem}")
            if suite == "stress" and not re.search(r"seconds=120[.]", log):
                raise ValueError("Final binary stress too short")
            runs.append(stem)
        if not runs:
            raise ValueError(f"Missing exit records: {suite}")
        suites[suite] = runs
    benchmarks = {}
    wrapper_runs = {}
    for wrapper_policy in ("all1", policy):
        folder = raw / f"results-{wrapper_policy}-wrapper-bench-wrap1"
        if (folder / "bench.exit").read_text().strip() != "0":
            raise ValueError(f"Wrapper probe failed: {wrapper_policy}")
        if (folder / "bench.before").read_bytes() != (folder / "bench.after").read_bytes():
            raise ValueError(f"Wrapper GPU fault counters changed: {wrapper_policy}")
        driver_sha = (folder / "driver.sha256").read_text().split()[0]
        if wrapper_policy == policy and driver_sha != sha:
            raise ValueError("Wrapper tested a different final binary")
        if "draw_throughput_probe=PASS" not in (folder / "bench.log").read_text():
            raise ValueError("Missing wrapper readback PASS")
        wrapper_runs[wrapper_policy] = {"driver_sha256": driver_sha,
            "wrapper_sha256": (folder / "wrapper.sha256").read_text().split()[0]}
    for folder in sorted(raw.glob("results-*-bench*")):
        log = (folder / "bench.log").read_text(errors="replace")
        benchmarks[folder.name] = [dict(size=int(s), draws=int(d), blend=int(b), gpu_median_ms=float(t))
            for s, d, b, t in re.findall(r"draw_bench=PASS size=(\d+) draws=(\d+) blend=(\d+) gpu_median_ms=([\d.]+)", log)]
    validation = {"status": "GPU_PROBES_PASS_GAME_PENDING", "device": "SM-S926B Xclipse940",
        "driver_sha256": sha, "suites": suites, "gpu_tested": True, "game_tested": False,
        "fps_measured": False, "cts_tested": False, "gpu_fault_counters": "unchanged during each probe",
        "benchmarks": benchmarks, "raw_results": str(raw),
        "wrapper_bench_tested": True, "wrapper_runs": wrapper_runs,
        "measurement_limits": "GPU timestamps in synthetic cases; clocks vary under the system governor. Not game FPS."}
    if args.revision == 2:
        bc_comparison = {}
        for fmt in ("bc5", "bc7"):
            parent = raw / f"results-release-{fmt}-capture1"
            candidate = raw / f"results-release2-{fmt}-capture1"
            if (candidate / "driver.sha256").read_text().split()[0] != sha:
                raise ValueError("BC comparison used different final2 binary")
            if (parent / "pixels.rgba").read_bytes() != (candidate / "pixels.rgba").read_bytes():
                raise ValueError(f"BC output regression: {fmt}")
            for folder in (parent, candidate):
                if (folder / f"{fmt}-draw.exit").read_text().strip() != "1":
                    raise ValueError(f"Unexpected BC baseline status: {fmt}")
                if (folder / f"{fmt}-draw.before").read_bytes() != (folder / f"{fmt}-draw.after").read_bytes():
                    raise ValueError("BC GPU fault counters changed")
            log = (candidate / f"{fmt}-draw.log").read_text()
            count = re.findall(r"wrong=(\d+) guard_violations=0", log)
            if not count:
                raise ValueError("Missing BC failure details")
            bc_comparison[fmt] = {"vs_cpu_reference": "FAIL, inherited lossy ASTC conversion",
                "wrong_pixels_tolerance1": int(count[-1]), "parent_vs_final2": "byte-identical",
                "guards": 0, "gpu_fault_counters": "unchanged"}
        validation["status"] = "GPU_CORE_PASS_BC_LOSSY_FAILURES_GAME_PENDING"
        validation["known_bc_failures"] = bc_comparison
    (out_dir / "validation.json").write_text(json.dumps(validation, indent=2) + "\n", encoding="utf-8")
    print(f"gpu_throughput_capture=PASS final_driver={sha} suites={len(suites)} raw_folders={len(names)}")


if __name__ == "__main__":
    main()
