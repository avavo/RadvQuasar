#!/usr/bin/env python3
"""Offline register-pressure analysis for QUASAR ACO telemetry.

Consumes JSONL or CSV emitted by quasar_aco_telemetry.c. It deliberately
reports measured compiler counters only; it does not infer Xclipse occupancy
without a validated hardware resource profile.
"""
from __future__ import annotations

import argparse
import csv
import json
import math
import pathlib
import sys
from collections import defaultdict
from typing import Any

ALIASES = {
    "vgpr": ("vgpr", "num_vgprs"),
    "sgpr": ("sgpr", "num_sgprs"),
    "wave_size": ("wave_size", "exec_size"),
    "code_bytes": ("code_bytes", "code_size"),
    "spilled_vgpr": ("spilled_vgpr", "spilled_vgprs", "spill_vgpr"),
    "spilled_sgpr": ("spilled_sgpr", "spilled_sgprs", "spill_sgpr"),
    "stage_id": ("stage_id", "stage"),
    "shader_hash": ("shader_hash_fnv1a64", "shader_hash"),
}


def first(row: dict[str, Any], names: tuple[str, ...]) -> Any:
    for name in names:
        if name in row and row[name] not in (None, "", "unknown", "null"):
            return row[name]
    return None


def integer(value: Any, field: str, line: int, required: bool = True) -> int | None:
    if value is None:
        if required:
            raise ValueError(f"line {line}: missing required field {field}")
        return None
    try:
        result = int(value, 0) if isinstance(value, str) else int(value)
    except (TypeError, ValueError):
        raise ValueError(f"line {line}: invalid integer for {field}: {value!r}")
    if result < 0:
        raise ValueError(f"line {line}: negative value for {field}")
    return result


def load_rows(path: pathlib.Path) -> list[dict[str, Any]]:
    text = path.read_text(encoding="utf-8-sig")
    if path.suffix.lower() == ".csv":
        raw = list(csv.DictReader(text.splitlines()))
    else:
        raw = []
        for number, line in enumerate(text.splitlines(), 1):
            if not line.strip():
                continue
            try:
                item = json.loads(line)
            except json.JSONDecodeError as exc:
                raise ValueError(f"line {number}: invalid JSON: {exc.msg}") from exc
            if not isinstance(item, dict):
                raise ValueError(f"line {number}: expected a JSON object")
            raw.append(item)
    rows = []
    for number, item in enumerate(raw, 2 if path.suffix.lower() == ".csv" else 1):
        row = {}
        for field, aliases in ALIASES.items():
            row[field] = first(item, aliases)
        for field in ("vgpr", "sgpr", "wave_size", "code_bytes"):
            row[field] = integer(row[field], field, number)
        for field in ("spilled_vgpr", "spilled_sgpr", "stage_id"):
            row[field] = integer(row[field], field, number, required=False)
        if row["wave_size"] not in (32, 64):
            raise ValueError(f"line {number}: unsupported wave_size {row['wave_size']} (expected 32 or 64)")
        row["shader_hash"] = str(row["shader_hash"]) if row["shader_hash"] is not None else None
        rows.append(row)
    if not rows:
        raise ValueError("input contains no telemetry records")
    return rows


def percentile(values: list[int], p: float) -> float | None:
    if not values:
        return None
    ordered = sorted(values)
    pos = (len(ordered) - 1) * p
    low = math.floor(pos)
    high = math.ceil(pos)
    if low == high:
        return float(ordered[low])
    return ordered[low] * (high - pos) + ordered[high] * (pos - low)


def summarize(rows: list[dict[str, Any]]) -> dict[str, Any]:
    groups: dict[str, list[dict[str, Any]]] = defaultdict(list)
    for row in rows:
        groups[str(row["stage_id"]) if row["stage_id"] is not None else "unknown"].append(row)

    def stats(items: list[dict[str, Any]]) -> dict[str, Any]:
        vg = [r["vgpr"] for r in items]
        sg = [r["sgpr"] for r in items]
        spills_v = [r["spilled_vgpr"] for r in items if r["spilled_vgpr"] is not None]
        spills_s = [r["spilled_sgpr"] for r in items if r["spilled_sgpr"] is not None]
        spill_rows = sum(1 for r in items if (r["spilled_vgpr"] or 0) > 0 or (r["spilled_sgpr"] or 0) > 0)
        return {
            "shader_records": len(items),
            "vgpr": {"min": min(vg), "median": percentile(vg, .5), "p95": percentile(vg, .95), "max": max(vg)},
            "sgpr": {"min": min(sg), "median": percentile(sg, .5), "p95": percentile(sg, .95), "max": max(sg)},
            "code_bytes": {"median": percentile([r["code_bytes"] for r in items], .5), "max": max(r["code_bytes"] for r in items)},
            "spill": {
                "records_with_spills": spill_rows,
                "spill_record_percent": round(100.0 * spill_rows / len(items), 2),
                "spilled_vgpr_max": max(spills_v) if spills_v else None,
                "spilled_sgpr_max": max(spills_s) if spills_s else None,
            },
        }

    ranked = sorted(rows, key=lambda r: ((r["spilled_vgpr"] or 0) + (r["spilled_sgpr"] or 0), r["vgpr"], r["sgpr"]), reverse=True)
    return {
        "schema": "quasar-xpc02-register-analysis-v1",
        "record_count": len(rows),
        "overall": stats(rows),
        "by_stage_id": {key: stats(value) for key, value in sorted(groups.items())},
        "highest_register_pressure_observations": [
            {"stage_id": r["stage_id"], "shader_hash": r["shader_hash"], "vgpr": r["vgpr"],
             "sgpr": r["sgpr"], "wave_size": r["wave_size"], "code_bytes": r["code_bytes"],
             "spilled_vgpr": r["spilled_vgpr"], "spilled_sgpr": r["spilled_sgpr"]}
            for r in ranked[:20]
        ],
        "occupancy": {
            "status": "not_computed",
            "reason": "No validated Xclipse 940 register-file capacity, allocation granularity, wave-slot limits, and per-SIMD resource profile were supplied.",
        },
        "interpretation": [
            "VGPR/SGPR values are compiler-reported counts, not direct GPU occupancy measurements.",
            "Spill counters are reported only when supplied by the ACO callback.",
            "A record without observed spills is not proof that the shader is occupancy-optimal.",
            "No allocator, wave-size, scheduling, or ISA changes are proposed by this offline report.",
        ],
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=pathlib.Path, help="ACO telemetry .jsonl or .csv")
    parser.add_argument("-o", "--output", type=pathlib.Path, help="output JSON report (default: stdout)")
    args = parser.parse_args()
    try:
        report = summarize(load_rows(args.input))
    except (OSError, ValueError) as exc:
        print(f"register analysis: {exc}", file=sys.stderr)
        return 2
    rendered = json.dumps(report, indent=2, sort_keys=True) + "\n"
    if args.output:
        args.output.write_text(rendered, encoding="utf-8")
    else:
        sys.stdout.write(rendered)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
