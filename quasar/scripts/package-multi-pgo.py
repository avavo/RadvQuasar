#!/usr/bin/env python3
"""Package one verified combined-PGO Android ICD and its validation manifest."""

import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile

from pgo_profile import SCENES

ROOT = Path(__file__).resolve().parents[2]
PROFILE = ROOT / "quasar/pgo/combined-540-940/quasar-540-940.profdata"
SOURCE = ROOT / "quasar/radv-integration/vendored-mesa-v058-r14/source.json"
NAME = "Quasar_0.5.8_rc14_MultiPGO.zip"


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def read(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def check_report(path, gpu, driver_hash):
    report = read(path)
    if (report["gpu"] != "Xclipse " + gpu or report["librarySha256"] != driver_hash
            or report["profileSha256"] != sha(PROFILE)):
        raise ValueError(f"Validation identity mismatch for {gpu}")
    results = {row["name"]: row["status"] for row in report["results"]}
    required = {"icd", "mesh", "task", "bc5", "bc6u", "bc6s", "bc7",
                "record-draw", "record-stable", "record-fill"}
    required.update("scene-" + scene for scene in SCENES)
    if gpu == "940":
        required.add("bc7-exact")
    if not required.issubset(results):
        raise ValueError(f"Missing checks for {gpu}")
    failures = [name for name, status in results.items() if status != "PASS"]
    if set(failures) - ({"bc7"} if gpu == "940" else set()):
        raise ValueError(f"Unexpected validation failures on {gpu}: {failures}")
    if gpu == "940" and results["bc7-exact"] != "PASS":
        raise ValueError("The exact BC7 check failed on 940")
    return {"passed": sum(status == "PASS" for status in results.values()),
            "total": len(results), "failed": failures, "gameValidated": False}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", type=Path, required=True)
    parser.add_argument("--llvm-strip", type=Path, required=True)
    parser.add_argument("--validation-540", type=Path, required=True)
    parser.add_argument("--validation-940", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True, help="New output directory")
    args = parser.parse_args()
    subprocess.run([sys.executable, str(ROOT / "quasar/scripts/merge-pgo-540-940.py"), "--verify"], check=True)
    manifest = read(args.build / "quasar-radv-build-manifest.json")
    binary = args.build / "src/amd/vulkan/libvulkan_radeon.so"
    if (not manifest["thinLto"] or manifest["profileGeneration"]
            or manifest["profileDataSha256"].lower() != sha(PROFILE)
            or manifest["sourceProfileSha256"] != sha(SOURCE)
            or manifest["artifactSha256"].lower() != sha(binary)):
        parser.error("Build manifest does not match the combined profile and library")
    with tempfile.TemporaryDirectory() as tmp:
        stripped = Path(tmp) / "vulkan.quasar.so"
        subprocess.run([str(args.llvm_strip), "--strip-unneeded", "-o", str(stripped), str(binary)], check=True)
        driver_hash = sha(stripped)
        validation = {"540": check_report(args.validation_540, "540", driver_hash),
                      "940": check_report(args.validation_940, "940", driver_hash)}
        args.output.mkdir(parents=True, exist_ok=False)
        meta = {
            "schemaVersion": 1, "name": "Quasar-v0.5.8-rc14-540-940-PGO",
            "description": "Quasar Android ARM64 with a combined Xclipse 540 and 940 PGO profile.",
            "author": "Quasar contributors", "packageVersion": "Quasar-v0.5.8-rc14-540-940-PGO",
            "vendor": "AMD", "driverVersion": "27.0.0-devel; Vulkan 1.4",
            "minApi": 34, "libraryName": "vulkan.quasar.so",
        }
        archive = args.output / NAME
        entries = {
            "meta.json": (json.dumps(meta, indent=2) + "\n").encode(),
            "vulkan.quasar.so": stripped.read_bytes(),
            "LICENSE": (ROOT / "LICENSE").read_bytes(),
            "THIRD_PARTY_NOTICES.txt": (ROOT / "dist/THIRD_PARTY_NOTICES.txt").read_bytes(),
        }
        with zipfile.ZipFile(archive, "w") as out:
            for name, data in entries.items():
                entry = zipfile.ZipInfo(name)
                entry.compress_type = zipfile.ZIP_DEFLATED
                entry.external_attr = 0o100644 << 16
                out.writestr(entry, data, compresslevel=9)
        record = {"target": "aarch64-linux-android34", "thinLto": True,
                  "sourceProfileSha256": sha(SOURCE), "pgoProfileSha256": sha(PROFILE),
                  "trainingGpus": ["Xclipse 540", "Xclipse 940"],
                  "librarySha256": driver_hash, "zipSha256": sha(archive),
                  "validation": validation, "gameValidated": False}
        (args.output / "build-manifest-multi-pgo.json").write_text(
            json.dumps(record, indent=2) + "\n", encoding="utf-8", newline="\n")
        (args.output / "SHA256SUMS-multi-pgo.txt").write_text(
            sha(archive) + "  " + NAME + "\n", encoding="utf-8", newline="\n")
        print(json.dumps(record, indent=2))


if __name__ == "__main__":
    main()