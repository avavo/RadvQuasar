#!/usr/bin/env python3
"""Scan a raw shader binary for AMD EXP (export) instructions and decode
their control dword, byte-exact, without relying on ACO's own encoder as the
reference -- useful for comparing a captured stock (vendor-compiled) shader
against Quasar/ACO output bit for bit.

Ground truth for field positions is aco_assembler.cpp's emit_exp_instruction,
not the public RDNA ISA docs: those mark several bits in this word (e.g. 17,
20, 21, 23) reserved, but P6.5 found the stock Samsung compiler sets exactly
those bits on the color MRT0 EXP and ACO never does, byte for byte
reproducibly. Field names past mask/dest/done are printed generically
(bitN) rather than assumed, since the whole point is to not presume the
documented field layout applies to this chip.

Usage: decode-exp-instructions.py <shader.bin>
"""
import struct
import sys


def main():
    if len(sys.argv) != 2:
        print(__doc__)
        return 1
    path = sys.argv[1]
    with open(path, "rb") as f:
        data = f.read()

    n = len(data) // 4
    dwords = struct.unpack("<%dI" % n, data[:n * 4])

    for i in range(n - 1):
        d0 = dwords[i]
        if (d0 >> 26) != 0b111110:
            continue
        d1 = dwords[i + 1]
        done = (d0 >> 11) & 1
        valid_mask_bit12 = (d0 >> 12) & 1
        compr_bit10 = (d0 >> 10) & 1
        row_en_bit13 = (d0 >> 13) & 1
        dest = (d0 >> 4) & 0x3F
        mask = d0 & 0xF
        bit19 = (d0 >> 19) & 1
        op0 = d1 & 0xFF
        op1 = (d1 >> 8) & 0xFF
        op2 = (d1 >> 16) & 0xFF
        op3 = (d1 >> 24) & 0xFF
        print(f"@dword {i} (byte 0x{i * 4:x}): ctrl={d0:08x} ops={d1:08x}  "
              f"dest={dest} mask={mask:04b} done={done} valid_mask/compr_field_bit12={valid_mask_bit12} "
              f"compr_bit10={compr_bit10} row_en_bit13={row_en_bit13} bit19={bit19} "
              f"operands=(v{op0},v{op1},v{op2},v{op3})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
