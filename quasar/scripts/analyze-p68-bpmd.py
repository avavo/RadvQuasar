#!/usr/bin/env python3
"""Extract *only* register/packet metadata from Samsung BPMD GPU dumps.

The dump format is documented in the vendor kernel's sgpu_bpmd_layout*.h.
BO bytes, VA/task-info packets and ring memory are intentionally omitted:
they can contain data belonging to other processes. Do not publish raw dumps.
"""

import argparse
import csv
import hashlib
import re
import struct
from collections import defaultdict
from pathlib import Path


KIND = {0: "REG", 1: "RING", 2: "BO", 3: "BO_VA", 4: "FW_VERSION",
        5: "FOOTER", 6: "PT", 7: "INDEXED_REG", 8: "MULTI_READ_REG"}
MAGIC = bytes((0x0d, 0x15, 0xea, 0x5e))


def kernel_reg_names(path):
    source = path.read_text(errors="replace")
    match = re.search(r"static int gfx_v10_0_bpmd_dump_reg\([^;]*?\)\s*\{.*?struct sgpu_bpmd_layout_reg32 reg32\[\] = \{(.*?)\n\s*\};",
                      source, re.S)
    if not match:
        raise ValueError(f"cannot find global BPMD register list: {path}")
    return re.findall(r"\.index = SOC15_REG_OFFSET\(GC, 0, mm(\w+)\s*\)", match[1])


def rows(path, names):
    raw = path.read_bytes()
    if raw[:4] != MAGIC:
        raise ValueError(f"bad BPMD magic: {path}")
    major, minor = struct.unpack_from("<HH", raw, 4)
    offset, packet_count, counts, sizes, regs = 8, 0, defaultdict(int), defaultdict(int), []
    first_reg_packet_id = None
    while offset + 12 <= len(raw):
        kind, packet_id, length = struct.unpack_from("<III", raw, offset)
        start, end = offset + 12, offset + 12 + length
        if end > len(raw):
            raise ValueError(f"truncated BPMD packet at {offset}: {path}")
        packet_count += 1
        name = KIND.get(kind, f"UNKNOWN_{kind}")
        counts[name] += 1
        sizes[name] += length
        # Only the initial global MMIO snapshot. Later per-SE/indexed packet
        # arrays are enormous and may reflect unrelated active GPU clients.
        if kind == 0 and first_reg_packet_id is None:
            first_reg_packet_id = packet_id
        if kind == 0 and packet_id == first_reg_packet_id:
            fixed = 12
            if length < fixed:
                raise ValueError(f"short register packet at {offset}: {path}")
            domain, count, grbm = struct.unpack_from("<III", raw, start)
            if fixed + count * 8 > length:
                raise ValueError(f"short register array at {offset}: {path}")
            if count != len(names):
                raise ValueError(f"register count {count} != source names {len(names)}: {path}")
            for n in range(count):
                index, value = struct.unpack_from("<II", raw, start + fixed + n * 8)
                regs.append((path.stem, names[n], packet_id, domain, grbm, index, value))
        offset = (end + 3) & ~3
        if kind == 5:
            break
    if offset > len(raw):
        raise ValueError(f"BPMD alignment outside file: {path}")
    packet_rows = [(path.stem, name, counts[name], sizes[name]) for name in sorted(counts)]
    return (path.stem, major, minor, len(raw), hashlib.sha256(raw).hexdigest(),
            packet_count, len(regs)), packet_rows, regs


def write_tsv(path, header, data):
    with path.open("w", newline="", encoding="utf-8") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow(header)
        writer.writerows(data)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input_dir", type=Path)
    parser.add_argument("output_dir", type=Path)
    parser.add_argument("kernel_gfx_v10_0_c", type=Path)
    args = parser.parse_args()
    args.output_dir.mkdir(parents=True, exist_ok=True)
    names = kernel_reg_names(args.kernel_gfx_v10_0_c)
    summaries, all_packets, all_regs = [], [], []
    for path in sorted(args.input_dir.glob("*.bin")):
        summary, packets, regs = rows(path, names)
        summaries.append(summary)
        all_packets += packets
        all_regs += regs
    write_tsv(args.output_dir / "bpmd-summary.tsv",
              ("run", "major", "minor", "bytes", "sha256_raw_not_published",
               "packets", "reg_values"), summaries)
    write_tsv(args.output_dir / "bpmd-packets-sanitized.tsv",
              ("run", "kind", "packet_count", "total_payload_bytes"), all_packets)
    write_tsv(args.output_dir / "bpmd-registers-sanitized.tsv",
              ("run", "kernel_name", "packet_id", "domain", "grbm_gfx_index",
               "register_index", "value"), all_regs)
    print(f"BPMD: {len(summaries)} files, {len(all_packets)} packet headers, "
          f"{len(all_regs)} register values; no BO/VA/task/ring bytes exported")


if __name__ == "__main__":
    main()
