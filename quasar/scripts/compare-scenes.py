#!/usr/bin/env python3
"""Compare two vk-scenes result directories (stock vs Quasar) byte for byte.

    compare-scenes.py <stock_dir> <quasar_dir> [--png <dir>] [--md <report.md>]

Result files are named <scene>__<tag>__<w>x<h>__<fmt>__<bytes-per-texel>.bin.
D24 depth copies have undefined top bytes (Vulkan spec), so they are masked.
With --png, every differing 8-bit RGBA result gets a stock | quasar | diff
strip (diff = any byte differs, white; red channel scaled by max diff).
"""
import argparse
import os
import re
import struct
import sys
import zlib

NAME = re.compile(r"^(?P<scene>.+?)__(?P<tag>.+)__(?P<w>\d+)x(?P<h>\d+)__(?P<fmt>[^_]+)__(?P<bpp>\d+)\.bin$")
RGBA8_LIKE = {"RGBA8", "SRGBA8", "BGRA8", "SBGRA8"}


def png(path, w, h, rgba):
    raw = b"".join(b"\x00" + rgba[y * w * 4:(y + 1) * w * 4] for y in range(h))

    def chunk(t, d):
        c = struct.pack(">I", len(d)) + t + d
        return c + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)))
        f.write(chunk(b"IDAT", zlib.compress(raw, 9)))
        f.write(chunk(b"IEND", b""))


def load(path, fmt):
    data = bytearray(open(path, "rb").read())
    if fmt == "D24":
        for i in range(3, len(data), 4):
            data[i] = 0
    return bytes(data)


def diff_stats(a, b, w, h, bpp):
    texels = 0
    maxd = 0
    box = [w, h, -1, -1]
    n = min(len(a), len(b)) // bpp
    for i in range(n):
        o = i * bpp
        if a[o:o + bpp] != b[o:o + bpp]:
            texels += 1
            maxd = max(maxd, max(abs(x - y) for x, y in zip(a[o:o + bpp], b[o:o + bpp])))
            if w:
                x, y = i % w, i // w
                box = [min(box[0], x), min(box[1], y), max(box[2], x), max(box[3], y)]
    return texels, maxd, box


def strip(a, b, w, h):
    out = bytearray(w * 3 * h * 4)
    for y in range(h):
        for x in range(w):
            o = (y * w + x) * 4
            pa, pb = a[o:o + 4], b[o:o + 4]
            d = max(abs(p - q) for p, q in zip(pa, pb))
            pd = bytes((255, 255, 255, 255)) if d > 8 else bytes((255, 0, 0, 255)) if d else bytes((0, 0, 0, 255))
            for k, px in enumerate((bytes(pa[:3]) + b"\xff", bytes(pb[:3]) + b"\xff", pd)):
                q = (y * w * 3 + k * w + x) * 4
                out[q:q + 4] = px
    return bytes(out)


def logs(d):
    res = {}
    for f in os.listdir(d):
        if not f.endswith(".log"):
            continue
        text = open(os.path.join(d, f), errors="replace").read()
        m = re.search(r"^SCENE \S+ status=(\S+)", text, re.M)
        fail = re.search(r"^FAIL .*$", text, re.M)
        caps = sorted(set(l for l in text.splitlines() if l.startswith("CAP ")))
        res[f[:-4]] = (m.group(1) if m else ("FAIL: " + fail.group(0)[5:] if fail else "CRASH/TIMEOUT"), caps)
    return res


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("stock")
    ap.add_argument("quasar")
    ap.add_argument("--png")
    ap.add_argument("--md")
    a = ap.parse_args()
    ls, lq = logs(a.stock), logs(a.quasar)
    files = sorted(f for f in os.listdir(a.stock) if f.endswith(".bin"))
    qfiles = set(f for f in os.listdir(a.quasar) if f.endswith(".bin"))
    rows = []
    per_scene = {}
    for f in files:
        m = NAME.match(f)
        if not m:
            continue
        scene, tag, fmt = m["scene"], m["tag"], m["fmt"]
        w, h, bpp = int(m["w"]), int(m["h"]), int(m["bpp"])
        if f not in qfiles:
            rows.append((scene, tag, fmt, "MISSING", ""))
            per_scene.setdefault(scene, []).append("MISSING")
            continue
        sa, sb = load(os.path.join(a.stock, f), fmt), load(os.path.join(a.quasar, f), fmt)
        if sa == sb:
            rows.append((scene, tag, fmt, "EXACT", ""))
            per_scene.setdefault(scene, []).append("EXACT")
            continue
        texels, maxd, box = diff_stats(sa, sb, w if fmt != "BUF" else 0, h, bpp)
        total = len(sa) // bpp
        detail = f"{texels}/{total} texels, max byte diff {maxd}"
        if box[2] >= 0:
            detail += f", box x{box[0]}..{box[2]} y{box[1]}..{box[3]}"
        rows.append((scene, tag, fmt, "DIFF", detail))
        per_scene.setdefault(scene, []).append("DIFF")
        if a.png and fmt in RGBA8_LIKE and bpp == 4:
            os.makedirs(a.png, exist_ok=True)
            png(os.path.join(a.png, f[:-4] + ".png"), w * 3, h, strip(sa, sb, w, h))
    extra = sorted(qfiles - set(files))
    lines = ["| Escena | Stock | Quasar | Resultado |", "| --- | --- | --- | --- |"]
    scenes = sorted(set(ls) | set(lq))
    cap_diffs = []
    for s in scenes:
        st = ls.get(s, ("-", []))
        qt = lq.get(s, ("-", []))
        verdict = per_scene.get(s, [])
        if not verdict:
            v = "sin resultados"
        elif all(x == "EXACT" for x in verdict):
            v = f"EXACTO ({len(verdict)}/{len(verdict)})"
        else:
            v = f"**{sum(x != 'EXACT' for x in verdict)} de {len(verdict)} distintos**"
        lines.append(f"| {s} | {st[0]} | {qt[0]} | {v} |")
        if st[1] != qt[1]:
            only_s = [c for c in st[1] if c not in qt[1]]
            only_q = [c for c in qt[1] if c not in st[1]]
            cap_diffs.append((s, only_s, only_q))
    lines.append("")
    lines.append("| Escena | Resultado | Formato | Estado | Detalle |")
    lines.append("| --- | --- | --- | --- | --- |")
    for r in rows:
        if r[3] != "EXACT":
            lines.append("| " + " | ".join(r) + " |")
    if extra:
        lines.append("")
        lines.append("Solo en Quasar: " + ", ".join(extra))
    if cap_diffs:
        lines.append("")
        lines.append("Capacidades distintas:")
        for s, os_, oq in cap_diffs:
            lines.append(f"- {s}: stock {os_} / quasar {oq}")
    n_exact = sum(r[3] == "EXACT" for r in rows)
    lines.insert(0, f"Resultados: {n_exact}/{len(rows)} idénticos byte a byte.\n")
    text = "\n".join(lines) + "\n"
    if a.md:
        open(a.md, "w", encoding="utf-8").write(text)
    sys.stdout.write(text)


if __name__ == "__main__":
    main()
