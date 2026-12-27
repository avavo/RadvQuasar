#!/usr/bin/env python3
"""Validate the packaged Android ICD on an unrooted Xclipse 940."""

import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile
import uuid
import zipfile

from pgo_profile import SCENES


def sha(data):
    return hashlib.sha256(data).hexdigest()


def scene_baselines(report):
    baselines = {}
    for scene in report.get("scenes", []):
        outputs = scene.get("outputs", {})
        expected = outputs.get("v056-pgo") or outputs.get("v055-pgo")
        if expected is not None:
            baselines[scene["scene"]] = expected
    return baselines


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("adb", "zip", "manifest", "harness", "reference-report", "output"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--serial", required=True)
    parser.add_argument("--no-pgo", action="store_true", help="Validate the no-PGO release package")
    args = parser.parse_args()
    archive = args.zip.read_bytes()
    manifest = json.loads(args.manifest.read_text(encoding="utf-8"))
    expected_pgo = not args.no_pgo
    if (sha(archive) != manifest["zipSha256"] or
        bool(manifest["pgoEnabled"]) != expected_pgo or
        bool(manifest["pgoTrained"]) != expected_pgo or not manifest["thinLto"]):
        raise ValueError("The archive or build configuration does not match the release manifest")
    with zipfile.ZipFile(args.zip) as z:
        library = z.read("vulkan.quasar.so")
    if sha(library) != manifest["librarySha256"]:
        raise ValueError("The library does not match the release manifest")
    reference = json.loads(args.reference_report.read_text(encoding="utf-8"))
    ref_scenes = scene_baselines(reference)
    args.output.mkdir(parents=True, exist_ok=False)
    adb = [str(args.adb), "-s", args.serial]

    def run(parts, timeout=120, check=True):
        return subprocess.run([*adb, *map(str, parts)], capture_output=True, text=True,
                              encoding="utf-8", errors="replace", timeout=timeout, check=check)

    def shell(command, **kw):
        return run(["shell", command], **kw)

    soc = shell("getprop ro.soc.model").stdout.strip()
    if soc.lower() != "s5e9945":
        raise ValueError("Expected Exynos 2400")
    remote = "/data/local/tmp/quasar-056-release-" + uuid.uuid4().hex[:12]
    shell(f"mkdir {remote}")
    with tempfile.TemporaryDirectory(prefix="quasar-release-") as tmp:
        local = Path(tmp) / "release.so"
        local.write_bytes(library)
        run(["push", local, remote + "/release.so"])
    for name in ("vkscenes", "radv-icd-probe", "mesh-task-probe", "bcn-probe", "spv"):
        run(["push", args.harness / name, remote + "/" + name])
    shell(f"chmod 700 {remote}/vkscenes {remote}/radv-icd-probe {remote}/mesh-task-probe {remote}/bcn-probe")
    probe = shell(f"cd {remote} && ./radv-icd-probe ./release.so").stdout
    if "Xclipse 940" not in probe:
        raise ValueError("The release ICD did not identify an Xclipse 940")
    report = {"soc": soc, "librarySha256": sha(library), "zipSha256": sha(archive),
              "sourceProfileSha256": manifest["sourceProfileSha256"],
              "probes": [], "scenes": []}
    commands = (
        ("mesh", "./mesh-task-probe ./release.so ./spv mesh"),
        ("mesh-stress", "./mesh-task-probe ./release.so ./spv stress-mesh"),
        ("mesh-tiles", "./mesh-task-probe ./release.so ./spv tiles"),
        ("task-tiles", "./mesh-task-probe ./release.so ./spv tiles-task"),
        ("task-multi", "./mesh-task-probe ./release.so ./spv multi"),
        ("task", "./mesh-task-probe ./release.so ./spv task"),
        ("task-stress", "./mesh-task-probe ./release.so ./spv stress"),
        ("bc5", "./bcn-probe ./release.so ./spv bc5 tight"),
        ("bc6u", "./bcn-probe ./release.so ./spv bc6u floatview"),
        ("bc6s", "./bcn-probe ./release.so ./spv bc6s floatview"),
        ("bc7", "./bcn-probe ./release.so ./spv bc7 tight"),
    )
    def save():
        (args.output / "validation.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")

    for name, command in commands:
        result = shell(f"cd {remote} && timeout -s KILL 60 {command}", timeout=75, check=False)
        (args.output / f"probe-{name}.log").write_text(result.stdout + result.stderr, encoding="utf-8")
        report["probes"].append({"name": name, "exitCode": result.returncode})
        print(f"probe {name} {result.returncode}", flush=True)
        save()
    for scene in SCENES:
        result = shell(f"cd {remote} && QUASAR_SCENE_HASH_ONLY=1 timeout -s KILL 45 "
                       f"./vkscenes ./release.so ./spv . {scene}", timeout=60, check=False)
        lines = [line for line in result.stdout.splitlines() if line.startswith(("RESULT ", "SCENE "))]
        expected = ref_scenes.get(scene)
        match = (result.returncode == expected["exitCode"] and lines == expected["lines"]
                 if expected is not None else None)
        report["scenes"].append({"scene": scene, "exitCode": result.returncode,
                                 "match": match, "lines": lines,
                                 "baseline": "available" if expected is not None else "not-provided"})
        (args.output / f"scene-{scene}.log").write_text(result.stdout + result.stderr, encoding="utf-8")
        outcome = "MATCH" if match is True else "DIFFERENT" if match is False else "NO BASELINE"
        print(f"scene {scene} {outcome} rc={result.returncode}", flush=True)
        save()
    save()
    if (any(p["exitCode"] for p in report["probes"]) or
        any(s["exitCode"] for s in report["scenes"]) or
        any(s["match"] is False for s in report["scenes"])):
        raise SystemExit(1)


if __name__ == "__main__":
    main()
