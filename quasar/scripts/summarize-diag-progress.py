"""Summarize one diagnostic PID without publishing guest ENV or private paths.

Progress in a bounded capture is not a stability pass or proof of a hang fix.
"""
import argparse
import hashlib
import json
import re
from pathlib import Path

VERSIONS = {"diag3", "diag3-queueavail", "rdr2-diag3", "diag4-uf0", "diag4-uf1", "diag5-prolog", "diag6-hang", "diag7-split"}
FIELD = re.compile(r"\b([a-z][a-z0-9_]*)=(\d+)\b")
MARKER = re.compile(r"QUASAR_DIAG(?::|\s)\s*(READY|STAT_RING|STAT_SYS|FAULT|STALL|FIRST_TIMEOUT)\s+(.*)$")


def summarize(paths, pid):
    if pid <= 0:
        raise ValueError("PID must be positive")
    ready = set()
    systems = {}
    rings = {}
    failures = set()
    sources = []
    for path in paths:
        blob = path.read_bytes()
        sources.append({"name": path.name, "sha256": hashlib.sha256(blob).hexdigest()})
        for line in blob.decode("utf-8-sig", errors="replace").splitlines():
            if re.search(r"ENV:|Env Vars|\benv:", line):
                continue
            match = MARKER.search(line)
            if not match:
                continue
            kind, payload = match.groups()
            fields = {k: int(v) for k, v in FIELD.findall(payload)}
            if fields.get("pid") != pid:
                continue
            if kind == "READY":
                version = re.search(r"\bversion=([^\s]+)", payload)
                if version and version[1] in VERSIONS:
                    ready.add((version[1], fields.get("mono_ns", 0)))
            elif kind == "STAT_SYS" and "mono_ns" in fields:
                counters = {k: int(v) for k, v in re.findall(r'"(GTO_S|GPF_S)":"(\d+)"', payload)}
                systems[fields["mono_ns"]] = (fields, counters)
            elif kind == "STAT_RING" and all(k in fields for k in ("mono_ns", "ctx", "ip", "ring", "submits", "done")):
                key = (fields["ctx"], fields["ip"], fields["ring"])
                rings.setdefault(key, {})[fields["mono_ns"]] = fields
            elif kind in ("FAULT", "STALL", "FIRST_TIMEOUT"):
                failures.add((kind, payload))
    # STAT_RING currently has no mono_ns: derive neither timestamps nor rates from it.
    # Its samples are collected separately, in file order, for completion counts only.
    for path in paths:
        for line in path.read_text(encoding="utf-8-sig", errors="replace").splitlines():
            if re.search(r"ENV:|Env Vars|\benv:", line):
                continue
            match = MARKER.search(line)
            if not match or match[1] != "STAT_RING":
                continue
            fields = {k: int(v) for k, v in FIELD.findall(match[2])}
            if fields.get("pid") != pid or "mono_ns" in fields:
                continue
            if all(k in fields for k in ("ctx", "ip", "ring", "submits", "done")):
                key = (fields["ctx"], fields["ip"], fields["ring"])
                samples = rings.setdefault(key, {})
                samples[(fields["submits"], fields["done"])] = fields
    ring_summary = []
    for (ctx, ip, ring), samples in sorted(rings.items()):
        values = list(samples.values())
        ring_summary.append({"ctx": ctx, "ip": ip, "ring": ring,
                             "samples": len(values),
                             "max_submits": max(v["submits"] for v in values),
                             "min_done": min(v["done"] for v in values),
                             "max_done": max(v["done"] for v in values),
                             "max_oldest_pending_ms": max(v.get("oldest_pending_ms", 0) for v in values)})
    times = sorted(systems)
    counters = {}
    for key in ("GTO_S", "GPF_S"):
        values = [v[1][key] for v in systems.values() if key in v[1]]
        if values:
            counters[key] = {"min": min(values), "max": max(values)}
    last = systems[times[-1]][0] if times else {}
    progresses = any(r["max_done"] > r["min_done"] for r in ring_summary)
    has_failures = bool(failures) or any(v["max"] > v["min"] for v in counters.values())
    return {"pid": pid, "sources": sources, "versions": sorted({r[0] for r in ready}),
            "system_samples": len(times),
            "observed_stat_seconds": round((times[-1] - times[0]) / 1e9, 3) if len(times) > 1 else None,
            "counter_ranges": counters, "rings": ring_summary,
            "last_gpu_bytes": last.get("sgpu_bytes"), "last_gpu_populated_bytes": last.get("sgpu_populated"),
            "fault_or_stall_markers": len(failures),
            "status": "FAILURE_OBSERVED" if has_failures else
                      "PROGRESS_OBSERVED_NO_RECORDED_FAILURE" if ready and progresses and len(times) > 1 else "INSUFFICIENT_CAPTURE",
            "hang_fix_proven": 0, "stability_pass": 0,
            "scope": "One PID, bounded diagnostic capture; no gameplay timing, FPS or visual correctness inferred."}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", type=Path, nargs="+")
    parser.add_argument("--pid", type=int, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    result = summarize(args.logs, args.pid)
    args.output.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(f"diag_progress={result['status']} pid={args.pid} system_samples={result['system_samples']} fix_proven=0")


if __name__ == "__main__":
    main()
