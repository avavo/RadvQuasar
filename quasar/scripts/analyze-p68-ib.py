#!/usr/bin/env python3
"""Audit full DRM CS IB sequences with the MGFX2 physical register remap.

Usage: analyze-p68-ib.py CAP_DIR REG_DEFINES KMAP BO_DIR OUTPUT_DIR
CAP_DIR contains stock-01-0000.txt and quasar-01-0000.txt style captures.
BO_DIR contains q-01/q-02 pre-submit captured indirect context preambles.
The output is evidence, not a register programming recipe. A physical
write's name is obtained by inverting the vendor-derived MGFX1/MGFX2 map.
"""

import csv
import hashlib
import re
import struct
import sys
from collections import defaultdict
from pathlib import Path


EVENTS = {
    0x2d: "DRAW_INDEX_AUTO", 0x46: "EVENT_WRITE", 0x49: "RELEASE_MEM",
    0x58: "ACQUIRE_MEM", 0x3c: "WAIT_REG_MEM", 0x50: "DMA_DATA",
    0x15: "DISPATCH_DIRECT", 0x42: "PFP_SYNC_ME", 0x3f: "INDIRECT_BUFFER",
    0x2f: "NUM_INSTANCES", 0x10: "NOP",
}
BASES = {0x68: 0x8000, 0x69: 0x28000, 0x76: 0xb000, 0x79: 0x30000}
PAIRS = {0x6a: 0x28000, 0xb8: 0x28000, 0xba: 0xb000, 0xbe: 0x30000}
INDEXED = {0x77: 0xb000, 0x7a: 0x30000, 0x9b: 0xb000}


def definitions(path):
    names = {}
    pattern = re.compile(r"^#define R_([0-9A-Fa-f]{6})_(\w+)\s+0x")
    for line in path.read_text(errors="replace").splitlines():
        match = pattern.match(line)
        if match:
            # The generated database reuses some logical addresses on GFX12.
            # This path is MGFX2/GFX10.3-derived; the first definition is
            # usually the relevant older-generation spelling.
            names.setdefault(int(match[1], 16), match[2])
    return names


def remap_inverse(path):
    content = path.read_text(errors="replace")
    result = {}
    for space, base in (("ctx", 0x28000), ("sh", 0xb000), ("uconfig", 0x30000)):
        match = re.search(r"ac_titan_kmap_" + space + r"\(uint32_t dw\).*?\{(.*?)\n\}",
                          content, re.S)
        inverse = {}
        if match:
            for logical, physical in re.findall(r"case 0x([0-9a-f]+): return 0x([0-9a-f]+);",
                                                match[1]):
                inverse[base + int(physical, 16) * 4] = base + int(logical, 16) * 4
        result[space] = inverse
    return result


def name_for(physical, names, inverse):
    if 0x28000 <= physical < 0x30000:
        logical = inverse["ctx"].get(physical, physical)
    elif 0xb000 <= physical < 0xc000:
        logical = inverse["sh"].get(physical, physical)
    elif 0x30000 <= physical < 0x40000:
        logical = inverse["uconfig"].get(physical, physical)
    else:
        logical = physical
    return logical, names.get(logical, "UNNAMED")


def capture(path):
    lines = path.read_text().splitlines()
    metadata = [line for line in lines if line.startswith("#")]
    words = [int(line, 16) for line in lines if line and not line.startswith("#")]
    digest = hashlib.sha256(b"".join(word.to_bytes(4, "little") for word in words)).hexdigest()
    return metadata, words, digest


def parse(prefix, cap_dir, names, inverse, preamble=None):
    files = sorted(cap_dir.glob(prefix + "-????.txt"))
    if not files:
        raise ValueError(f"no IBs for {prefix}")
    timeline, writes, hashes, state, draw_states = [], [], [], {}, []
    sources = []
    if preamble is not None:
        raw = preamble.read_bytes()
        if len(raw) != 0x1340:
            raise ValueError(f"unexpected MGFX2 preamble length: {preamble} {len(raw)}")
        words = list(struct.unpack(f"<{len(raw) // 4}I", raw))
        sources.append((preamble.name, words, hashlib.sha256(raw).hexdigest(),
                        "indirect from submitted 24-dword IB at VA 0xffff800100001000"))
    for path in files:
        meta, words, digest = capture(path)
        sources.append((path.name, words, digest, " ".join(meta[1:2])))
    for source_name, words, digest, metadata in sources:
        hashes.append((prefix, source_name, len(words), digest, metadata))
        pos = 0
        while pos < len(words):
            header = words[pos]
            if header >> 30 != 3:
                pos += 1
                continue
            opcode = (header >> 8) & 255
            count = ((header >> 16) & 0x3fff) + 1
            payload = words[pos + 1:pos + 1 + count]
            if len(payload) != count:
                timeline.append((prefix, source_name, f"0x{pos:04x}", "TRUNCATED",
                                 f"opcode=0x{opcode:02x} count={count}"))
                break
            if opcode in EVENTS and opcode != 0x10:
                event = EVENTS[opcode]
                timeline.append((prefix, source_name, f"0x{pos:04x}", event,
                                 " ".join(f"{word:08x}" for word in payload)))
                if opcode == 0x2d:
                    draw_states.append(state.copy())
            pairs = []
            if opcode in BASES and payload:
                start = BASES[opcode] + payload[0] * 4
                pairs = [(start + 4 * i, value) for i, value in enumerate(payload[1:])]
            elif opcode in PAIRS:
                base = PAIRS[opcode]
                pairs = [(base + (payload[i] & 0xffff) * 4, payload[i + 1])
                         for i in range(0, len(payload) - 1, 2)]
            elif opcode in INDEXED and payload:
                start = INDEXED[opcode] + (payload[0] & 0xffff) * 4
                pairs = [(start + 4 * i, value) for i, value in enumerate(payload[1:])]
            for physical, value in pairs:
                logical, name = name_for(physical, names, inverse)
                state[physical] = (value, logical, name, source_name, pos)
                writes.append((prefix, source_name, f"0x{pos:04x}", f"0x{physical:06x}",
                               f"0x{logical:06x}", name, f"0x{value:08x}"))
            pos += 1 + count
    return timeline, writes, hashes, draw_states


