"""Verify the Xclipse 540 training record and its exact source/profile inputs."""

import argparse
import hashlib
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--profile", type=Path, default=ROOT / "quasar/pgo/540/quasar-540.profdata")
    parser.add_argument("--report", type=Path, default=ROOT / "quasar/pgo/540/training.json")
    parser.add_argument("--source-profile", type=Path,
                        default=ROOT / "quasar/radv-integration/vendored-mesa-v058-r14/source.json")
    args = parser.parse_args()
    report = json.loads(args.report.read_text(encoding="utf-8"))
    if report["soc"].lower() != "s5e8855" or "Xclipse 540" not in report["probe"]:
        parser.error("The report does not identify an Exynos 1580 Xclipse 540")
    if sha256(args.profile) != report["profileSha256"]:
        parser.error("The profile checksum does not match the training report")
    if sha256(args.source_profile) != report["sourceProfileSha256"]:
        parser.error("The source profile does not match the training report")
    scenes = {scene["scene"] for scene in report["scenes"] if scene["status"] == "DONE"}
    runs = report["commandRecordingTraining"]["runs"]
    if len(scenes) < 8 or not runs or any(run["status"] != "DONE" for run in runs):
        parser.error("The training record is incomplete")
    print(json.dumps({"pgo540": "PASS", "scenes": len(scenes), "recordingRuns": len(runs),
                      "profileSha256": report["profileSha256"]}))


if __name__ == "__main__":
    main()
