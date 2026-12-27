#!/usr/bin/env python3
"""Compare offscreen rendering and frame timings on an unmodified Xclipse 940 device."""

import argparse
from datetime import datetime, timezone
import hashlib
import json
from pathlib import Path
import re
import statistics
import subprocess
import uuid

from pgo_profile import SCENES


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def frame_summary(stdout, expected):
    rows = re.findall(r"^BENCH_FRAME (\d+) wall_ms=([\d.]+) cpu_ms=([\d.]+) gpu_ms=(-?[\d.]+)", stdout, re.M)
    if len(rows) != expected or [int(r[0]) for r in rows] != list(range(expected)):
        raise ValueError(f"Expected {expected} complete frames, got {len(rows)}")
    wall, cpu, gpu = ([float(r[i]) for r in rows] for i in (1, 2, 3))
    if min(wall) <= 0 or min(cpu) < 0:
        raise ValueError("Invalid frame timings")
    tail = max(1, (expected + 99) // 100)
    phases = re.findall(r"record_ms=([\d.]+) record_cpu_ms=([\d.]+) submit_ms=([\d.]+) wait_ms=([\d.]+)", stdout)
    phase_means = ({name: statistics.mean(float(r[i]) for r in phases)
                    for i, name in enumerate(("recordMs", "recordCpuMs", "submitMs", "waitMs"))}
                   if len(phases) == expected else {})
    return {
        **phase_means,
        "frames": expected,
        "meanWallMs": statistics.mean(wall),
        "medianWallMs": statistics.median(wall),
        "meanCpuMs": statistics.mean(cpu),
        "meanGpuMs": statistics.mean(gpu) if min(gpu) >= 0 else None,
        "averageFps": 1000 / statistics.mean(wall),
        "onePercentLowFps": 1000 / statistics.mean(sorted(wall, reverse=True)[:tail]),
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("adb", "candidate", "no-pgo", "previous", "reference", "bench",
                 "queue-idle-bench", "scenes", "spv", "output"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--serial", required=True)
    parser.add_argument("--frames", type=int, choices=range(30, 301), default=120)
    parser.add_argument("--rounds", type=int, choices=range(1, 6), default=3)
    parser.add_argument("--frames-in-flight", type=int, choices=range(2, 5), default=3,
                        help="Realistic in-flight depth. Queue-idle runs are also included.")
    parser.add_argument("--bench-only", action="store_true")
    parser.add_argument("--phase-workloads", action="store_true", help="Include stable-state draws")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=False)
    adb = [str(args.adb), "-s", args.serial]

    def run(parts, timeout=120, check=True):
        return subprocess.run([*adb, *map(str, parts)], text=True, capture_output=True,
                              encoding="utf-8", errors="replace", timeout=timeout, check=check)

    def shell(command, **kw):
        return run(["shell", command], **kw)

    soc = shell("getprop ro.soc.model").stdout.strip()
    if soc.lower() != "s5e9945":
        raise RuntimeError("Expected Exynos 2400, got " + soc)
    remote = "/data/local/tmp/quasar-056-compare-" + uuid.uuid4().hex[:12]
    shell(f"mkdir {remote}")
    libraries = {"v056-pgo": args.candidate, "v056-no-pgo": args.no_pgo,
                 "v055": args.previous, "reference": args.reference}
    for name, path in libraries.items():
        run(["push", path, f"{remote}/{name}.so"])
    for path, name in ((args.bench, "bench"), (args.queue_idle_bench, "queue-idle-bench"),
                       (args.scenes, "vkscenes"), (args.spv, "spv")):
        run(["push", path, f"{remote}/{name}"])
    shell(f"chmod 700 {remote}/bench {remote}/queue-idle-bench {remote}/vkscenes")
    modes = [*libraries, "stock"]
    driver = lambda mode: "system" if mode == "stock" else f"./{mode}.so"
    report = {
        "dateUtc": datetime.now(timezone.utc).isoformat(), "soc": soc,
        "model": shell("getprop ro.product.model").stdout.strip(),
        "librarySha256": {name: sha(path) for name, path in libraries.items()},
        "method": "Offscreen 960x540 with 10 warmup frames. Queue-idle runs use the legacy "
                  "single-frame harness for all drivers because Samsung Vulkan crashes in the "
                  "new multi-flight harness at depth 1. Frames-in-flight runs use the current "
                  "harness and report command-recording process CPU time. GPU uses Vulkan "
                  "timestamps where supported. FPS is synthetic, not game FPS.",
        "framesPerRun": args.frames, "rounds": args.rounds,
        "framesInFlightModes": sorted(set((1, args.frames_in_flight))),
        "benchmarks": [], "scenes": [],
    }

    def save():
        (args.output / "comparison.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")

    def ready():
        if shell("ps -A | grep -Ei 'Cuphead|gta_sa|GTAIV|GTA5|RDR2' || true").stdout.strip():
            raise RuntimeError("A game is running; comparison stopped")

    for round_index in range(args.rounds):
        # Rotate order to reduce systematic order and scheduling bias.
        ordered = modes[round_index:] + modes[:round_index]
        for workload in (("draw", "stable", "fill") if args.phase_workloads else ("draw", "fill")):
            for frames_in_flight in report["framesInFlightModes"]:
                for mode in ordered:
                    ready()
                    bench_name = "queue-idle-bench" if frames_in_flight == 1 else "bench"
                    run_arguments = (f"./spv {workload} {args.frames}"
                                     if frames_in_flight == 1 else
                                     f"./spv {workload} {args.frames} {frames_in_flight} 0 0")
                    cmd = (f"cd {remote} && timeout -s KILL 90 ./{bench_name} {driver(mode)} "
                           f"{run_arguments}")
                    result = shell(cmd, timeout=105, check=False)
                    (args.output / f"bench-{round_index}-{workload}-f{frames_in_flight}-{mode}.log").write_text(
                        result.stdout + result.stderr, encoding="utf-8")
                    row = {"round": round_index + 1, "workload": workload, "driver": mode,
                           "framesInFlight": frames_in_flight, "exitCode": result.returncode}
                    try:
                        if result.returncode:
                            raise ValueError("benchmark process failed")
                        row.update(frame_summary(result.stdout, args.frames))
                        row["status"] = "DONE"
                    except ValueError as exc:
                        row.update(status="FAIL", error=str(exc))
                    report["benchmarks"].append(row)
                    print(f"bench {round_index + 1} {workload} f{frames_in_flight} {mode} {row['status']}", flush=True)
                    save()
    for scene in (() if args.bench_only else SCENES):
        ready()
        outputs = {}
        for mode in modes:
            cmd = (f"cd {remote} && QUASAR_SCENE_HASH_ONLY=1 timeout -s KILL 45 "
                   f"./vkscenes {driver(mode)} ./spv . {scene}")
            result = shell(cmd, timeout=60, check=False)
            (args.output / f"scene-{scene}-{mode}.log").write_text(
                result.stdout + result.stderr, encoding="utf-8")
            lines = [line for line in result.stdout.splitlines()
                     if line.startswith(("RESULT ", "SCENE "))]
            outputs[mode] = {"exitCode": result.returncode, "lines": lines}
        done = {name: row["lines"] for name, row in outputs.items()
                if row["exitCode"] == 0 and any("status=DONE" in l for l in row["lines"])}
        reference = done.get("v056-pgo")
        matches = {name: (lines == reference if reference is not None else None)
                   for name, lines in done.items()}
        report["scenes"].append({"scene": scene, "outputs": outputs, "matchesV056Pgo": matches})
        print(f"scene {scene} {len(done)}/{len(modes)} completed", flush=True)
        save()
    if any(row["status"] != "DONE" for row in report["benchmarks"]):
        raise SystemExit(1)


if __name__ == "__main__":
    main()
