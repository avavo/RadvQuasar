"""Replay the production series plus the separate diagnostic addon."""
import argparse
import importlib.util
import json
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("source", type=Path)
parser.add_argument("output", type=Path)
parser.add_argument("--addon", choices=("diag1", "diag2", "diag3", "diag4-uf1", "diag4-uf0"), default="diag1")
args = parser.parse_args()
spec = importlib.util.spec_from_file_location("production_series", Path(__file__).with_name("verify-mesa-series.py"))
series = importlib.util.module_from_spec(spec)
spec.loader.exec_module(series)
if args.addon == "diag1":
    series.SERIES = series.SERIES[:18]
production = series.SERIES[:]
addon = ("memsync-diag3-20261002/diagnostic-trace.patch" if args.addon == "diag3" or args.addon.startswith("diag4-")
         else f"gta-{args.addon}-20261001/diagnostic-trace.patch")
series.SERIES.append(addon)
deltas = []
if args.addon.startswith("diag4-"):
    deltas = ["memsync-diag3-20261002/avail-ab.patch", "memsync-diag4-20261002/observe-reset.patch"]
    if args.addon == "diag4-uf0":
        deltas.append("memsync-diag4-20261002/no-gfx-user-fence.patch")
    series.SERIES.extend(deltas)
result = series.verify(args.source)
result["production_series"] = production
result["diagnostic_addon"] = addon
result["diagnostic_deltas"] = deltas
args.output.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
print(f"diag_addon_replay=PASS production={len(production)} addon={1 + len(deltas)} files={len(result['files_lf_sha256'])}")
