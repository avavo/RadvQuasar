#!/usr/bin/env python3
"""Memory/sync investigation driver for Quasar diag3 runs (and Samsung-driver controls).

  memsync.py start     --label L [--duration 2400] [--match REGEX]
  memsync.py collect   --label L [--package com.ludashi.benchmark]
  memsync.py snapshot  --label NEW --source-label L [--package com.ludashi.benchmark]
  memsync.py summarize <capture-dir>

start   pushes quasar/scripts/memsync-sampler-device.sh and runs it detached on the device
        (1 Hz, uid 2000). It records the device clock so collect can cut logcat at that point.
snapshot captures the same evidence without stopping the sampler or logcat writers.
collect stops the sampler, pulls its output, dumps logcat (all buffers) since start, pulls the
        diag3 per-process files named in READY lines (run-as, the app must be debuggable) and
        writes summary.json. Raw logs stay in quasar/build-memsync-capture-<label>/ (ignored by
        git: they contain other apps' logs). Nothing on the device is closed, cleared or killed
        except the sampler started by `start`.
summarize parses an existing capture directory again.
"""
import argparse
import hashlib
import json
import re
import shlex
import statistics
import subprocess
import sys
import time
from pathlib import Path

ADB = r"C:\Users\usuario\Downloads\platform-tools\adb.exe"
SERIAL = "RQCWC05E23D"
REPO = Path(__file__).resolve().parents[2]
DEVICE_SCRIPT = "/data/local/tmp/memsync-sampler-device.sh"
DIAG_VERSION = r"(?:diag3(?:-(?:avail|queueavail))?|rdr2-diag3|diag4-uf[01])"


def diagnostic_paths(text, package):
    prefixes = (f"/data/user/0/{package}/", f"/data/data/{package}/")

    def allowed(path, suffix):
        return (path.startswith(prefixes) and ".." not in Path(path).parts and
                bool(re.fullmatch(r"/[A-Za-z0-9_./-]+/" + suffix, path)))

    logs = sorted(set(re.findall(r"READY version=" + DIAG_VERSION + r" .*? file=(/\S+\.log)", text)))
    logs = [p for p in logs if allowed(p, r"quasar-" + DIAG_VERSION + r"-\d+\.log")]
    blobs = {}
    for size, expected, error, path in re.findall(
            r"BLOB pid=\d+ tag=[A-Za-z0-9_-]+ bytes=(\d+) expected=(\d+) errno=(\d+) file=(/\S+\.bin)", text):
        if error == "0" and size == expected and 0 < int(size) <= 64 << 20 and allowed(
                path, r"quasar-rdr2-diag3-\d+-\d+-[A-Za-z0-9_-]+\.bin"):
            blobs[path] = int(size)
    return logs, blobs


def adb(*args, check=True, text=True, binary=False):
    cmd = [ADB, "-s", SERIAL, *args]
    res = subprocess.run(cmd, capture_output=True, text=not binary,
                         encoding=None if binary else "utf-8", errors=None if binary else "replace")
    if check and res.returncode:
        raise SystemExit(f"adb failed: {' '.join(args)}\n{res.stderr}")
    return res.stdout


def capture_dir(label):
    if not re.fullmatch(r"[A-Za-z0-9_-]{1,64}", label):
        raise SystemExit("invalid label")
    return REPO / "quasar" / f"build-memsync-capture-{label}"


