"""Replay the production series plus the separate diagnostic addon."""
import argparse
import importlib.util
import json
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("source", type=Path)
parser.add_argument("output", type=Path)
parser.add_argument("--addon", choices=("diag1", "diag2", "diag3", "rdr2-diag1", "rdr2-diag2", "rdr2-diag3", "rdr2-scratch1", "diag4-uf1", "diag4-uf0", "diag5-prolog", "diag6-hang", "diag7-split", "visual1", "visual2", "visual3", "visual4", "cuphead-upload1", "cuphead-upload2", "cuphead-draw1"), default="diag1")
parser.add_argument("--production-count", type=int, choices=(19, 20, 21, 22, 25, 39), default=19)
args = parser.parse_args()
spec = importlib.util.spec_from_file_location("production_series", Path(__file__).with_name("verify-mesa-series.py"))
series = importlib.util.module_from_spec(spec)
spec.loader.exec_module(series)
if args.production_count == 25:
    if args.addon not in ("diag3", "rdr2-diag1", "rdr2-diag2", "rdr2-diag3", "rdr2-scratch1"):
        parser.error("production 25 is supported only for diag3/rdr2 diagnostic addons")
    series.SERIES.extend(series.PROPOSED[:args.production_count - 22])
if args.addon in ("rdr2-diag1", "rdr2-diag2", "rdr2-diag3", "rdr2-scratch1") and args.production_count != 25:
    parser.error(f"{args.addon} is pinned to production 0001-0025")
if args.addon == "diag1":
    if args.production_count != 19:
        parser.error("diag1 is pinned to production 0001-0018")
    series.SERIES = series.SERIES[:18]
else:
    series.SERIES = series.SERIES[:args.production_count]
production = series.SERIES[:]
if args.production_count == 39:
    if args.addon not in ("cuphead-upload1", "cuphead-upload2", "cuphead-draw1"):
        parser.error("production 39 is pinned to Cuphead upload addons")
    series.SERIES.extend(series.PROPOSED[:17])
    production = series.SERIES[:]
elif args.addon in ("cuphead-upload1", "cuphead-upload2", "cuphead-draw1"):
    parser.error(f"{args.addon} is pinned to production 0001-0039")
if args.addon in ("diag5-prolog", "diag6-hang", "diag7-split", "visual1", "visual2", "visual3", "visual4") and args.production_count != 22:
    parser.error(f"{args.addon} is pinned to production 0001-0022")
addon = ("cuphead-upload-20261006/draw-capture.patch" if args.addon == "cuphead-draw1" else
         "cuphead-upload-20261006/upload-state.patch" if args.addon == "cuphead-upload2" else
         "cuphead-upload-20261006/upload-capture.patch" if args.addon == "cuphead-upload1" else
         "memsync-diag3-20261002/diagnostic-trace.patch" if args.addon in ("diag3", "rdr2-diag1", "rdr2-diag2", "rdr2-diag3", "rdr2-scratch1") or args.addon.startswith(("diag4-", "diag5-", "diag6-", "diag7-", "visual"))
         else f"gta-{args.addon}-20261001/diagnostic-trace.patch")
series.SERIES.append(addon)
deltas = []
if args.addon in ("rdr2-diag1", "rdr2-diag2", "rdr2-diag3", "rdr2-scratch1"):
    deltas = ["rdr2-diag1-20261005/recorder-base.patch"]
    if args.addon in ("rdr2-diag2", "rdr2-diag3", "rdr2-scratch1"):
        deltas.append("rdr2-diag1-20261005/winsys-available-ab.patch")
    if args.addon in ("rdr2-diag3", "rdr2-scratch1"):
        deltas.append("rdr2-diag1-20261005/first-timeout-capture.patch")
    if args.addon == "rdr2-scratch1":
        deltas.extend(["scratch-base-20261005/0026-xclipse940-scratch-base.patch",
                       "scratch-base-20261005/recorder-identity.patch"])
    series.SERIES.extend(deltas)
if args.addon.startswith("diag4-"):
    deltas = ["memsync-diag3-20261002/avail-ab.patch", "memsync-diag4-20261002/observe-reset.patch"]
    if args.addon == "diag4-uf0":
        deltas.append("memsync-diag4-20261002/no-gfx-user-fence.patch")
    series.SERIES.extend(deltas)
if args.addon in ("diag5-prolog", "diag6-hang", "diag7-split", "visual1", "visual2", "visual3", "visual4"):
    deltas = ["memsync-diag5-20261002/progress-observer.patch"]
    if args.addon in ("diag6-hang", "visual1", "visual2", "visual3", "visual4"):
        deltas.append("memsync-diag6-20261002/gpu-submit-report.patch")
    if args.addon == "diag7-split":
        deltas.append("submit-batching-20261002/split-only.patch")
    if args.addon in ("visual1", "visual2", "visual3", "visual4"):
        deltas.append("cuphead-visual1-20261003/visual1.patch")
    if args.addon in ("visual2", "visual3", "visual4"):
        deltas.append("cuphead-visual2-20261003/visual2.patch")
    if args.addon in ("visual3", "visual4"):
        deltas.append("cuphead-visual3-20261003/visual3.patch")
    if args.addon == "visual4":
        deltas.append("cuphead-visual4-20261003/visual4.patch")
    series.SERIES.extend(deltas)
result = series.verify(args.source)
result["production_series"] = production
result["diagnostic_addon"] = addon
result["diagnostic_deltas"] = deltas
args.output.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
print(f"diag_addon_replay=PASS production={len(production)} addon={1 + len(deltas)} files={len(result['files_lf_sha256'])}")
