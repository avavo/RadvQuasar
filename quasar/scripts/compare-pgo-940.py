#!/usr/bin/env python3
"""Compare the 940 PGO build and opt-in ZPP against the same source baseline."""

import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import uuid

from pgo_profile import SCENES, temperature_snapshot

ROOT = Path(__file__).resolve().parents[2]


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--adb", type=Path, required=True)
    parser.add_argument("--serial", required=True)
    parser.add_argument("--baseline-build", type=Path, required=True)
    parser.add_argument("--candidate-build", type=Path, required=True)
    parser.add_argument("--harness", type=Path, required=True, help="Training output directory")
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--zpp-limit", type=int, choices=range(1, 8193), default=4096)
    args = parser.parse_args()
    source = ROOT / "quasar/radv-integration/vendored-mesa-v051/source.json"
    libraries = []
    for build in (args.baseline_build, args.candidate_build):
        manifest = json.loads((build / "quasar-radv-build-manifest.json").read_text(encoding="utf-8-sig"))
        library = build / "src/amd/vulkan/libvulkan_radeon.so"
        if manifest["sourceProfileSha256"].lower() != sha(source) or manifest["artifactSha256"].lower() != sha(library):
            parser.error("Build manifest does not match the source and library")
        if not manifest["thinLto"]:
            parser.error("Both builds must use ThinLTO")
        libraries.append(library)
    args.output.mkdir(parents=True, exist_ok=False)
    adb = [str(args.adb), "-s", args.serial]

    def run(command, timeout=120, check=True):
        return subprocess.run([*adb, *map(str, command)], capture_output=True, text=True,
                              encoding="utf-8", errors="replace", timeout=timeout, check=check)

    def shell(command, **kwargs):
        return run(["shell", command], **kwargs)

    if shell("getprop ro.soc.model").stdout.strip().lower() != "s5e9945":
        parser.error("Expected an Exynos 2400 device")
    remote = "/data/local/tmp/quasar-compare-051-" + uuid.uuid4().hex[:12]
    shell(f"mkdir {remote}")
    for local, name in ((libraries[0], "baseline.so"), (libraries[1], "candidate.so"),
                        (args.harness / "vkscenes", "vkscenes"), (args.harness / "spv", "spv")):
        run(["push", local, remote + "/" + name])
    shell(f"chmod 700 {remote}/vkscenes")
    temperatures = [temperature_snapshot(shell)]
    results = []
    for scene in SCENES:
        if shell("ps -A | grep -Ei 'Cuphead|gta_sa|GTAIV|GTA5|RDR2' || true").stdout.strip():
            raise RuntimeError("A game is running. Close it before the comparison.")
        outputs = {}
        for mode, library, limit in (("baseline", "baseline.so", 0), ("pgo", "candidate.so", 0),
                                     ("pgo-zpp", "candidate.so", args.zpp_limit)):
            command = (f"cd {remote} && QUASAR_SCENE_HASH_ONLY=1 QUASAR_ZPP_MAX_VERTICES={limit} "
                       f"timeout -s KILL 45 ./vkscenes ./{library} ./spv . {scene}")
            result = shell(command, timeout=60, check=False)
            log = result.stdout + result.stderr
            (args.output / f"{scene}-{mode}.log").write_text(log, encoding="utf-8")
            outputs[mode] = {
                "exitCode": result.returncode,
                "lines": [line for line in result.stdout.splitlines()
                          if line.startswith(("RESULT ", "SCENE "))],
            }
        valid = all(v["exitCode"] in (0, 3) and any(x.startswith("SCENE ") for x in v["lines"])
                    for v in outputs.values())
        matched = valid and outputs["baseline"] == outputs["pgo"] == outputs["pgo-zpp"]
        results.append({"scene": scene, "match": matched, "outputs": outputs})
        print(f"{scene} {'MATCH' if matched else 'DIFFERENT'}", flush=True)
    temperatures.append(temperature_snapshot(shell))
    report = {"sourceProfileSha256": sha(source), "baselineSha256": sha(libraries[0]),
              "candidateSha256": sha(libraries[1]), "zppVertexLimit": args.zpp_limit,
              "temperatureSamples": temperatures, "scenes": results}
    (args.output / "comparison.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    if not all(r["match"] for r in results):
        raise SystemExit(1)


if __name__ == "__main__":
    main()
