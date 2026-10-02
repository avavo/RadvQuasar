#!/usr/bin/env python3
"""Compare the Samsung sgpu register headers for the three Xclipse register maps.

The SM-S926B kernel source (vendor/, also identical in the SM-A556B kernel) ships three variants of
the gc_10_4_0 headers: the base file, _m1 and _m2. The kernel itself only includes the base file;
the variants are references for userspace. This tool compares, register by register:

  * dword offset and BASE_IDX per variant (context, SH, UCONFIG and other ranges);
  * field masks per variant;
  * presence in Mesa's gfx103.json / gfx11.json (Samsung-only registers have neither).

It reports facts from headers only (SOURCE). A header says where a field lives; it does not prove
behaviour, enum values or which variant a given SoC uses.

  compare-xclipse-regmaps.py <gc-header-dir> <mesa-src/registers-dir> <output-dir>
"""
import csv
import json
import re
import sys
from collections import Counter, defaultdict
from pathlib import Path

VARIANTS = {"base": "", "m1": "_m1", "m2": "_m2"}
OFF = re.compile(r"#define\s+mm(\w+?)\s+(0x[0-9a-fA-F]+)\s*$", re.M)
IDX = re.compile(r"#define\s+mm(\w+)_BASE_IDX\s+(\d+)\s*$", re.M)
SEGMENT = {0: 0x1260, 1: 0xA000}  # GC register segments (SOC15 gc base addresses, GFX10)
MASK = re.compile(r"#define\s+(\w+?)__(\w+)_MASK\s+(0x[0-9a-fA-F]+)L?")


def parse_offsets(path):
    """name -> absolute dword address (segment base + offset), or None if BASE_IDX is unknown."""
    text = path.read_text(errors="replace")
    idx = {n: int(v) for n, v in IDX.findall(text)}
    out = {}
    for name, value in OFF.findall(text):
        if name.endswith("_BASE_IDX") or name not in idx or idx[name] not in SEGMENT:
            continue
        out[name] = SEGMENT[idx[name]] + int(value, 16)
    return out


def parse_masks(path):
    masks = defaultdict(dict)
    for reg, field, value in MASK.findall(path.read_text(errors="replace")):
        masks[reg][field] = int(value, 16)
    return masks


def kind(dword):
    if 0xA000 <= dword < 0xA400:
        return "context"
    if 0x2C00 <= dword < 0x3000:
        return "sh"
    if 0xC000 <= dword < 0x10000:
        return "uconfig"
    return "other"


def mesa_names(path):
    """name -> dword address for the 'mm' mappings of a Mesa register JSON."""
    data = json.loads(path.read_text())
    return {r["name"]: r["map"]["at"] // 4 for r in data.get("register_mappings", [])
            if r.get("map", {}).get("to") == "mm"}


def main():
    hdr, regs, out = (Path(a) for a in sys.argv[1:4])
    out.mkdir(parents=True, exist_ok=True)
    offsets = {v: parse_offsets(hdr / f"gc_10_4_0_offset{s}.h") for v, s in VARIANTS.items()}
    masks = {v: parse_masks(hdr / f"gc_10_4_0_sh_mask{s}.h") for v, s in VARIANTS.items()}
    gfx103 = mesa_names(regs / "gfx103.json")
    gfx11 = mesa_names(regs / "gfx11.json")

    names = sorted(set().union(*[set(o) for o in offsets.values()]))
    rows, stats = [], Counter()
    for name in names:
        cells = {v: offsets[v].get(name) for v in VARIANTS}
        present = [v for v in VARIANTS if cells[v] is not None]
        if not present:
            continue
        k = kind(cells[present[0]])
        same_m1_m2 = cells["m1"] == cells["m2"]
        same_base_m2 = cells["base"] == cells["m2"]
        m103, m11 = gfx103.get(name), gfx11.get(name)
        def where(dw):
            if dw is None:
                return "-"
            tags = [t for t, ref in (("gfx103", m103), ("gfx11", m11)) if ref == dw]
            return "+".join(tags) if tags else ("samsung" if m103 is None and m11 is None else "moved")
        rows.append([name, k] + [f"0x{cells[v]:05x}" if cells[v] is not None else "-" for v in VARIANTS]
                    + [where(cells[v]) for v in VARIANTS] + [int(same_m1_m2), int(same_base_m2)])
        for v in VARIANTS:
            if cells[v] is not None:
                stats[f"{k}.{v}.offset_{where(cells[v])}"] += 1
        stats[f"{k}.registers"] += 1
        stats[f"{k}.present." + "+".join(present)] += 1
        if cells["m1"] is not None and cells["m2"] is not None:
            stats[f"{k}.m1_m2_same_offset" if same_m1_m2 else f"{k}.m1_m2_moved"] += 1
        if cells["base"] is not None and cells["m2"] is not None:
            stats[f"{k}.base_m2_same_offset" if same_base_m2 else f"{k}.base_m2_moved"] += 1
        if m103 is None and m11 is None:
            stats[f"{k}.samsung_only"] += 1

    with (out / "reg-offsets-base-m1-m2.tsv").open("w", newline="", encoding="utf-8") as f:
        w = csv.writer(f, delimiter="\t", lineterminator="\n")
        w.writerow(["register", "kind", "base_dw", "m1_dw", "m2_dw", "base_vs_mesa", "m1_vs_mesa", "m2_vs_mesa",
                    "m1_eq_m2", "base_eq_m2"])
        w.writerows(rows)

    field_rows = []
    regs_all = sorted(set().union(*[set(m) for m in masks.values()]))
    for reg in regs_all:
        fields = sorted(set().union(*[set(masks[v].get(reg, {})) for v in VARIANTS]))
        for field in fields:
            vals = {v: masks[v].get(reg, {}).get(field) for v in VARIANTS}
            if len({vals[v] for v in VARIANTS}) == 1:
                continue
            off = next((offsets[v][reg] for v in VARIANTS if reg in offsets[v]), None)
            k = kind(off) if off is not None else "unknown"
            field_rows.append([reg, field, k] + [f"0x{vals[v]:08x}" if vals[v] is not None else "-" for v in VARIANTS])
            stats[f"fields.{k}.differ"] += 1
            if vals["m1"] != vals["m2"]:
                stats[f"fields.{k}.m1_ne_m2"] += 1
            if vals["base"] != vals["m2"]:
                stats[f"fields.{k}.base_ne_m2"] += 1
    with (out / "reg-fields-base-m1-m2.tsv").open("w", newline="", encoding="utf-8") as f:
        w = csv.writer(f, delimiter="\t", lineterminator="\n")
        w.writerow(["register", "field", "kind", "base_mask", "m1_mask", "m2_mask"])
        w.writerows(field_rows)

    summary = {"headers": {v: f"gc_10_4_0_offset{s}.h / gc_10_4_0_sh_mask{s}.h" for v, s in VARIANTS.items()},
               "stats": dict(sorted(stats.items()))}
    (out / "summary.json").write_text(json.dumps(summary, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(summary, indent=2))


if __name__ == "__main__":
    main()
