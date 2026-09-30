#!/usr/bin/env python3
"""P6.9e: final register state of a captured submission, stock vs Quasar.

Reads an android-amdgpu-ib-capture directory (<prefix>-NNNN.txt IBs plus the BO dumps written
with QUASAR_IB_CAPTURE_BOS=1), walks every IB in submit order, follows INDIRECT_BUFFER packets
into the dumped BOs, and records the last value written to every *physical* register address
by SET_{CONFIG,CONTEXT,SH,UCONFIG}_REG(_INDEX). Names are taken from the P6.8 comparison table
(physical -> name, remap-aware) when available; nothing is inferred from logical offsets.

Usage: pm4-state-diff.py <stock-dir> <quasar-dir> [names.tsv] [--ps-code]
"""
import glob
import os
import re
import sys

BASES = {0x68: 0x08000, 0x69: 0x28000, 0x6A: 0x28000, 0x76: 0x0B000, 0x9B: 0x0B000,
         0x79: 0x30000, 0x7A: 0x30000}
IB_OPS = {0x3F, 0x33}


def load_bos(d):
    bos = []
    for p in glob.glob(os.path.join(d, "*bo-*-0x*.bin")):
        m = re.search(r"-0x([0-9a-f]+)\.bin$", p)
        va = int(m.group(1), 16)
        with open(p, "rb") as f:
            data = f.read()
        bos.append((va, data, os.path.basename(p)))
    return bos


def read_va(bos, va, ndw):
    va &= 0xFFFFFFFFFFFF  # captured VAs may be printed sign-extended
    for base, data, _ in bos:
        b = base & 0xFFFFFFFFFFFF
        if b <= va and va + 4 * ndw <= b + len(data):
            o = va - b
            return [int.from_bytes(data[o + 4 * i:o + 4 * i + 4], "little") for i in range(ndw)]
    return None


DRAW_OPS = {0x2D, 0x27, 0x35, 0x38, 0x2C, 0x25, 0x1B}


def is_pairs(op, body):
    """0x6A with an even body whose even entries all look like context offsets."""
    return (op in (0x6A, 0x9B) and len(body) >= 4 and len(body) % 2 == 0 and
            all((body[k] & 0x0FFFFFFF) < 0x400 for k in range(0, len(body), 2)))


def walk(dw, bos, state, stats, depth=0):
    i = 0
    while i < len(dw):
        h = dw[i]
        t = h >> 30
        if t == 2:
            i += 1
            continue
        if t != 3:
            i += 1
            continue
        count = (h >> 16) & 0x3FFF
        op = (h >> 8) & 0xFF
        body = dw[i + 1:i + 2 + count]
        if op in DRAW_OPS:
            stats.setdefault("draws", []).append(dict(state))
        if is_pairs(op, body):
            # P7.0: the vendor ICD's 0x6A packets are (offset, value) pairs, GFX11
            # SET_CONTEXT_REG_PAIRS style, not a consecutive run.
            for k in range(0, len(body) - 1, 2):
                state[BASES[op] + 4 * (body[k] & 0xFFFF)] = body[k + 1]
        elif op in BASES and body:
            off = body[0] & 0xFFFF
            for k, v in enumerate(body[1:]):
                state[BASES[op] + 4 * (off + k)] = v
        elif op in IB_OPS and len(body) >= 3 and depth < 4:
            va = body[0] | ((body[1] & 0xFFFF) << 32)
            n = body[2] & 0xFFFFF
            sub = read_va(bos, va, n)
            stats["ib"] += 1
            if sub is None:
                stats["ib_missing"] += 1
            else:
                walk(sub, bos, state, stats, depth + 1)
        i += count + 2


def capture_state(d):
    bos = load_bos(d)
    state, stats = {}, {"ib": 0, "ib_missing": 0}
    ibs = sorted(p for p in glob.glob(os.path.join(d, "*.txt")) if re.search(r"-\d{4}\.txt$", p))
    for p in ibs:
        with open(p) as f:
            dw = [int(l, 16) for l in f if re.fullmatch(r"[0-9a-fA-F]{8}\s*", l)]
        walk(dw, bos, state, stats)
    # --draw N: the state at the Nth draw packet (0-based, negative from the end) instead of the
    # final state, so later copy/readback submissions do not blur the comparison.
    if "--draw" in sys.argv:
        n = int(sys.argv[sys.argv.index("--draw") + 1])
        draws = stats.get("draws", [])
        print(f"{d}: {len(draws)} draw packets, using #{n}")
        if draws:
            state = draws[n]
    return state, bos, stats, len(ibs)


def load_names(path):
    names = {}
    if path and os.path.exists(path):
        with open(path) as f:
            next(f)
            for line in f:
                c = line.rstrip("\n").split("\t")
                names[int(c[0], 16)] = c[2]
    return names


def main():
    argv = sys.argv[1:]
    if "--draw" in argv:
        k = argv.index("--draw")
        argv = argv[:k] + argv[k + 2:]
    args = [a for a in argv if not a.startswith("--")]
    s_dir, q_dir = args[0], args[1]
    names = load_names(args[2] if len(args) > 2 else None)
    s, s_bos, s_st, s_n = capture_state(s_dir)
    q, q_bos, q_st, q_n = capture_state(q_dir)
    print(f"stock: {s_n} IBs, {s_st['ib']} indirect ({s_st['ib_missing']} unresolved), {len(s)} registers")
    print(f"quasar: {q_n} IBs, {q_st['ib']} indirect ({q_st['ib_missing']} unresolved), {len(q)} registers")
    print("physical  name                                 stock       quasar")
    for a in sorted(set(s) | set(q)):
        sv, qv = s.get(a), q.get(a)
        if sv == qv:
            continue
        fmt = lambda v: "-" if v is None else f"0x{v:08x}"
        print(f"0x{a:06x}  {names.get(a, '?'):36} {fmt(sv):11} {fmt(qv)}")
    if "--ps-code" in sys.argv:
        for label, st, bos in (("stock", s, s_bos), ("quasar", q, q_bos)):
            lo, hi = st.get(0xB020), st.get(0xB024)
            if lo is None:
                print(f"{label}: no SPI_SHADER_PGM_LO_PS at 0x00b020")
                continue
            va = (lo << 8) | ((hi or 0) << 40)
            code = read_va(bos, va, 64)
            print(f"{label} PS va=0x{va:x} words:")
            if code is None:
                print("  (not in any dumped BO)")
                continue
            for i, w in enumerate(code):
                print(f"  +{4 * i:03x}: {w:08x}")
                if w in (0xBFB00000, 0xBF810000):
                    break


if __name__ == "__main__":
    sys.exit(main())
