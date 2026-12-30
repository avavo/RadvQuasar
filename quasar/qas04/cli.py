"""QAS-04 policy CLI over QAS-03 RADV telemetry logs."""
from __future__ import annotations
import argparse
import json
from .controller import MemoryOptimizationController
from qas03.telemetry import load_samples


def main() -> int:
    parser = argparse.ArgumentParser(description="Analyze QAS-03 memory samples and emit QAS-04 policy.")
    parser.add_argument("log")
    parser.add_argument("--vram-budget-bytes", type=int)
    parser.add_argument("--gtt-budget-bytes", type=int)
    parser.add_argument("--thermal-json")
    args = parser.parse_args()
    thermal = None
    if args.thermal_json:
        with open(args.thermal_json, encoding="utf-8") as stream:
            thermal = json.load(stream)
    controller = MemoryOptimizationController()
    result = controller.inspect_samples(
        load_samples(args.log),
        vram_budget_bytes=args.vram_budget_bytes,
        gtt_budget_bytes=args.gtt_budget_bytes,
        thermal_snapshot=thermal,
    )
    print(json.dumps(result, indent=2, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
