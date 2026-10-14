"""Replay the separately pinned MAGELLAN + four private QUASAR extensions.
Copyright 2026 Quasar. SPDX-License-Identifier: MIT
"""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path

MODULE = Path(__file__).resolve().parents[1]
BASELINE = "../magellan-940/quasar-magellan.patch"
DELTA = "../magellan-quasar-hints/0001-quasar-four-private-extensions.patch"
BASELINE_SHA256 = "12f761276eaba809814ff50bb22a379228d186caa3302e2ed56df8cd9a792be5"

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    baseline = MODULE / "radv-integration/magellan-940/quasar-magellan.patch"
    if hashlib.sha256(baseline.read_bytes()).hexdigest() != BASELINE_SHA256:
        raise ValueError("Pinned consolidated MAGELLAN patch changed")
    spec = importlib.util.spec_from_file_location("replay", MODULE / "scripts/verify-mesa-series.py")
    replay = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(replay)
    replay.SERIES = [BASELINE, DELTA]
    result = replay.verify(args.source)
    result["profile"] = "quasar4-experimental"
    result["experimental_abi_version"] = 1
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(f"quasar4_replay=PASS patches=2 files={len(result['files_lf_sha256'])} coverage={result['tracked_build_input_coverage']}")

if __name__ == "__main__":
    main()
