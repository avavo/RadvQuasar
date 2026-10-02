"""Replay the production series plus the separate diagnostic addon."""
import argparse
import importlib.util
import json
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("source", type=Path)
parser.add_argument("output", type=Path)
parser.add_argument("--addon", choices=("diag1", "diag2"), default="diag1")
args = parser.parse_args()
spec = importlib.util.spec_from_file_location("production_series", Path(__file__).with_name("verify-mesa-series.py"))
series = importlib.util.module_from_spec(spec)
spec.loader.exec_module(series)
if args.addon == "diag1":
    series.SERIES = series.SERIES[:18]
production = series.SERIES[:]
addon = f"gta-{args.addon}-20261001/diagnostic-trace.patch"
series.SERIES.append(addon)
result = series.verify(args.source)
result["production_series"] = production
result["diagnostic_addon"] = addon
args.output.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
print(f"diag_addon_replay=PASS production={len(production)} addon=1 files={len(result['files_lf_sha256'])}")
