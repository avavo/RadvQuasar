#!/usr/bin/env python3
"""Readable PM4 listing of an android-amdgpu-ib-capture directory.

    pm4-dump.py <capture-dir> [names.tsv] [--ib N]

Walks every <prefix>-NNNN.txt IB in submit order (or only IB N), follows
INDIRECT_BUFFER packets into the dumped BOs, and prints one line per packet;
register writes are expanded to physical address, name and value.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import importlib.util

spec = importlib.util.spec_from_file_location(
    "psd", os.path.join(os.path.dirname(os.path.abspath(__file__)), "pm4-state-diff.py"))
psd = importlib.util.module_from_spec(spec)
spec.loader.exec_module(psd)

OPS = {0x10: "NOP", 0x12: "CLEAR_STATE", 0x13: "INDEX_BUFFER_SIZE", 0x15: "DISPATCH_DIRECT",
       0x16: "DISPATCH_INDIRECT", 0x22: "COND_EXEC", 0x26: "INDEX_BASE", 0x27: "DRAW_INDEX_2",
       0x28: "CONTEXT_CONTROL", 0x2A: "INDEX_TYPE", 0x2D: "DRAW_INDEX_AUTO", 0x2F: "NUM_INSTANCES",
       0x33: "INDIRECT_BUFFER_CNST", 0x35: "DRAW_INDEX_OFFSET_2", 0x37: "WRITE_DATA",
       0x3C: "WAIT_REG_MEM", 0x3F: "INDIRECT_BUFFER", 0x40: "COPY_DATA", 0x42: "PFP_SYNC_ME",
       0x46: "EVENT_WRITE", 0x47: "EVENT_WRITE_EOP", 0x49: "RELEASE_MEM", 0x50: "DMA_DATA",
       0x58: "ACQUIRE_MEM", 0x68: "SET_CONFIG_REG", 0x69: "SET_CONTEXT_REG",
       0x6A: "SET_CONTEXT_REG_INDEX", 0x76: "SET_SH_REG", 0x79: "SET_UCONFIG_REG",
       0x7A: "SET_UCONFIG_REG_INDEX", 0x9B: "SET_SH_REG_INDEX", 0x8A: "SET_BASE",
       0x17: "DRAW_INDIRECT_MULTI? ", 0x38: "DRAW_INDEX_INDIRECT_MULTI", 0x2C: "DRAW_INDIRECT",
       0x25: "DRAW_INDEX_INDIRECT", 0x1B: "DRAW_INDEX_MULTI_AUTO", 0x34: "DRAW_PREAMBLE",
       0x1D: "ATOMIC_MEM", 0x44: "SURFACE_SYNC", 0x6F: "SET_PREDICATION", 0x20: "SET_PREDICATION"}


def listing(dw, bos, names, out, depth=0):
    i = 0
    pad = "  " * depth
    while i < len(dw):
        h = dw[i]
        t = h >> 30
        if t != 3:
            i += 1
            continue
        count = (h >> 16) & 0x3FFF
        op = (h >> 8) & 0xFF
        body = dw[i + 1:i + 2 + count]
        name = OPS.get(op, f"OP_{op:02x}")
        if psd.is_pairs(op, body):
            for k in range(0, len(body) - 1, 2):
                a = psd.BASES[op] + 4 * (body[k] & 0xFFFF)
                out.append(f"{pad}{'CONTEXT_REG_PAIRS':22} 0x{a:06x} {names.get(a, '?'):36} 0x{body[k + 1]:08x}")
        elif op in psd.BASES and body:
            off = body[0] & 0xFFFF
            for k, v in enumerate(body[1:]):
                a = psd.BASES[op] + 4 * (off + k)
                out.append(f"{pad}{name[4:]:22} 0x{a:06x} {names.get(a, '?'):36} 0x{v:08x}")
        elif op in psd.IB_OPS and len(body) >= 3 and depth < 4:
            va = body[0] | ((body[1] & 0xFFFF) << 32)
            n = body[2] & 0xFFFFF
            out.append(f"{pad}{name} va=0x{va:x} ndw={n}")
            sub = psd.read_va(bos, va, n)
            if sub is None:
                out.append(f"{pad}  (not captured)")
            else:
                listing(sub, bos, names, out, depth + 1)
        elif op == 0x10:
            pass
        else:
            out.append(f"{pad}{name} " + " ".join(f"{x:08x}" for x in body[:12]))
        i += count + 2


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    d = args[0]
    names = psd.load_names(args[1] if len(args) > 1 else None)
    only = None
    if "--ib" in sys.argv:
        only = int(sys.argv[sys.argv.index("--ib") + 1])
    bos = psd.load_bos(d)
    import glob
    import re
    ibs = sorted(p for p in glob.glob(os.path.join(d, "*.txt")) if re.search(r"-\d{4}\.txt$", p))
    for n, p in enumerate(ibs):
        if only is not None and n != only:
            continue
        with open(p) as f:
            dw = [int(l, 16) for l in f if re.fullmatch(r"[0-9a-fA-F]{8}\s*", l)]
        out = []
        listing(dw, bos, names, out)
        print(f"=== IB {n} {os.path.basename(p)} ({len(dw)} dwords)")
        print("\n".join(out))


if __name__ == "__main__":
    main()