def write_csv(path, header, rows):
    with path.open("w", newline="", encoding="utf-8") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow(header)
        writer.writerows(rows)


def main():
    if len(sys.argv) != 6:
        raise SystemExit(__doc__)
    cap_dir, regs, kmap, bos_dir, out = map(Path, sys.argv[1:])
    out.mkdir(parents=True, exist_ok=True)
    names, inverse = definitions(regs), remap_inverse(kmap)
    all_timeline, all_writes, all_hashes, final = [], [], [], {}
    for prefix in ("stock-01", "quasar-01", "quasar-02"):
        preamble = None
        if prefix.startswith("quasar"):
            run = prefix.rsplit("-", 1)[1]
            found = list(bos_dir.glob(f"q-{run}-unmap-0001-bo-0004-*.bin"))
            if len(found) != 1:
                raise ValueError(f"need exactly one preamble for {prefix} in {bos_dir}")
            preamble = found[0]
        timeline, writes, hashes, draws = parse(prefix, cap_dir, names, inverse, preamble)
        all_timeline += timeline
        all_writes += writes
        all_hashes += hashes
        final[prefix] = draws[-1] if draws else {}
    write_csv(out / "timeline.tsv", ("run", "ib", "dw", "event", "raw_payload"), all_timeline)
    write_csv(out / "writes-physical.tsv",
              ("run", "ib", "dw", "physical_byte", "logical_byte", "name", "value"), all_writes)
    write_csv(out / "ib-hashes.tsv", ("run", "ib", "dwords", "sha256_raw_le", "metadata"), all_hashes)
    comparison = []
    stock, quasar = final["stock-01"], final["quasar-01"]
    for physical in sorted(set(stock) | set(quasar)):
        s, q = stock.get(physical), quasar.get(physical)
        value = s or q
        if not value:
            continue
        _, logical, name, _, _ = value
        if not name.startswith(("PA_CL_", "PA_SC_", "VGT_", "SPI_", "CB_")):
            continue
        comparison.append((f"0x{physical:06x}", f"0x{logical:06x}", name,
                           f"0x{s[0]:08x}" if s else "NOT_WRITTEN",
                           f"0x{q[0]:08x}" if q else "NOT_WRITTEN",
                           "IDENTICAL" if s and q and s[0] == q[0] else "DIFFERENT/ABSENT"))
    write_csv(out / "draw-state-comparison.tsv",
              ("physical_byte", "logical_byte", "name", "stock_last_draw",
               "quasar_last_draw", "raw_status"), comparison)
    bo_rows, by_role = [], defaultdict(set)
    for path in sorted(bos_dir.glob("q-??-*.bin")):
        run, role = path.name[:4], path.name[5:]
        phase = "POST_SUBMIT_OUTPUT" if role.startswith(("unmap-0005-", "unmap-0006-")) else "PRE_SUBMIT"
        raw = path.read_bytes()
        digest = hashlib.sha256(raw).hexdigest()
        bo_rows.append((run, role, phase, len(raw), digest))
        by_role[role].add(digest)
    write_csv(out / "bo-hashes.tsv", ("run", "role", "phase", "bytes", "sha256"), bo_rows)
    write_csv(out / "bo-equivalence.tsv", ("role", "distinct_sha256", "classification"),
              ((role, len(hashes), "IDENTICAL" if len(hashes) == 1 else "DIFFERENT")
               for role, hashes in sorted(by_role.items())))
    print(f"wrote {len(all_timeline)} event rows, {len(all_writes)} register writes, "
          f"{len(comparison)} named draw-state rows, {len(bo_rows)} BO hashes to {out}")


if __name__ == "__main__":
    main()
