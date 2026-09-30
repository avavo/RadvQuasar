#!/usr/bin/env python3
"""Physical register names for the Xclipse 940 (MGFX), for pm4-state-diff/pm4-dump.

    mgfx-names.py <mesa-src> > mgfx-names.tsv

Every GFX10_3 register from src/amd/registers/gfx103.json is placed at the
physical address the kernel-derived map (src/amd/common/ac_titan_kmap.h) sends
it to; unmapped registers keep their offset. Output columns match the P6.8
table the diff scripts read: physical_byte, logical_byte, name.
"""
import json
import re
import sys

src = sys.argv[1]
kmap = open(f"{src}/src/amd/common/ac_titan_kmap.h").read()
maps = {}
for fn, space in (("ac_titan_kmap_ctx", 0x28000), ("ac_titan_kmap_sh", 0xB000), ("ac_titan_kmap_ucfg", 0x30000)):
    body = kmap.split(fn + "(uint32_t dw)")[1].split("default:")[0]
    maps[space] = {int(a, 16): int(b, 16) for a, b in re.findall(r"case (0x[0-9a-f]+): return (0x[0-9a-f]+);", body)}

db = json.load(open(f"{src}/src/amd/registers/gfx103.json"))
rows = {}
for r in db["register_mappings"]:
    off = r["map"]["at"]
    name = r["name"]
    for space, lo, hi in ((0x28000, 0x28000, 0x2FFFF), (0xB000, 0xB000, 0xBFFF), (0x30000, 0x30000, 0x3FFFF)):
        if lo <= off <= hi:
            dw = (off - space) // 4
            phys = space + 4 * maps[space].get(dw, dw)
            rows.setdefault(phys, (off, name))
    if not (0x28000 <= off <= 0x3FFFF or 0xB000 <= off <= 0xBFFF):
        rows.setdefault(off, (off, name))
print("physical_byte\tlogical_byte\tname")
for p in sorted(rows):
    print(f"0x{p:06x}\t0x{rows[p][0]:06x}\t{rows[p][1]}")