def cmd_start(args):
    out = capture_dir(args.label)
    if out.exists():
        raise SystemExit(f"refusing to reuse {out}")
    dev_dir = f"/data/local/tmp/memsync-{args.label}"
    if adb("shell", f"if [ -e {dev_dir} ]; then echo EXISTS; fi").strip():
        raise SystemExit(f"refusing to reuse device directory {dev_dir}")
    out.mkdir(parents=True)
    adb("push", str(REPO / "quasar" / "scripts" / "memsync-sampler-device.sh"), DEVICE_SCRIPT)
    start = adb("shell", "date '+%m-%d %H:%M:%S.000'").strip()
    remote = (f"nohup sh {DEVICE_SCRIPT} {dev_dir} {int(args.duration)} 1 {shlex.quote(args.match)} "
              f"> /dev/null 2>&1 &")
    subprocess.Popen([ADB, "-s", SERIAL, "shell", remote], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(2)
    pid = adb("shell", f"cat {dev_dir}/sampler.pid", check=False).strip()
    meta = {"label": args.label, "device_dir": dev_dir, "logcat_since": start, "sampler_pid": pid,
            "duration_s": args.duration, "match": args.match, "started_host": time.strftime("%Y-%m-%d %H:%M:%S")}
    (out / "capture-meta.json").write_text(json.dumps(meta, indent=2) + "\n", encoding="utf-8")
    print(f"sampler started pid={pid} device_dir={dev_dir} logcat_since='{start}'")


def cmd_collect(args):
    out = capture_dir(args.label)
    meta = json.loads((out / "capture-meta.json").read_text(encoding="utf-8"))
    dev_dir = meta["device_dir"]
    if not getattr(args, "snapshot", False):
        pid = adb("shell", f"cat {dev_dir}/sampler.pid 2>/dev/null", check=False).strip()
        if pid.isdigit():
            command = adb("shell", f"cat /proc/{pid}/cmdline 2>/dev/null", check=False).replace("\0", " ")
            if DEVICE_SCRIPT in command and dev_dir in command:
                adb("shell", f"kill {pid}", check=False)
        # Persistent logcat writers started next to this sampler, if any.
        adb("shell", f"pkill -f 'logcat .*{dev_dir}/'", check=False)
    adb("pull", f"{dev_dir}/.", str(out / "device"), check=False)
    logcat_bytes = adb("logcat", "-d", "-b", "all", "-v", "threadtime", "-T", meta["logcat_since"],
                       check=False, binary=True)
    (out / "logcat-all.txt").write_bytes(logcat_bytes)
    logcat_texts = [logcat_bytes.decode("utf-8", errors="replace")]
    logcat_texts.extend(f.read_text(encoding="utf-8", errors="replace")
                       for f in sorted((out / "device").glob("logcat-*.txt*")))
    files, _ = diagnostic_paths("\n".join(logcat_texts), args.package)
    pulled = []
    missing = []
    for path in files:
        result = subprocess.run([ADB, "-s", SERIAL, "exec-out", "run-as", args.package, "cat", path],
                                capture_output=True, timeout=45)
        if result.returncode:
            result = subprocess.run([ADB, "-s", SERIAL, "exec-out", "cat", path], capture_output=True)
        data = result.stdout if result.returncode == 0 else b""
        if data and b"QUASAR_DIAG " in data:
            target = out / "diag-files" / Path(path).name
            target.parent.mkdir(exist_ok=True)
            target.write_bytes(data)
            pulled.append(str(target.name))
            logcat_texts.append(data.decode("utf-8", errors="replace"))
        else:
            missing.append({"path": path, "reason": "unavailable; not a diagnostic log"})
    _, blob_paths = diagnostic_paths("\n".join(logcat_texts), args.package)
    blobs, missing_blobs = [], []
    for path, expected in sorted(blob_paths.items()):
        result = subprocess.run([ADB, "-s", SERIAL, "exec-out", "run-as", args.package, "cat", path],
                                capture_output=True, timeout=45)
        if result.returncode == 0 and len(result.stdout) == expected:
            target = out / "diag-blobs" / Path(path).name
            target.parent.mkdir(exist_ok=True)
            target.write_bytes(result.stdout)
            blobs.append({"name": target.name, "bytes": expected,
                          "sha256": hashlib.sha256(result.stdout).hexdigest()})
        else:
            missing_blobs.append({"path": path, "expected": expected, "received": len(result.stdout),
                                  "returncode": result.returncode})
    meta["collected_host"] = time.strftime("%Y-%m-%d %H:%M:%S")
    meta["diag_files"] = pulled
    meta["diag_files_unavailable"] = missing
    meta["diag_blobs"] = blobs
    meta["diag_blobs_unavailable"] = missing_blobs
    (out / "capture-meta.json").write_text(json.dumps(meta, indent=2) + "\n", encoding="utf-8")
    summary = summarize(out)
    print(json.dumps(summary["report"], indent=2))


def cmd_snapshot(args):
    source = capture_dir(args.source_label)
    out = capture_dir(args.label)
    if out.exists():
        raise SystemExit(f"refusing to reuse {out}")
    meta = json.loads((source / "capture-meta.json").read_text(encoding="utf-8"))
    meta["snapshot_source"] = args.source_label
    out.mkdir(parents=True)
    (out / "capture-meta.json").write_text(json.dumps(meta, indent=2) + "\n", encoding="utf-8")
    args.snapshot = True
    cmd_collect(args)


# ---------------------------------------------------------------- parsing

KV = re.compile(r"(\w+)=(\[[^\]]*\]|\S+)")


def kv(text):
    return {k: v for k, v in KV.findall(text)}


def parse_samples(path):
    ticks, procs = [], []
    if not path.exists():
        return ticks, procs
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        if line.startswith("TICK "):
            ticks.append(kv(line[5:]))
        elif line.startswith("PROC "):
            procs.append(kv(line[5:]))
    return ticks, procs


def num(value, default=None):
    try:
        return float(str(value).strip("[]"))
    except (TypeError, ValueError):
        return default


def psi_avg10(text):
    m = re.search(r"avg10=([\d.]+)", text or "")
    return float(m.group(1)) if m else None


def series_stats(values):
    values = [v for v in values if v is not None]
    if not values:
        return None
    return {"n": len(values), "min": min(values), "max": max(values), "first": values[0], "last": values[-1],
            "median": statistics.median(values)}


def slope_per_min(points):
    """Least-squares slope of (t_seconds, value) in value units per minute."""
    pts = [(t, v) for t, v in points if t is not None and v is not None]
    if len(pts) < 3:
        return None
    mt = sum(t for t, _ in pts) / len(pts)
    mv = sum(v for _, v in pts) / len(pts)
    den = sum((t - mt) ** 2 for t, _ in pts)
    return None if not den else 60.0 * sum((t - mt) * (v - mv) for t, v in pts) / den


DIAG = re.compile(r"QUASAR_DIAG: (.*)$|^QUASAR_DIAG (.*)$")


def diag_lines(texts):
    seen, lines = set(), []
    for text in texts:
        for raw in text.splitlines():
            m = DIAG.search(raw)
            if not m:
                continue
            body = (m.group(1) or m.group(2)).strip()
            if body in seen:
                continue
            seen.add(body)
            lines.append(body)
    return lines


def summarize(out):
    out = Path(out)
    ticks, procs = parse_samples(out / "device" / "samples.txt")
    texts = []
    if (out / "logcat-all.txt").exists():
        texts.append((out / "logcat-all.txt").read_text(encoding="utf-8", errors="replace"))
    for f in sorted((out / "diag-files").glob("*.log")) if (out / "diag-files").exists() else []:
        texts.append(f.read_text(encoding="utf-8", errors="replace"))
    for f in sorted((out / "device").glob("logcat-*.txt*")) if (out / "device").exists() else []:
        texts.append(f.read_text(encoding="utf-8", errors="replace"))
    lines = diag_lines(texts)
    logcat_files = [out / "logcat-all.txt"] + (sorted((out / "device").glob("logcat-*.txt*"))
                                              if (out / "device").exists() else [])
    logcat = "\n".join(f.read_text(encoding="utf-8", errors="replace") for f in logcat_files if f.exists())

    report = {"capture": out.name}
    # --- system memory
    t0 = num(ticks[0].get("realtime")) if ticks else None
    report["system"] = {
        "ticks": len(ticks),
        "MemAvailable_kB": series_stats([num(t.get("MemAvailable")) for t in ticks]),
        "SwapFree_kB": series_stats([num(t.get("SwapFree")) for t in ticks]),
        "sgpu_total_bytes": series_stats([num(t.get("sgpu_total")) for t in ticks]),
        "gpu_info_values": sorted({t.get("gpu_info", "") for t in ticks}),
        "psi_mem_avg10": series_stats([psi_avg10(t.get("psi_mem")) for t in ticks]),
    }
    # --- per process
    by_pid = {}
    for p in procs:
        by_pid.setdefault(p.get("pid"), []).append(p)
    proc_report = {}
    for pid, rows in by_pid.items():
        pts_rss = [(num(r.get("realtime")) - t0 if t0 else None, num(r.get("VmRSS"))) for r in rows]
        pts_gpu = [(num(r.get("realtime")) - t0 if t0 else None, num(r.get("sgpu_mem_info"))) for r in rows]
        swapped = []
        for r in rows:
            m = re.search(r"(\d+) buffers, (\d+) bytes, (\d+) bytes populated", r.get("sgpu_summary", ""))
            if m and int(m.group(3)) < int(m.group(2)):
                swapped.append({"realtime": r.get("realtime"), "bytes": int(m.group(2)), "populated": int(m.group(3))})
        bufs = []
        for r in rows:
            m = re.search(r"(\d+) buffers", r.get("sgpu_summary", ""))
            bufs.append(int(m.group(1)) if m else None)
        proc_report[pid] = {
            "name": rows[0].get("Name"), "samples": len(rows),
            "first_realtime": rows[0].get("realtime"), "last_realtime": rows[-1].get("realtime"),
            "VmRSS_kB": series_stats([num(r.get("VmRSS")) for r in rows]),
            "VmSwap_kB": series_stats([num(r.get("VmSwap")) for r in rows]),
            "sgpu_mem_info_bytes": series_stats([num(r.get("sgpu_mem_info")) for r in rows]),
            "sgpu_buffers": series_stats(bufs),
            "rss_slope_kB_per_min": slope_per_min(pts_rss),
            "sgpu_slope_bytes_per_min": slope_per_min(pts_gpu),
            "sgpu_swapped_out_samples": swapped[:20], "sgpu_swapped_out_count": len(swapped),
        }
    report["processes"] = proc_report

    # --- diag3 driver lines
    ready = [l for l in lines if l.startswith("READY ")]
    faults = [l for l in lines if l.startswith("FAULT ")]
    report["diag"] = {
        "ready": ready[:8],
        "faults": faults[:16],
        "forensic": [l for l in lines if l.startswith(("FORENSIC_", "STALL", "POSTMORTEM_", "GPU_PAGE_FAULT",
                                                      "KERNEL_GPU_INFO_CHANGED", "BO_DESTROY_REFERENCED",
                                                      "VA_REUSE_WHILE", "PAGE_FAULT_QUERY", "BPMD"))][:400],
    }
    stat_bo = [kv(l) for l in lines if l.startswith("STAT_BO ")]
    stat_vk = [l for l in lines if l.startswith("STAT_VK ")]
    stat_ring = [kv(l) for l in lines if l.startswith("STAT_RING ")]
    stat_sync = [l for l in lines if l.startswith("STAT_SYNC ")]
    by_diag_pid = {}
    for row in stat_bo:
        by_diag_pid.setdefault(row.get("pid"), []).append(row)
    driver = {}
    for pid, rows in by_diag_pid.items():
        pts = [(num(r.get("mono_ns")) / 1e9, num(r.get("live_bytes"))) for r in rows]
        driver[pid] = {
            "stat_samples": len(rows),
            "bo_live_bytes": series_stats([num(r.get("live_bytes")) for r in rows]),
            "bo_live_count": series_stats([num(r.get("live")) for r in rows]),
            "va_high": series_stats([num(r.get("va_high")) for r in rows]),
            "va32_high": series_stats([num(r.get("va32_high")) for r in rows]),
            "bo_live_slope_bytes_per_min": slope_per_min(pts),
            "destroy_pending_last": rows[-1].get("destroy_pending"),
            "destroy_ref_pending_last": rows[-1].get("destroy_ref_pending"),
            "va_reuse_pending_last": rows[-1].get("va_reuse_pending"),
            "last_stat_bo": rows[-1],
        }
        vk_rows = [l for l in stat_vk if f"pid={pid} " in l]
        driver[pid]["last_stat_vk"] = vk_rows[-1] if vk_rows else None
        sync_rows = [l for l in stat_sync if f"pid={pid} " in l]
        driver[pid]["last_stat_sync"] = sync_rows[-1] if sync_rows else None
        ring_rows = [r for r in stat_ring if r.get("pid") == pid]
        driver[pid]["max_inflight"] = max((int(r.get("inflight", 0)) for r in ring_rows), default=None)
        driver[pid]["max_oldest_pending_ms"] = max((int(r.get("oldest_pending_ms", 0)) for r in ring_rows), default=None)
    report["driver"] = driver

    # --- logcat events of interest (not diag)
    report["logcat"] = {
        "device_lost": [l for l in logcat.splitlines() if "DEVICE_LOST" in l and "QUASAR_DIAG" not in l][:12],
        "lmkd": [l for l in logcat.splitlines() if re.search(r"lowmemorykiller|lmkd.*[Kk]ill", l)][:30],
        "gpu_kernel": [l for l in logcat.splitlines() if re.search(r"sgpu|amdgpu|Swap-(in|out)", l)][:30],
    }
    report["hints"] = classify(report)
    summary = {"report": report}
    (out / "summary.json").write_text(json.dumps(summary, indent=2) + "\n", encoding="utf-8")
    return summary


def classify(report):
    """Evidence hints only; the RESULTS text assigns PROVEN/SUPPORTED/OPEN/REJECTED."""
    hints = []
    forensic = report["diag"]["forensic"]
    dep = [l for l in forensic if l.startswith(("FORENSIC_WAIT", "STALL_WAIT"))]
    if any("dep_fence=pending" in l for l in dep):
        hints.append("first busy CS waited on a materialized, unsignaled dependency (see at_submit provenance)")
    if any("dep_fence=signaled" in l for l in dep):
        hints.append("dependency already signaled while the CS was still busy: work was executing or stuck on the GPU")
    if any("POSTMORTEM_RESET" in l and "GUILTY" in l for l in forensic):
        hints.append("kernel reset the context as GUILTY: job timeout/recovery observed")
    if any(l.startswith("POSTMORTEM_END") and "completed_after_ms=-1" not in l for l in forensic):
        hints.append("a CS pending at the fault completed later: late completion, not a permanent hang")
    if any(l.startswith("GPU_PAGE_FAULT") for l in forensic):
        hints.append("GPU page fault recorded for this process (address mapped to live/freed BO in the line)")
    if any(l.startswith("KERNEL_GPU_INFO_CHANGED") for l in forensic):
        hints.append("sgpu HQM counters (hang/page-fault/timeout) changed during the run")
    for pid, p in report["processes"].items():
        if p["sgpu_swapped_out_count"]:
            hints.append(f"pid {pid}: sgpu reported unpopulated (swapped) GPU memory in {p['sgpu_swapped_out_count']} samples")
    for pid, d in report["driver"].items():
        if d.get("destroy_ref_pending_last") not in (None, "0"):
            hints.append(f"pid {pid}: BO destroyed while referenced by a pending CS ({d['destroy_ref_pending_last']})")
        if d.get("va_reuse_pending_last") not in (None, "0"):
            hints.append(f"pid {pid}: VA reused while earlier work was pending ({d['va_reuse_pending_last']})")
    if report["logcat"]["lmkd"]:
        hints.append("lmkd activity present in the window")
    return hints


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = parser.add_subparsers(dest="cmd", required=True)
    s = sub.add_parser("start")
    s.add_argument("--label", required=True)
    s.add_argument("--duration", type=int, default=2400)
    s.add_argument("--match", default=r"Cuphead\.exe|gta_sa\.exe")
    c = sub.add_parser("collect")
    c.add_argument("--label", required=True)
    c.add_argument("--package", default="com.ludashi.benchmark")
    n = sub.add_parser("snapshot")
    n.add_argument("--label", required=True)
    n.add_argument("--source-label", required=True)
    n.add_argument("--package", default="com.ludashi.benchmark")
    m = sub.add_parser("summarize")
    m.add_argument("capture", type=Path)
    args = parser.parse_args()
    if hasattr(args, "package") and not re.fullmatch(r"[A-Za-z0-9_]+(?:\.[A-Za-z0-9_]+)+", args.package):
        parser.error("invalid package")
    if args.cmd == "start":
        cmd_start(args)
    elif args.cmd == "collect":
        cmd_collect(args)
    elif args.cmd == "snapshot":
        cmd_snapshot(args)
    else:
        print(json.dumps(summarize(args.capture)["report"], indent=2))


if __name__ == "__main__":
    sys.exit(main())
