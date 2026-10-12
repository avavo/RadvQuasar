#!/usr/bin/env python3
"""Correlate controller input with CPU/GPU/memory activity of a Winlator session.

Input: the folder written by winlator-stutter-sampler.sh (samples.txt,
clock.txt, event0.bin), run on the device with `run-as com.winlator.vanilla`.
samples.txt holds one block per ~0.5 s: "T", "S <event0 size>", "G <gpu
governor>", /proc/self/stat of the sampling cat (its starttime is the sample
time: run-as cannot read /proc/uptime), gpu_busy, gpu_clock, gpu_max_clock,
4 cpufreq cur + 4 max, filtered /proc/vmstat + /proc/meminfo, then
/proc/<pid>/task/*/stat for every process of the Winlator uid.  event0.bin is
the fakeinput event file (struct input_event, 24 bytes, CLOCK_REALTIME
stamps); clock.txt gives the realtime/boottime offset.  Older runs without
per-sample time are spread evenly between clock.txt start and end.
Pull event0 with `adb exec-out`: `adb shell` rewrites LF to CRLF.
"""
import argparse
import struct
import sys
from collections import defaultdict

HZ = 100
EV_KEY = 1
BTN_NAMES = {304: "A", 305: "B", 307: "X", 308: "Y", 310: "LB", 311: "RB",
             314: "SELECT", 315: "START", 317: "LS", 318: "RS"}


def parse_stat(line):
    lp = line.index("(")
    rp = line.rindex(")")
    tid = int(line[:lp])
    comm = line[lp + 1:rp]
    f = line[rp + 2:].split()
    # f[0] = field 3 (state)
    return {
        "tid": tid, "comm": comm, "state": f[0], "ppid": int(f[1]),
        "majflt": int(f[9]), "utime": int(f[11]), "stime": int(f[12]),
        "vsize": int(f[20]), "cpu": int(f[36]),
    }


