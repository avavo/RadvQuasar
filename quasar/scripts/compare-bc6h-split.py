#!/usr/bin/env python3
"""Compare split BC6H sampling against the RGBA16F fallback on an Android device."""
import argparse
import array
import hashlib
import json
import math
import re
import shlex
import subprocess
import tempfile
import time
import uuid
from pathlib import Path

CASES = ("tiny", "float", "floatview", "linear", "mip", "mipfilter", "volume", "swizzle",
         "imagecopy", "blockcopy", "gather-r", "gather-g", "gather-b", "gather-a",
         "gather-swizzle", "sample-grad", "sample-bias", "border-white",
         "border-black", "border-swizzle", "aniso", "min", "max", "array",
         "padded", "unaligned", "multiregion")
FAULTS = ("GHG_S", "GTO_S", "GPF_S", "GCF_S", "GRH_S", "GRF_S")


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--adb", default="adb")
    ap.add_argument("--serial", required=True)
    ap.add_argument("--driver", type=Path, required=True)
    ap.add_argument("--probe-dir", type=Path, required=True)
    ap.add_argument("--output", type=Path, required=True)
    ap.add_argument("--cases", nargs="+", choices=CASES, default=CASES)
    ap.add_argument("--nonuniform", action="store_true", help="Also compare mixed BC6H and ordinary descriptor arrays")
    args = ap.parse_args()
    adb = [args.adb, "-s", args.serial]

    def call(parts, timeout=60):
        return subprocess.run(adb + parts, capture_output=True, timeout=timeout)

    def shell(command):
        p = call(["shell", command])
        if p.returncode:
            raise RuntimeError((p.stdout + p.stderr).decode(errors="replace"))
        return p.stdout.decode(errors="replace")

    def faults():
        raw = shell("cat /sys/kernel/gpu/gpu_info")
        values = dict(re.findall(r'"(GHG_S|GTO_S|GPF_S|GCF_S|GRH_S|GRF_S)"\s*:\s*"(\d+)"', raw))
        if len(values) != len(FAULTS):
            raise RuntimeError("GPU fault counters unavailable")
        return values

    def sha(path):
        return hashlib.sha256(path.read_bytes()).hexdigest()

    def capture(command, remote):
        process = subprocess.Popen(adb + ["shell", command], stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        deadline = time.monotonic() + 75
        try:
            while process.poll() is None:
                time.sleep(0.5)
                if process.poll() is not None:
                    break
                rows = shell("ps -A -o PID,RSS,NAME | grep -E 'vk-bcn-pattern|vk-nonuniform' || true")
                for row in rows.splitlines():
                    fields = row.split()
                    if len(fields) != 3 or not fields[0].isdigit() or not fields[1].isdigit():
                        continue
                    pid, rss = map(int, fields[:2])
                    if rss > 600000 and remote in shell("cat /proc/%d/cmdline | tr '\\000' ' '" % pid):
                        shell("kill -9 %d" % pid)
                        raise RuntimeError("Probe exceeded 600 MB RSS")
                if time.monotonic() > deadline:
                    raise RuntimeError("Probe timed out")
            out, err = process.communicate(timeout=5)
            return process.returncode, (out + err).decode(errors="replace")
        finally:
            if process.poll() is None:
                process.kill()

    model = shell("getprop ro.product.model").strip()
    active = shell("ps -A -o NAME")
    if any(name in active for name in ("com.winlator", "com.faux.vktest", "eden_emulator")):
        raise RuntimeError("A graphics workload is active")
    initial = faults()
    remote = "/data/local/tmp/quasar-bc6h-pair-" + uuid.uuid4().hex[:12]
    report = {"model": model, "driver_sha256": sha(args.driver), "initial_faults": initial,
              "tolerance": {"absolute": 2e-7, "relative": 1e-6}, "cases": []}
    args.output.parent.mkdir(parents=True, exist_ok=True)

    def save():
        args.output.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")

    shell("mkdir -p %s/rgba %s/split" % (remote, remote))
    try:
        inputs = [(args.driver, "candidate.so")]
        inputs += [(p, p.name) for p in args.probe_dir.iterdir()
                   if p.name in ("vk-bcn-pattern-probe", "vk-nonuniform-filter-probe") or p.suffix == ".spv"]
        if not any(name == "vk-bcn-pattern-probe" for _, name in inputs):
            raise RuntimeError("Probe executable missing")
        for path, name in inputs:
            p = call(["push", str(path), remote + "/" + name])
            if p.returncode or shell("sha256sum " + remote + "/" + name).split()[0] != sha(path):
                raise RuntimeError("Push verification failed: " + name)
        shell("chmod 700 " + remote + "/vk-bcn-pattern-probe")
        if args.nonuniform:
            if not any(name == "vk-nonuniform-filter-probe" for _, name in inputs):
                raise RuntimeError("Nonuniform probe executable missing")
            shell("chmod 700 " + remote + "/vk-nonuniform-filter-probe")
        with tempfile.TemporaryDirectory() as temp:
            for fmt in ("bc6u", "bc6s"):
                for case in args.cases:
                    files = []
                    skipped = False
                    for mode, enabled in (("rgba", 0), ("split", 1)):
                        if faults() != initial:
                            raise RuntimeError("GPU fault counters changed")
                        env = ["MESA_SHADER_CACHE_DISABLE=true", "RADV_XCLIPSE_ADPF=0", "QUASAR_LOG=0",
                               "QUASAR_BC6H_TRACE=1", "QUASAR_BC6H_SPLIT=%d" % enabled,
                               "BCN_PAIRED_BC6H=1", "TMPDIR=" + remote + "/" + mode]
                        cmd = shlex.join(["timeout", "-s", "KILL", "60", "env", *env,
                                          remote + "/vk-bcn-pattern-probe", remote + "/candidate.so",
                                          remote, fmt, case])
                        code, log = capture(cmd, remote)
                        if code == 3 and "bcn_pattern=SKIP" in log:
                            report["cases"].append({"format": fmt, "case": case, "status": "SKIP",
                                                    "reason": "The device did not advertise the required format feature"})
                            save()
                            print(fmt, case, "SKIP", flush=True)
                            skipped = True
                            break
                        expected = "split=1" if enabled and case not in ("floatview", "tiny") else "split=0"
                        if code or "bcn_capture=READY" not in log or expected not in log or faults() != initial:
                            raise RuntimeError("%s %s %s failed (%d): %s" % (fmt, case, mode, code, log[-1800:]))
                        local = Path(temp) / (mode + ".rgba")
                        p = call(["pull", remote + "/" + mode + "/" + fmt + "-" + case + ".rgba", str(local)])
                        if p.returncode:
                            raise RuntimeError("Readback pull failed")
                        files.append(local.read_bytes())
                    if skipped:
                        continue
                    if len(files[0]) != len(files[1]) or len(files[0]) % 16:
                        raise RuntimeError("Readback size mismatch")
                    a, b = array.array("f"), array.array("f")
                    a.frombytes(files[0]); b.frombytes(files[1])
                    bad = 0
                    max_delta = 0.0
                    for x, y in zip(a, b):
                        if not math.isfinite(x) or not math.isfinite(y):
                            bad += 1
                            continue
                        max_delta = max(max_delta, abs(x - y))
                        bad += not math.isclose(x, y, rel_tol=1e-6, abs_tol=2e-7)
                    record = {"format": fmt, "case": case, "channels": len(a), "mismatches": bad,
                              "max_abs_delta": max_delta, "rgba_sha256": hashlib.sha256(files[0]).hexdigest(),
                              "split_sha256": hashlib.sha256(files[1]).hexdigest()}
                    report["cases"].append(record)
                    save()
                    print(fmt, case, "PASS" if not bad else "FAIL", "max_delta", max_delta, flush=True)
        if args.nonuniform:
            hashes = []
            for enabled in (0, 1):
                env = ["MESA_SHADER_CACHE_DISABLE=true", "RADV_XCLIPSE_ADPF=0", "QUASAR_LOG=0",
                       "QUASAR_BC6H_TRACE=1", "QUASAR_BC6H_SPLIT=%d" % enabled]
                cmd = shlex.join(["timeout", "-s", "KILL", "60", "env", *env,
                                  remote + "/vk-nonuniform-filter-probe", remote + "/candidate.so", remote, "--bc6h"])
                code, log = capture(cmd, remote)
                if code == 3 and "nonuniform_filter=SKIP" in log:
                    report["nonuniform"] = {"status": "SKIP", "reason": "Nonuniform descriptor indexing unavailable"}
                    break
                match = re.search(r"nonuniform_bc6h=CAPTURE hash=([0-9a-f]+) guards=0", log)
                if code or not match or (enabled and "split=1" not in log) or faults() != initial:
                    raise RuntimeError("Nonuniform probe failed (%d): %s" % (code, log[-1800:]))
                hashes.append(match.group(1))
            else:
                report["nonuniform"] = {"status": "PASS" if hashes[0] == hashes[1] else "FAIL", "hashes": hashes}
            save()
            print("nonuniform", report["nonuniform"]["status"], flush=True)
        report["final_faults"] = faults()
        failed = any(r.get("mismatches", 0) for r in report["cases"]) or report.get("nonuniform", {}).get("status") == "FAIL"
        skipped = any(r.get("status") == "SKIP" for r in report["cases"]) or report.get("nonuniform", {}).get("status") == "SKIP"
        report["status"] = "FAIL" if failed else "PASS_WITH_SKIPS" if skipped else "PASS"
        save()
        return int(failed)
    except Exception as exc:
        report["status"] = "STOPPED"
        report["error"] = str(exc)
        save()
        raise
    finally:
        shell("rm -rf " + remote)


if __name__ == "__main__":
    raise SystemExit(main())
