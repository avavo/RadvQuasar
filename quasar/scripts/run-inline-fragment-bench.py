#!/usr/bin/env python3
"""Run alternating offscreen inline-constant benchmarks on a staged device."""
import argparse
import json
from pathlib import Path
import re
import statistics
import subprocess

FRAME = re.compile(
    r"BENCH_FRAME (\d+) wall_ms=([\d.]+) cpu_ms=([\d.]+) gpu_ms=([\d.]+) "
    r"record_ms=([\d.]+) record_cpu_ms=([\d.]+) submit_ms=([\d.]+) wait_ms=([-\d.]+) "
    r"record_thread_cpu_ms=([\d.]+)"
)
METRICS = ("wall_ms", "cpu_ms", "gpu_ms", "record_ms", "record_cpu_ms", "submit_ms", "wait_ms", "record_thread_cpu_ms")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--adb", default="adb")
    parser.add_argument("--serial", required=True)
    parser.add_argument("--remote", required=True, help="Staged /data/local/tmp/quasar-inline-<10 hex> directory")
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--mode", choices=("draw", "stable", "viewport", "viewport-change"), default="draw")
    parser.add_argument("--drivers", nargs="+", default=["rc9", "rc10"],
                        help="Staged library names without .so, in rotation order")
    parser.add_argument("--rounds", type=int, default=8)
    parser.add_argument("--frames", type=int, default=600)
    args = parser.parse_args()
    if not re.fullmatch(r"/data/local/tmp/quasar-inline-[0-9a-f]{10}", args.remote):
        parser.error("Invalid staged directory")
    if not 1 <= args.rounds <= 20 or not 1 <= args.frames <= 10000:
        parser.error("Rounds or frames outside supported bounds")
    if (not 2 <= len(args.drivers) <= 4 or len(set(args.drivers)) != len(args.drivers)
            or any(not re.fullmatch(r"rc[0-9]+", driver) for driver in args.drivers)):
        parser.error("Provide two to four distinct rc<number> driver names")
    args.output.mkdir(parents=True, exist_ok=False)
    adb = [args.adb, "-s", args.serial, "shell"]

    def shell(command):
        return subprocess.run(adb + [command], capture_output=True, text=True,
                              encoding="utf-8", errors="replace", timeout=60)

    results = []
    for number in range(args.rounds):
        start = number % len(args.drivers)
        order = args.drivers[start:] + args.drivers[:start]
        for driver in order:
            command = (f"cd {args.remote} && timeout 45 ./bench ./{driver}.so . "
                       f"{args.mode} {args.frames} 3")
            run = shell(command)
            (args.output / f"{args.mode}-{number + 1}-{driver}.log").write_text(
                run.stdout + "\nSTDERR\n" + run.stderr, encoding="utf-8")
            rows = FRAME.findall(run.stdout)
            if run.returncode or len(rows) != args.frames:
                raise RuntimeError(f"Incomplete {driver} round {number + 1}: {run.returncode}, {len(rows)} frames")
            values = [list(map(float, row[1:])) for row in rows]
            metrics = {}
            for index, name in enumerate(METRICS):
                series = sorted(row[index] for row in values)
                metrics[name] = {"median": statistics.median(series),
                                 "p95": series[round(0.95 * (len(series) - 1))]}
            results.append({"round": number + 1, "driver": driver, "metrics": metrics})
    report = {"mode": args.mode, "framesPerRun": args.frames, "rounds": args.rounds,
              "framesInFlight": 3, "drivers": args.drivers, "results": results}
    (args.output / "benchmark.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
