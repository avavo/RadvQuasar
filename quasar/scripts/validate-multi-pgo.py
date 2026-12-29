#!/usr/bin/env python3
"""Run the same synthetic checks on an exact combined-PGO Android ICD."""

import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import uuid

from pgo_profile import SCENES

SOC = {"540": "s5e8855", "940": "s5e9945"}
TOOLS = ("radv-icd-probe", "vkscenes", "mesh-task-probe", "bcn-probe", "bench-v056")


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--adb", type=Path, required=True)
    parser.add_argument("--serial", required=True)
    parser.add_argument("--gpu", choices=SOC, required=True)
    parser.add_argument("--driver", type=Path, required=True, help="Stripped Android ICD")
    parser.add_argument("--profile", type=Path, required=True)
    parser.add_argument("--probe-dir", type=Path, required=True,
                        help="Directory containing the Android probe binaries and spv/")
    parser.add_argument("--output", type=Path, required=True, help="New local evidence directory")
    args = parser.parse_args()
    adb = [str(args.adb), "-s", args.serial]

    def run(command, timeout=120, check=True):
        result = subprocess.run([*adb, *map(str, command)], capture_output=True, text=True,
                                encoding="utf-8", errors="replace", timeout=timeout)
        if check and result.returncode:
            raise RuntimeError(f"ADB failed: {result.stdout}\n{result.stderr}")
        return result

    def shell(command, **kwargs):
        return run(["shell", command], **kwargs)

    soc = shell("getprop ro.soc.model").stdout.strip()
    if soc != SOC[args.gpu]:
        parser.error(f"Expected {SOC[args.gpu]}, found {soc}")
    def temperatures():
        result = shell("dumpsys battery | grep -E '^  (level|temperature|AC powered|USB powered):'", check=False)
        return result.stdout.strip()

    thermal_before = temperatures()
    processes = shell("ps -A").stdout
    if re.search(r"winlator|re3\.exe|rdr2|ghostof|gta5\.exe", processes, re.I):
        parser.error("A game or Winlator is running; leave it undisturbed and retry later")
    for name in TOOLS:
        if not (args.probe_dir / name).is_file():
            parser.error(f"Missing probe: {name}")
    if not (args.probe_dir / "spv").is_dir():
        parser.error("Missing spv directory")
    args.output.mkdir(parents=True, exist_ok=False)
    remote = "/data/local/tmp/quasar-multipgo-" + uuid.uuid4().hex
    results = []
    created = False

    def test(name, command, marker):
        result = shell(f"cd {remote} && TMPDIR={remote} timeout -s KILL 45 {command}",
                       timeout=65, check=False)
        (args.output / (name + ".log")).write_text(
            result.stdout + "\nSTDERR\n" + result.stderr, encoding="utf-8")
        passed = result.returncode == 0 and marker in result.stdout
        results.append({"name": name, "exitCode": result.returncode,
                        "status": "PASS" if passed else "FAIL"})
        print(name, results[-1]["status"], flush=True)
        return passed

    try:
        shell(f"mkdir -m 700 {remote}")
        created = True
        run(["push", args.driver, remote + "/driver.so"])
        for name in TOOLS:
            run(["push", args.probe_dir / name, remote + "/" + name])
        run(["push", args.probe_dir / "spv", remote + "/spv"])
        shell(f"chmod 700 {remote}/radv-icd-probe {remote}/vkscenes "
              f"{remote}/mesh-task-probe {remote}/bcn-probe {remote}/bench-v056")
        remote_sha = shell(f"sha256sum {remote}/driver.so").stdout.split()[0]
        if remote_sha != sha(args.driver):
            raise RuntimeError("Transferred driver checksum mismatch")
        if not test("icd", "./radv-icd-probe ./driver.so", "Xclipse " + args.gpu):
            raise RuntimeError("The expected ICD did not initialize")
        for scene in SCENES:
            test("scene-" + scene, f"env QUASAR_SCENE_HASH_ONLY=1 ./vkscenes ./driver.so ./spv . {scene}",
                 f"SCENE {scene} status=DONE")
        for kind in ("mesh", "task"):
            test(kind, f"./mesh-task-probe ./driver.so ./spv {kind}", "mismatches=0")
        for fmt, mode in (("bc5", "tight"), ("bc6u", "floatview"), ("bc6s", "floatview"), ("bc7", "tight")):
            test(fmt, f"./bcn-probe ./driver.so ./spv {fmt} {mode}", f"bcn_pattern=PASS format={fmt}")
        if args.gpu == "940":
            test("bc7-exact", "env QUASAR_940_BCN_EXACT=1 ./bcn-probe ./driver.so ./spv bc7 tight",
                 "bcn_pattern=PASS format=bc7")
        for mode in ("draw", "stable", "fill"):
            test("record-" + mode, f"./bench-v056 ./driver.so ./spv {mode} 60 3 0 0", "BENCH_FRAME 59")
    finally:
        if created and re.fullmatch(r"/data/local/tmp/quasar-multipgo-[0-9a-f]{32}", remote):
            shell(f"rm -rf {remote}", check=False)
        report = {"deviceModel": shell("getprop ro.product.model").stdout.strip(),
                  "soc": soc, "gpu": "Xclipse " + args.gpu,
                  "librarySha256": sha(args.driver), "profileSha256": sha(args.profile),
                  "results": results, "gameValidated": False, "thermalControlsChanged": False,
                  "batterySnapshotBefore": thermal_before, "batterySnapshotAfter": temperatures()}
        (args.output / "validation.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({"passed": sum(r["status"] == "PASS" for r in results), "total": len(results)}))
    if not results or any(r["status"] != "PASS" for r in results):
        raise SystemExit(1)


if __name__ == "__main__":
    main()