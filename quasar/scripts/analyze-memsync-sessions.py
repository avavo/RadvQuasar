"""Correlate sampled HQM counters with per-PID diag3 allocation/submission counters.

Only diagnostic markers and kernel sampler records are emitted, never raw app ENV.
Global timeouts and CP state do not identify a guilty process. This is correlation.
"""
import argparse
import datetime as dt
import importlib.util
import json
import re
import statistics
from pathlib import Path

spec = importlib.util.spec_from_file_location("memsync", Path(__file__).with_name("memsync.py"))
memsync = importlib.util.module_from_spec(spec)
spec.loader.exec_module(memsync)
LOCAL = dt.timezone(dt.timedelta(hours=-3))


def local_time(seconds):
    return dt.datetime.fromtimestamp(seconds, LOCAL).isoformat(timespec="milliseconds")


def counter(text, key):
    match = re.search(rf'\b{key}["\s]*:["\s]*(\d+)', text or "")
    return int(match.group(1)) if match else None


def analyze(capture):
    capture = Path(capture)
    ticks, procs = memsync.parse_samples(capture / "device" / "samples.txt")
    events, resets = [], []
    previous = None
    for tick in ticks:
        value = counter(tick.get("gpu_info"), "GTO_S")
        when = memsync.num(tick.get("realtime"))
        if value is not None and when is not None:
            if previous and value != previous[1]:
                record = {"time": local_time(when), "realtime": when, "gto_before": previous[1],
                          "gto_after": value, "delta": value - previous[1],
                          "interval_since_previous_sample_s": when - previous[0],
                          "gpu_busy": tick.get("gpu_busy"), "MemAvailable_kB": tick.get("MemAvailable"),
                          "SwapFree_kB": tick.get("SwapFree"), "scope": "global; owner unknown"}
                (events if value > previous[1] else resets).append(record)
            previous = (when, value)
    texts = []
    for path in sorted((capture / "device").glob("logcat-*.txt*")):
        texts.append(path.read_text(encoding="utf-8", errors="replace"))
    for path in sorted((capture / "diag-files").glob("*.log")):
        texts.append(path.read_text(encoding="utf-8", errors="replace"))
    if (capture / "logcat-all.txt").exists():
        texts.append((capture / "logcat-all.txt").read_text(encoding="utf-8", errors="replace"))
    lines = memsync.diag_lines(texts)
    sessions = []
    for pid in sorted({p["pid"] for p in procs if p.get("pid") and p.get("Name") == "Cuphead.exe"}):
        samples = [p for p in procs if p.get("pid") == pid and p.get("Name") == "Cuphead.exe"]
        samples.sort(key=lambda p: float(p["realtime"]))
        start, end = float(samples[0]["realtime"]), float(samples[-1]["realtime"])
        markers = [line for line in lines if re.search(rf'\bpid={re.escape(pid)}\b', line)]
        ready = next((memsync.kv(line) for line in markers if line.startswith("READY ")), {})
        ready_real, ready_mono = memsync.num(ready.get("realtime_s")), memsync.num(ready.get("mono_ns"))
        anchors = []
        for line in markers:
            if line.startswith("STAT_VK "):
                row = memsync.kv(line)
                if row.get("real_ms") and row.get("mono_ns"):
                    anchors.append(float(row["real_ms"]) / 1000 - float(row["mono_ns"]) / 1e9)
        offset = statistics.median(anchors) if anchors else None

        def marker_time(row):
            if row.get("real_ms"):
                return float(row["real_ms"]) / 1000
            if offset is not None and row.get("mono_ns"):
                return offset + float(row["mono_ns"]) / 1e9
            if ready_real is not None and ready_mono is not None and row.get("mono_ns"):
                return ready_real + (float(row["mono_ns"]) - ready_mono) / 1e9
            return None

        bo = []
        for line in markers:
            if not line.startswith("STAT_BO "):
                continue
            row = memsync.kv(line)
            when = marker_time(row)
            if when is None:
                continue
            record = {"realtime": when, "time": local_time(when)}
            for key in ("live", "live_bytes", "va_live", "va_high", "va32_high", "cs",
                        "destroy_pending", "destroy_ref_pending", "va_reuse_pending"):
                if key in row:
                    record[key] = int(row[key])
            for kind in ("alloc", "import", "userptr", "virtual"):
                match = re.fullmatch(r"(\d+)/(\d+)-(\d+)/(\d+)", row.get(kind, ""))
                if match:
                    record[kind] = dict(zip(("create_count", "create_bytes", "destroy_count", "destroy_bytes"),
                                           map(int, match.groups())))
            bo.append(record)
        bo.sort(key=lambda p: p["realtime"])
        rates = []
        def rate_delta(cur, prev, key, elapsed):
            if key not in cur or key not in prev or cur[key] < prev[key]:
                return None
            return (cur[key] - prev[key]) / elapsed

        for prev, cur in zip(bo, bo[1:]):
            elapsed = cur["realtime"] - prev["realtime"]
            if elapsed <= 0:
                continue
            rate = {"time": cur["time"], "realtime": cur["realtime"], "elapsed_s": elapsed,
                    "cs_per_s": rate_delta(cur, prev, "cs", elapsed),
                    "live_bytes_delta": (cur["live_bytes"] - prev["live_bytes"]
                                         if "live_bytes" in cur and "live_bytes" in prev else None)}
            for key in ("create_count", "destroy_count", "create_bytes", "destroy_bytes"):
                rate[f"alloc_{key}_per_s"] = rate_delta(cur.get("alloc", {}), prev.get("alloc", {}), key, elapsed)
            rates.append(rate)
        peak_sample = max(samples, key=lambda p: memsync.num(p.get("sgpu_mem_info"), -1))
        peak = {"time": local_time(float(peak_sample["realtime"])), **peak_sample}
        session_events = [event for event in events if start <= event["realtime"] <= end]
        transitions = []
        for event in session_events:
            window = [rate for rate in rates if abs(rate["realtime"] - event["realtime"]) <= 4]
            transitions.append({"global_event": event, "nearby_bo_rates": window})
        sessions.append({"pid": pid, "version": ready.get("version"), "first_sample": local_time(start),
                         "last_sample": local_time(end), "sample_count": len(samples), "peak_kernel_gpu": peak,
                         "global_timeouts_observed": sum(event["delta"] for event in session_events),
                         "bo_first": bo[0] if bo else None, "bo_last": bo[-1] if bo else None,
                         "bo_peak_bytes": max((row.get("live_bytes", 0) for row in bo), default=None),
                         "bo_stats": bo, "rates": rates, "timeout_windows": transitions,
                         "stalls": [line for line in markers if line.startswith(("STALL ", "STALL_WAIT ", "STALL_REGS ", "STALL_CTX "))],
                         "faults": [line for line in markers if line.startswith("FAULT ")],
                         "scope": "observation window, not gameplay duration or proof of guilty context/leak"})
    return {"global_timeout_events": events, "global_counter_resets": resets, "sessions": sessions,
            "time_mapping": "America/Sao_Paulo UTC-03; STAT_VK real_ms anchors when available, READY coarse fallback"}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    if args.output.exists():
        parser.error("output exists")
    report = analyze(args.capture)
    args.output.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({"global_timeout_events": len(report["global_timeout_events"]), "sessions": [
        {k: session[k] for k in ("pid", "version", "first_sample", "last_sample", "global_timeouts_observed",
                                "bo_peak_bytes", "bo_last")} for session in report["sessions"]]}, indent=2))


if __name__ == "__main__":
    main()
