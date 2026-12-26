#!/usr/bin/env python3
"""Evidence-bounded frame-pacing analysis for QUASAR XPC-07.

Consumes the existing wrapper-frame-trace JSONL format. API timestamps are
CLOCK_MONOTONIC host observations; this tool does not infer physical scanout,
GPU execution time, or display refresh behavior from QueuePresent call times.
"""
import argparse
import collections
import json
import math
import statistics
import sys


def percentile(values, fraction):
    ordered = sorted(values)
    if not ordered:
        return None
    index = max(0, min(len(ordered) - 1, math.ceil(fraction * len(ordered)) - 1))
    return ordered[index]


def distribution(values):
    if not values:
        return {"count": 0}
    ordered = sorted(values)
    return {
        "count": len(ordered),
        "min_ns": ordered[0],
        "median_ns": int(statistics.median(ordered)),
        "p50_ns": percentile(ordered, .50),
        "p95_ns": percentile(ordered, .95),
        "p99_ns": percentile(ordered, .99),
        "max_ns": ordered[-1],
        "mean_ns": round(statistics.mean(ordered), 2),
    }


def analyze(path, target_hz=None, stutter_ratio=1.5, min_presents=8):
    if target_hz is not None and (not math.isfinite(target_hz) or target_hz <= 0):
        raise ValueError("target_hz must be finite and > 0")
    if not math.isfinite(stutter_ratio) or stutter_ratio <= 1:
        raise ValueError("stutter_ratio must be finite and > 1")
    if min_presents < 2:
        raise ValueError("min_presents must be >= 2")

    errors, api_events, gpu_events = [], [], []
    header_seen = False
    with open(path, encoding="utf-8") as stream:
        for line_no, line in enumerate(stream, 1):
            if not line.strip():
                continue
            try:
                row = json.loads(line)
            except (TypeError, ValueError):
                errors.append(f"line {line_no}: invalid JSON")
                continue
            if not isinstance(row, dict):
                errors.append(f"line {line_no}: record must be an object")
                continue
            if row.get("header") == 1:
                if header_seen:
                    errors.append(f"line {line_no}: duplicate trace header")
                header_seen = True
                if type(row.get("pid")) is not int or type(row.get("start_ns")) is not int or row["start_ns"] < 0:
                    errors.append(f"line {line_no}: invalid trace header")
                continue
            if row.get("gpu") is True:
                required = ("queue", "sample", "cpu_submit_ns", "gpu_start", "gpu_end", "period_ns", "result")
                if any(key not in row for key in required):
                    errors.append(f"line {line_no}: incomplete GPU sample")
                    continue
                if any(type(row[k]) is not int or row[k] < 0 for k in ("queue", "sample", "cpu_submit_ns", "gpu_start", "gpu_end")):
                    errors.append(f"line {line_no}: invalid GPU sample integer")
                    continue
                period = row["period_ns"]
                if not isinstance(period, (int, float)) or not math.isfinite(period) or period <= 0:
                    errors.append(f"line {line_no}: invalid GPU timestamp period")
                    continue
                if row["gpu_end"] < row["gpu_start"]:
                    errors.append(f"line {line_no}: negative GPU timestamp interval")
                    continue
                gpu_events.append(row)
                continue
            if "api" not in row:
                errors.append(f"line {line_no}: unknown record type")
                continue
            required = ("api", "tid", "object", "arg", "start_ns", "end_ns", "result")
            if any(key not in row for key in required):
                errors.append(f"line {line_no}: incomplete API event")
                continue
            if not isinstance(row["api"], str) or not row["api"]:
                errors.append(f"line {line_no}: invalid API name")
                continue
            if any(type(row[k]) is not int or row[k] < 0 for k in ("tid", "object", "arg", "start_ns", "end_ns")):
                errors.append(f"line {line_no}: invalid API event integer")
                continue
            if type(row["result"]) is not int or row["end_ns"] < row["start_ns"]:
                errors.append(f"line {line_no}: invalid API result or negative duration")
                continue
            api_events.append(row)

    if not header_seen:
        errors.append("missing trace header")

    api_groups = collections.defaultdict(list)
    for row in api_events:
        api_groups[row["api"]].append(row["end_ns"] - row["start_ns"])
    api_summary = {name: distribution(values) for name, values in sorted(api_groups.items())}

    present_groups = collections.defaultdict(list)
    for row in api_events:
        if row["api"] == "QueuePresentKHR":
            present_groups[row["object"]].append(row)

    target_period = (1e9 / target_hz) if target_hz is not None else None
    presents = {}
    for object_id, rows in sorted(present_groups.items()):
        rows.sort(key=lambda item: (item["start_ns"], item["end_ns"]))
        starts = [row["start_ns"] for row in rows]
        intervals = [b - a for a, b in zip(starts, starts[1:])]
        median = statistics.median(intervals) if intervals else None
        stutters = ([value for value in intervals if median and value > median * stutter_ratio]
                    if len(intervals) >= min_presents - 1 else [])
        entry = {
            "present_calls": len(rows),
            "interval_count": len(intervals),
            "host_observed_present_start_interval": distribution(intervals),
            "host_observed_present_call_duration": distribution(
                [row["end_ns"] - row["start_ns"] for row in rows]),
            "stutter_candidates": len(stutters),
            "stutter_ratio_threshold": stutter_ratio,
            "assessment": "insufficient_evidence" if len(rows) < min_presents else "descriptive_only",
            "thread_ids": sorted({row["tid"] for row in rows}),
        }
        if intervals:
            entry["mean_interval_fps_equivalent"] = round(1e9 / statistics.mean(intervals), 3)
        if target_period is not None and intervals:
            entry["target_period_ns"] = round(target_period, 2)
            entry["intervals_over_target_period"] = sum(value > target_period * 1.05 for value in intervals)
            entry["intervals_within_5pct_of_target"] = sum(abs(value - target_period) <= target_period * .05 for value in intervals)
        presents[str(object_id)] = entry

    gpu_durations = [(row["gpu_end"] - row["gpu_start"]) * row["period_ns"] for row in gpu_events]
    return {
        "schema": "quasar.xpc07.frame_pacing", "version": 1,
        "input_format": "wrapper-frame-trace JSONL",
        "trace_header_present": header_seen,
        "api_event_count": len(api_events), "gpu_sample_count": len(gpu_events),
        "api_call_duration": api_summary, "present_queues": presents,
        "gpu_timestamp_interval_ns": distribution(gpu_durations),
        "evidence_limits": [
            "QueuePresentKHR call-start intervals are host-observed API intervals, not physical display scanout or presented-frame intervals.",
            "FPS-equivalent values are reciprocal host-observed call-start intervals, not measured displayed FPS.",
            "GPU timestamp intervals are reported separately and only converted using the trace's positive period_ns; they are not CPU or display intervals.",
            "No GPU utilization, thermal state, power, refresh-rate lock, dropped-frame count, or causality is inferred.",
            "This analyzer is offline and does not modify driver, queue, synchronization, or presentation behavior.",
        ],
        "errors": errors,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("trace")
    parser.add_argument("--target-hz", type=float)
    parser.add_argument("--stutter-ratio", type=float, default=1.5)
    parser.add_argument("--min-presents", type=int, default=8)
    parser.add_argument("--output")
    args = parser.parse_args()
    try:
        result = analyze(args.trace, args.target_hz, args.stutter_ratio, args.min_presents)
    except (OSError, ValueError) as exc:
        print(f"xpc07: {exc}", file=sys.stderr)
        return 2
    rendered = json.dumps(result, indent=2, sort_keys=True) + "\n"
    if args.output:
        with open(args.output, "w", encoding="utf-8", newline="\n") as stream:
            stream.write(rendered)
    print(rendered, end="")
    return 1 if result["errors"] else 0


if __name__ == "__main__":
    sys.exit(main())
