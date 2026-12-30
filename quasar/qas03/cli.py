"""QAS-03 read-only memory telemetry analysis CLI."""
from __future__ import annotations
import argparse, json
from .controller import MemoryBandwidthController


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", help="RADV log containing QAS03_SAMPLE records")
    parser.add_argument("--vram-budget-bytes", type=int)
    parser.add_argument("--gtt-budget-bytes", type=int)
    parser.add_argument("--thermal-json", help="optional QAS-01 telemetry snapshot JSON")
    args = parser.parse_args()
    thermal = None
    if args.thermal_json:
        with open(args.thermal_json, encoding="utf-8") as stream:
            thermal = json.load(stream)
    result = MemoryBandwidthController(vram_budget_bytes=args.vram_budget_bytes,
                                       gtt_budget_bytes=args.gtt_budget_bytes).inspect_log(
                                           args.log, thermal_snapshot=thermal)
    print(json.dumps(result, indent=2, sort_keys=True))
    return 0 if result["sample_count"] else 2

if __name__ == "__main__":
    raise SystemExit(main())