def parse_samples(path):
    """Each block: T, S <size>, fixed lines, then vmstat/meminfo/thread stats."""
    samples = []
    cur = None
    fixed = []
    with open(path, encoding="utf-8", errors="replace") as fh:
        for raw in fh:
            line = raw.rstrip("\n")
            if line == "T":
                if cur and "cpu_max" in cur:
                    samples.append(cur)
                cur = {"threads": [], "vm": {}, "mem": {}}
                fixed = []
                continue
            if cur is None:
                continue
            if line.startswith("S "):
                v = line[2:].strip()
                cur["size"] = int(v) if v else None
                continue
            if line.startswith("G "):
                cur["gov"] = line[2:].strip()
                continue
            # fixed lines: [/proc/self/stat of the sampling cat,] gpu busy,
            # gpu clock, gpu max, 4 cpufreq cur, 4 cpufreq max.  The cat's
            # starttime (field 22, ticks since boot) is the sample time, as
            # run-as cannot read /proc/uptime; runs without it use the index.
            if not fixed and line[:1].isdigit() and "(" in line and "(cat)" in line:
                st = line[line.rindex(")") + 2:].split()
                cur["uptime"] = int(st[19]) / HZ
                fixed.append("stat")
                continue
            want = 12 if fixed[:1] == ["stat"] else 11
            if len(fixed) < want and line.strip().isdigit():
                fixed.append(line.strip())
                if len(fixed) == want:
                    v = [int(x) for x in fixed[want - 11:]]
                    cur.setdefault("uptime", len(samples) * 0.25)
                    cur["gpu_busy"] = v[0]
                    cur["gpu_clk"] = v[1] // 1000
                    cur["gpu_max"] = v[2] // 1000
                    cur["cpu_cur"] = [x // 1000 for x in v[3:7]]
                    cur["cpu_max"] = [x // 1000 for x in v[7:11]]
                continue
            if line[:1].isdigit() and "(" in line:
                try:
                    cur["threads"].append(parse_stat(line))
                except (ValueError, IndexError):
                    pass
                continue
            if ":" in line:
                k, v = line.split(":", 1)
                try:
                    cur["mem"][k.strip()] = int(v.split()[0])
                except (ValueError, IndexError):
                    pass
                continue
            parts = line.split()
            if len(parts) == 2:
                try:
                    cur["vm"][parts[0]] = int(parts[1])
                except ValueError:
                    pass
    if cur and "cpu_max" in cur:
        samples.append(cur)
    return [s for s in samples if "uptime" in s]


def group_processes(threads):
    """Assign each thread to its process: contiguous runs sharing ppid+vsize."""
    out = {}
    leader = None
    key = None
    for t in threads:
        k = (t["ppid"], t["vsize"])
        if k != key:
            key = k
            leader = t
        out[t["tid"]] = (leader["tid"], leader["comm"])
    return out


def decode_events(path):
    data = open(path, "rb").read()
    evs = []
    for i in range(len(data) // 24):
        sec, usec, typ, code, val = struct.unpack_from("<qqHHi", data, i * 24)
        evs.append((i * 24, sec + usec / 1e6, typ, code, val))
    return evs


def read_clock(folder):
    """clock.txt: 'start uptime=<ticks> realtime=<s>' and 'end ... realtime=<s>'."""
    out = {}
    try:
        for line in open(f"{folder}/clock.txt", encoding="utf-8"):
            kv = dict(x.split("=", 1) for x in line.split()[1:] if "=" in x)
            out[line.split()[0]] = kv
    except OSError:
        pass
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("folder")
    ap.add_argument("--proc", default="re2.exe", help="substring of main-thread comm")
    ap.add_argument("--top", type=int, default=6)
    ap.add_argument("--presses", action="store_true", help="list key presses on the sample time axis")
    args = ap.parse_args()

    samples = parse_samples(f"{args.folder}/samples.txt")
    clock = read_clock(args.folder)
    start = clock.get("start", {})
    end = clock.get("end", {})
    # boottime seconds = realtime - off
    if start.get("uptime"):
        off = float(start["realtime"]) - int(start["uptime"]) / HZ
    elif start.get("realtime") and end.get("realtime") and len(samples) > 1:
        # old runs: no per-sample time; spread samples evenly between start and
        # end and express them on the realtime axis (off = 0)
        t0, t1 = float(start["realtime"]), float(end["realtime"])
        for i, smp in enumerate(samples):
            smp["uptime"] = t0 + (t1 - t0) * i / (len(samples) - 1)
        off = 0.0
    else:
        off = None
    if len(samples) < 2:
        sys.exit("not enough samples")

    try:
        events = decode_events(f"{args.folder}/event0.bin")
    except OSError:
        events = []

    # map each key event to the first sample whose recorded size covers it
    presses = defaultdict(list)
    sizes = [(s["uptime"], s.get("size") or 0) for s in samples]
    press_times = []
    for pos, ts, typ, code, val in events:
        if typ != EV_KEY or val != 1:
            continue
        name = BTN_NAMES.get(code, str(code))
        if off is not None:
            t = ts - off
            press_times.append((t, name))
            for up, _ in sizes:
                if up >= t:
                    presses[up].append(name)
                    break
            continue
        for up, size in sizes:
            if size >= pos + 24:
                presses[up].append(name)
                break
    if args.presses:
        for t, name in press_times:
            print(f"press {t:.3f} {name}")

    print("uptime   dt   gov  gpu%  gclk/max   cpu cur(L/M/M/X)  max(L/M/M/X)   game%  majflt swpin swpout availMB  keys | top threads")
    prev = samples[0]
    for s in samples[1:]:
        dt = s["uptime"] - prev["uptime"]
        if dt <= 0:
            prev = s
            continue
        pt = {t["tid"]: t for t in prev["threads"]}
        procs = group_processes(s["threads"])
        per = []
        game_ticks = 0
        game_maj = 0
        for t in s["threads"]:
            p = pt.get(t["tid"])
            if not p:
                continue
            d = (t["utime"] + t["stime"]) - (p["utime"] + p["stime"])
            m = t["majflt"] - p["majflt"]
            lead = procs.get(t["tid"], (0, "?"))
            if args.proc in lead[1]:
                game_ticks += d
                game_maj += m
            if d > 0 or m > 0:
                per.append((d, m, t["comm"], lead[1], t["cpu"], t["tid"]))
        per.sort(reverse=True)
        top = ", ".join(f"{c[:10]}/{tid}@{cpu}:{100 * d / HZ / dt:.0f}%" + (f"/mf{m}" if m else "")
                        for d, m, c, pc, cpu, tid in per[:args.top])
        vm, pv = s["vm"], prev["vm"]
        sw_in = vm.get("pswpin", 0) - pv.get("pswpin", 0)
        sw_out = vm.get("pswpout", 0) - pv.get("pswpout", 0)
        keys = ",".join(presses.get(s["uptime"], [])) or "-"
        print(f"{s['uptime']:13.2f} {dt:4.2f} {s.get('gov', '?')[:4]:4s} {s.get('gpu_busy', 0):4d} {s.get('gpu_clk', 0):4d}/{s.get('gpu_max', 0):4d} "
              f"{'/'.join(str(x) for x in s.get('cpu_cur', []))} {'/'.join(str(x) for x in s.get('cpu_max', []))} "
              f"{100 * game_ticks / HZ / dt:6.0f} {game_maj:6d} {sw_in:5d} {sw_out:6d} {s['mem'].get('MemAvailable', 0) // 1024:7d}  {keys:6s} | {top}")
        prev = s


if __name__ == "__main__":
    main()
