#!/usr/bin/env python3
"""Inspect SGPU BPMD v1.4 wave metadata offline; keep output private.

The kernel reuses per-wave arrays when VALID_AND_IDLE does not select a
wave. Those stale PCs must not be reported as active shaders. SGPRs, BOs,
task names and ring memory are never exported by this helper.
"""

import argparse
import hashlib
import json
import re
import struct
from collections import Counter, defaultdict
from pathlib import Path


def offsets(path):
    return {name: int(value, 16) for name, value in re.findall(
        r"^#define\s+ix(SQ_WAVE_\w+)\s+(0x[0-9a-fA-F]+)\s*$",
        path.read_text(encoding="utf-8"), re.M)}


def parse(raw, names):
    if raw[:8] != bytes.fromhex("0d15ea5e01000400"):
        raise ValueError("expected BPMD v1.4")
    offset = 8
    counts = Counter()
    waves = []
    wave_ordinals = defaultdict(int)
    invalid = 0
    unreadable = 0
    footer = False
    inverse = {value: name for name, value in names.items()}
    while offset < len(raw):
        if offset + 12 > len(raw):
            raise ValueError("truncated packet header")
        kind, packet_id, length = struct.unpack_from("<III", raw, offset)
        start, end = offset + 12, offset + 12 + length
        if end > len(raw):
            raise ValueError("truncated packet payload")
        counts[kind] += 1
        if kind in (0, 7):
            fixed = 12 if kind == 0 else 16
            if length < fixed:
                raise ValueError("short register header")
            domain, count, grbm = struct.unpack_from("<III", raw, start)
            if fixed + count * 8 != length:
                raise ValueError("register count does not match packet length")
            entries = dict(struct.unpack_from("<II", raw, start + fixed + n * 8)
                           for n in range(count))
            valid_index = names["SQ_WAVE_VALID_AND_IDLE"]
            if kind == 7 and valid_index in entries:
                index_reg = struct.unpack_from("<I", raw, start + 12)[0]
                key = (grbm, index_reg)
                wave = wave_ordinals[key]
                if wave >= 32:
                    raise ValueError("wave ordinal exceeds validity bitmap")
                wave_ordinals[key] += 1
                if entries[valid_index] == 0xbebebeef:
                    unreadable += 1
                    valid = False
                else:
                    valid = bool(entries[valid_index] & (1 << wave))
                if entries[valid_index] != 0xbebebeef and not valid:
                    invalid += 1
                if valid:
                    regs = {inverse[index]: value for index, value in entries.items()
                            if index in inverse}
                    pc = (regs["SQ_WAVE_PC_HI"] << 32) | regs["SQ_WAVE_PC_LO"]
                    waves.append({"packet_id": packet_id, "grbm_gfx_index": grbm,
                                  "wave": wave, "pc": f"0x{pc:016x}",
                                  "registers": regs})
        elif kind == 8:
            if length < 20:
                raise ValueError("short multiple-read header")
            read_count = struct.unpack_from("<I", raw, start + 12)[0]
            if length != 20 + read_count * 4:
                raise ValueError("multiple-read count does not match length")
        elif kind == 5:
            if length != 4 or end != len(raw):
                raise ValueError("bad footer or trailing data")
            footer = True
        offset = (end + 3) & ~3
    if offset != len(raw) or not footer:
        raise ValueError("missing footer or invalid alignment")
    return {"raw_bytes": len(raw), "raw_sha256": hashlib.sha256(raw).hexdigest(),
            "packet_counts": dict(counts), "wave_slots": sum(wave_ordinals.values()),
            "invalid_slots_ignored": invalid, "unreadable_slots_ignored": unreadable,
            "valid_waves": len(waves),
            "pc_counts": dict(Counter(wave["pc"] for wave in waves)), "waves": waves,
            "limits": ["Live global query, not a guaranteed pre-reset snapshot",
                       "Wave ordinal inferred from kernel packet order per SIMD",
                       "No SGPR/BO/ring/task data exported; shader ownership unproven"]}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path)
    parser.add_argument("--kernel-offsets", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    result = parse(args.input.read_bytes(), offsets(args.kernel_offsets))
    args.output.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({key: value for key, value in result.items() if key != "waves"}, indent=2))


if __name__ == "__main__":
    main()
