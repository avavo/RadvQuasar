import re, sys
def load(p):
    d = {}
    for l in open(p):
        m = re.match(r"FMT\s+(\d+) opt=(\w+) lin=(\w+) buf=(\w+)", l)
        if m: d[int(m[1])] = tuple(int(x, 16) for x in m.groups()[1:])
        elif l.startswith("LIMITS"): d["limits"] = l.strip()
    return d
s, q = load(sys.argv[1]), load(sys.argv[2])
bits = {0x1: "SAMPLED", 0x2: "STORAGE", 0x4: "STORAGE_ATOMIC", 0x8: "UTB", 0x10: "STB", 0x20: "STB_ATOMIC", 0x40: "VERTEX",
        0x80: "COLOR_ATT", 0x100: "COLOR_BLEND", 0x200: "DS_ATT", 0x400: "BLIT_SRC", 0x800: "BLIT_DST",
        0x1000: "FILTER_LINEAR", 0x4000: "XFER_SRC", 0x8000: "XFER_DST", 0x10000: "FILTER_MINMAX"}
def names(v): return ",".join(n for b, n in bits.items() if v & b)
print("stock:", s["limits"]); print("quasar:", q["limits"])
for f in sorted(k for k in s if k != "limits"):
    for i, kind in enumerate(("opt", "lin", "buf")):
        a, b = s[f][i], q[f][i]
        only_q = b & ~a; only_s = a & ~b
        if only_q or only_s:
            print(f"fmt {f:3} {kind}: quasar-only[{names(only_q)}] stock-only[{names(only_s)}]")
