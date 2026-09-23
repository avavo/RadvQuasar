#!/usr/bin/env python3
"""Scan a captured IB (decode-pm4.py's raw dword-per-line input format) for
PKT3_SET_CONTEXT_REG packets touching a given range of dword offsets, and
print them with RAW offsets -- no register-name lookup.

Why this exists next to decode-pm4.py: that tool prints names by converting
each packet's raw dword offset straight to a byte address and looking it up
in sid.h/amdgfxregs.h, without applying the Xclipse Titan/MGFX2 register
remap (ac_titan_regmap.h). On this chip the *physical* dword a register
lands at often differs from its logical GFX10_3 offset, so decode-pm4.py's
printed name for a physical offset can be the name of a *different*,
unrelated logical register at that same address -- actively misleading, not
just unlabeled. P6.4 read "SPI_SHADER_COL_FORMAT absent from the IB" from
exactly this kind of misread; P6.5 found the correct pair present the whole
time by looking at raw offsets and cross-referencing the stock capture at the
same physical addresses instead of trusting printed names.

Usage: decode-pm4-raw-offsets.py <capture.txt> [start:end ...]
  start:end pairs are dword offsets (hex or decimal), inclusive:exclusive,
  e.g. 0x190:0x1a0. Defaults to the SPI_SHADER_Z/COL_FORMAT + CB_COLOR0_*
  neighborhood used during the P6.5 investigation.
"""
import sys

DEFAULT_RANGES = ["0x1c0:0x1c8", "0x190:0x1a0", "0x310:0x330", "0x360:0x36e", "0x378:0x37e"]


def parse_ranges(args):
    targets = set()
    for spec in args:
        start, end = spec.split(":")
        targets |= set(range(int(start, 0), int(end, 0)))
    return targets


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 1
    path = sys.argv[1]
    targets = parse_ranges(sys.argv[2:] if len(sys.argv) > 2 else DEFAULT_RANGES)

    dwords = []
    with open(path) as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            for tok in line.split():
                dwords.append(int(tok, 16))

    i = 0
    n = len(dwords)
    pkt_index = 0
    while i < n:
        header = dwords[i]
        type_ = (header >> 30) & 0x3
        if type_ == 3:
            count = ((header >> 16) & 0x3FFF) + 1  # body dwords
            opcode = (header >> 8) & 0xFF
            body = dwords[i + 1:i + 1 + count]
            if opcode == 0x69:  # PKT3_SET_CONTEXT_REG (plain and _SEQ share this opcode)
                base = body[0] if body else None
                vals = body[1:]
                hit = base is not None and any((base + k) in targets for k in range(len(vals)))
                if hit:
                    regs = [(hex(base + k), hex(v)) for k, v in enumerate(vals)]
                    print(f"pkt#{pkt_index} @dword {i}: SET_CONTEXT_REG header={header:08x} "
                          f"count={count} base_dw={hex(base)} regs={regs}")
            i += 1 + count
        elif type_ == 2:
            i += 1  # type2 NOP filler
        else:
            i += 1
        pkt_index += 1

    print("done, total dwords scanned:", n)
    return 0


if __name__ == "__main__":
    sys.exit(main())
