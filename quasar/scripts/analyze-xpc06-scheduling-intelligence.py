#!/usr/bin/env python3
"""Offline scheduling-intelligence advisor for QUASAR XPC-06.

Consumes quasar.xpc05 v1 JSONL traces. It produces evidence-bounded,
host-observation-only workload balance diagnostics. It does not schedule work.
"""
import argparse
import collections
import json
import math
import statistics
import sys

SCHEMA = "quasar.xpc05"
VALID = {"job_begin", "job_end", "queue_idle", "queue_busy"}
IDENTITY = ("process", "device", "queue", "job_id")


def _stats(values):
    if not values:
        return {"count": 0}
    s = sorted(values)
    return {
        "count": len(s), "min_ns": s[0],
        "median_ns": int(statistics.median(s)),
        "p95_ns": s[min(len(s) - 1, math.ceil(0.95 * len(s)) - 1)],
        "max_ns": s[-1], "total_ns": sum(s),
    }


def _load(path):
    events, errors = [], []
    with open(path, encoding="utf-8") as stream:
        for line_no, line in enumerate(stream, 1):
            if not line.strip():
                continue
            try:
                event = json.loads(line)
            except (TypeError, ValueError):
                errors.append(f"line {line_no}: invalid JSON")
                continue
            if not isinstance(event, dict):
                errors.append(f"line {line_no}: event must be an object")
                continue
            if event.get("schema") != SCHEMA or event.get("version") != 1:
                errors.append(f"line {line_no}: unsupported schema/version")
                continue
            if event.get("event") not in VALID:
                errors.append(f"line {line_no}: unknown event")
                continue
            timestamp = event.get("monotonic_ns")
            if type(timestamp) is not int or timestamp < 0:
                errors.append(f"line {line_no}: invalid monotonic_ns")
                continue
            if not all(isinstance(event.get(key), str) and event[key] for key in IDENTITY):
                errors.append(f"line {line_no}: missing identity field")
                continue
            events.append(event)
    return events, errors


def analyze(path, min_jobs=4, imbalance_ratio=2.0):
    if min_jobs < 1:
        raise ValueError("min_jobs must be >= 1")
    if not math.isfinite(imbalance_ratio) or imbalance_ratio <= 1:
        raise ValueError("imbalance_ratio must be finite and > 1")

    events, errors = _load(path)
    events.sort(key=lambda item: item["monotonic_ns"])
    starts, completed = {}, collections.defaultdict(list)
    last_end, gaps = {}, collections.defaultdict(list)
    queue_events = collections.defaultdict(lambda: {"idle": 0, "busy": 0})

    for event in events:
        timestamp = event["monotonic_ns"]
        identity = tuple(event[key] for key in IDENTITY)
        queue = tuple(event[key] for key in ("process", "device", "queue"))
        kind = event["event"]
        if kind == "job_begin":
            if identity in starts:
                errors.append(f"duplicate job_begin for {identity}")
            else:
                starts[identity] = (timestamp, queue)
        elif kind == "job_end":
            if identity not in starts:
                errors.append(f"orphan job_end for {identity}")
                continue
            start, start_queue = starts.pop(identity)
            if start_queue != queue:
                errors.append(f"queue identity changed for {identity}")
                continue
            if timestamp < start:
                errors.append(f"negative job duration for {identity}")
                continue
            completed[queue].append(timestamp - start)
            if queue in last_end:
                gap = start - last_end[queue]
                if gap < 0:
                    errors.append(f"overlapping host-observed jobs on queue {queue}")
                else:
                    gaps[queue].append(gap)
            last_end[queue] = timestamp
        elif kind == "queue_idle":
            queue_events[queue]["idle"] += 1
        elif kind == "queue_busy":
            queue_events[queue]["busy"] += 1

    for identity in starts:
        errors.append(f"unclosed job_begin for {identity}")

    queues = {}
    for queue in sorted(set(completed) | set(queue_events)):
        key = "/".join(queue)
        durations = completed[queue]
        queues[key] = {
            "completed_jobs": len(durations),
            "host_observed_job_interval": _stats(durations),
            "host_observed_inter_job_gap": _stats(gaps[queue]),
            "transition_counts": dict(queue_events[queue]),
        }

    # Compare only queues within the same process/device scope. Averages are
    # host-observed event intervals, not GPU service times or utilization.
    scopes = collections.defaultdict(list)
    for queue, durations in completed.items():
        if durations:
            scopes[queue[:2]].append((queue, durations))
    assessments = []
    for scope, rows in sorted(scopes.items()):
        eligible = [(queue, values) for queue, values in rows if len(values) >= min_jobs]
        if len(eligible) < 2:
            assessments.append({
                "scope": "/".join(scope), "status": "insufficient_evidence",
                "reason": f"At least two queues with {min_jobs} completed jobs each are required.",
                "queues_compared": len(eligible),
            })
            continue
        means = [statistics.mean(values) for _, values in eligible]
        positive = [value for value in means if value > 0]
        if not positive:
            ratio = 1.0
        else:
            ratio = max(positive) / min(positive)
        total_jobs = sum(len(values) for _, values in eligible)
        distribution = []
        for queue, values in eligible:
            distribution.append({
                "queue": "/".join(queue),
                "completed_jobs": len(values),
                "job_count_share": round(len(values) / total_jobs, 4),
                "mean_host_interval_ns": round(statistics.mean(values), 2),
            })
        if ratio >= imbalance_ratio:
            status = "possible_host_observed_imbalance"
            recommendation = (
                "Review workload routing and collect synchronized producer-side "
                "evidence before considering a scheduling-policy change."
            )
            confidence = "low"
        else:
            status = "no_threshold_exceeded"
            recommendation = "No scheduling change is recommended from this trace."
            confidence = "low"
        assessments.append({
            "scope": "/".join(scope), "status": status,
            "mean_interval_ratio_max_to_min": round(ratio, 4),
            "threshold": imbalance_ratio, "minimum_jobs_per_queue": min_jobs,
            "queues": distribution, "recommendation": recommendation,
            "confidence": confidence,
        })

    return {
        "schema": "quasar.xpc06.advisor", "version": 1,
        "input_schema": SCHEMA, "input_version": 1,
        "valid_events": len(events), "queues": queues,
        "scheduling_assessments": assessments,
        "evidence_limits": [
            "Intervals are host-observed timestamp differences from the trace producer.",
            "They are not GPU execution durations, GPU utilization, queue hardware occupancy, or scheduler counters.",
            "Cross-queue comparisons are descriptive and do not establish causality or unfairness.",
            "Recommendations are advisory only; no runtime policy or driver behavior is changed.",
        ],
        "errors": errors,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("trace")
    parser.add_argument("--min-jobs", type=int, default=4)
    parser.add_argument("--imbalance-ratio", type=float, default=2.0)
    args = parser.parse_args()
    try:
        result = analyze(args.trace, args.min_jobs, args.imbalance_ratio)
    except (OSError, ValueError) as exc:
        print(f"xpc06: {exc}", file=sys.stderr)
        return 2
    print(json.dumps(result, indent=2, sort_keys=True))
    return 1 if result["errors"] else 0


if __name__ == "__main__":
    sys.exit(main())
