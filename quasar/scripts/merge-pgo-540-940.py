#!/usr/bin/env python3
"""Merge the verified Xclipse 540 and 940 LLVM IR profiles for one Android build."""

import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "quasar/radv-integration/vendored-mesa-v058-r14/source.json"
P540 = ROOT / "quasar/pgo/540/quasar-540.profdata"
P940 = ROOT / "quasar/pgo/940-r14/quasar-940.profdata"
R540 = P540.with_name("training.json")
R940 = P940.with_name("training.json")
OUTPUT = ROOT / "quasar/pgo/combined-540-940/quasar-540-940.profdata"
RECORD = OUTPUT.with_name("merge.json")
WEIGHTS = (5, 8)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def invoke(*args):
    return subprocess.check_output([str(arg) for arg in args], text=True, encoding="utf-8")


def inputs():
    report540 = json.loads(R540.read_text(encoding="utf-8"))
    if (report540["soc"] != "s5e8855" or "Xclipse 540" not in report540["probe"]
            or report540["profileSha256"] != digest(P540)
            or report540["sourceProfileSha256"] != digest(SOURCE)):
        raise ValueError("The 540 profile does not match the target source and training record")
    report940 = json.loads(R940.read_text(encoding="utf-8"))
    if (report940["soc"] != "s5e9945" or "Xclipse 940" not in report940["probe"]
            or report940["profileSha256"] != digest(P940)
            or report940["sourceProfileSha256"] != digest(SOURCE)):
        raise ValueError("The 940 profile does not match the target source and training record")
    return {
        "sourceProfileSha256": digest(SOURCE),
        "inputs": [
            {"gpu": gpu, "sha256": digest(profile), "weight": weight,
             "trainingSourceProfileSha256": report["sourceProfileSha256"],
             "trainedForTargetSource": True}
            for gpu, profile, weight, report in (
                ("Xclipse 540", P540, WEIGHTS[0], report540),
                ("Xclipse 940", P940, WEIGHTS[1], report940))
        ],
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--llvm-profdata", type=Path, help="NDK llvm-profdata, required to merge")
    parser.add_argument("--verify", action="store_true", help="Verify the checked-in inputs and merged output")
    args = parser.parse_args()
    expected = inputs()
    if args.verify:
        record = json.loads(RECORD.read_text(encoding="utf-8"))
        if any(record.get(key) != value for key, value in expected.items()):
            parser.error("The merged profile inputs have changed")
        if record["profileSha256"] != digest(OUTPUT):
            parser.error("The merged profile checksum does not match")
        print(json.dumps({"combinedPgo": "PASS", "profileSha256": digest(OUTPUT)}))
        return
    if not args.llvm_profdata:
        parser.error("--llvm-profdata is required to merge")
    counts = []
    for profile in (P540, P940):
        summary = invoke(args.llvm_profdata, "show", "--counts", "--topn=0", profile)
        match = re.search(r"^Total count: (\d+)", summary, re.M)
        if not match:
            raise ValueError(f"Cannot read total counts for {profile}")
        counts.append(int(match.group(1)))
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=OUTPUT.parent) as tmp:
        merged = Path(tmp) / OUTPUT.name
        invoke(args.llvm_profdata, "merge", "-sparse",
               f"--weighted-input={WEIGHTS[0]},{P540}",
               f"--weighted-input={WEIGHTS[1]},{P940}", "-o", merged)
        record = {
            **expected, "profileSha256": digest(merged),
            "format": "quasar-portable-ir-v1",
            "inputTotalCounts": counts,
            "weightRationale": "Approximate total-counter balance for two profiles trained on the same source revision.",
            "llvmProfdataVersion": " / ".join(line.strip() for line in invoke(args.llvm_profdata, "--version").splitlines() if line.strip()),
        }
        merged.replace(OUTPUT)
        RECORD.write_text(json.dumps(record, indent=2) + "\n", encoding="utf-8", newline="\n")
    print(json.dumps({"combinedPgo": "CREATED", "profileSha256": digest(OUTPUT)}))


if __name__ == "__main__":
    main()