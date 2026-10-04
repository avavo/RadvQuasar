#!/usr/bin/env python3
"""Minimal GFX11 (RDNA3) disassembler for raw shader dumps, built from ACO's opcode table.

    gfx11-disasm.py <mesa-src>/src/amd/compiler <shader.bin> [start_offset_hex] [max_instructions]

No LLVM is available on this machine; the Xclipse 940 shader ISA is GFX11 (isa/xclipse-940-decode.md),
so names come from aco_opcodes.py's gfx11 column. Operand printing covers the forms seen in the
vendor's NGG shaders (SALU/VALU/DS/SMEM/EXP/buffer); anything else is shown raw. Decoding stops at
s_endpgm. Not a validated disassembler: use it to read code, not as a byte-exact reference.
"""
import struct
import sys

sys.path.insert(0, sys.argv[1])
import aco_opcodes as A  # noqa: E402

F = A.Format
names = {}
for name, ins in A.instructions.items():
    code = ins.op.gfx11
    if code is None or code < 0:
        continue
    fmt = ins.format
    for base in (F.SOP1, F.SOP2, F.SOPK, F.SOPP, F.SOPC, F.SMEM, F.DS, F.MUBUF, F.MTBUF, F.MIMG,
                 F.EXP, F.FLAT, F.GLOBAL, F.SCRATCH, F.VOP1, F.VOP2, F.VOPC, F.VOP3, F.VOP3P,
                 F.VINTERP_INREG, F.LDSDIR):
        if fmt & base if base >= F.VOP1 else fmt == base:
            names.setdefault((base, code), name.replace("ds_read", "ds_load").replace("ds_write", "ds_store"))


def sreg(v, lit=None):
    if v <= 105:
        return "s%d" % v
    special = {106: "vcc_lo", 107: "vcc_hi", 124: "null", 125: "m0", 126: "exec_lo", 127: "exec_hi",
               128: "0", 253: "scc", 240: "0.5", 241: "-0.5", 242: "1.0", 243: "-1.0", 244: "2.0",
               245: "-2.0", 246: "4.0", 247: "-4.0", 248: "1/2pi"}
    if v in special:
        return special[v]
    if 129 <= v <= 192:
        return str(v - 128)
    if 193 <= v <= 208:
        return str(-(v - 192))
    if v == 255:
        return "0x%x" % lit if lit is not None else "lit"
    if v >= 256:
        return "v%d" % (v - 256)
    return "?%d" % v


def disasm(path, start, limit):
    data = open(path, "rb").read()
    w = struct.unpack("<%dI" % (len(data) // 4), data[: len(data) // 4 * 4])
    i = start // 4
    out = 0
    while i < len(w) and out < limit:
        x = w[i]
        y = w[i + 1] if i + 1 < len(w) else 0
        size, text = 1, None
        if x >> 30 == 2:
            if x >> 23 == 0x17D:
                op, d, s0 = (x >> 8) & 0xFF, (x >> 16) & 0x7F, x & 0xFF
                lit = y if s0 == 255 else None
                size += lit is not None
                text = "%s %s, %s" % (names.get((F.SOP1, op), "sop1_%x" % op), sreg(d), sreg(s0, lit))
            elif x >> 23 == 0x17E:
                op, s1, s0 = (x >> 16) & 0x7F, (x >> 8) & 0xFF, x & 0xFF
                lit = y if 255 in (s0, s1) else None
                size += lit is not None
                text = "%s %s, %s" % (names.get((F.SOPC, op), "sopc_%x" % op), sreg(s0, lit), sreg(s1, lit))
            elif x >> 23 == 0x17F:
                op = (x >> 16) & 0x7F
                text = "%s 0x%x" % (names.get((F.SOPP, op), "sopp_%x" % op), x & 0xFFFF)
            elif x >> 28 == 0xB:
                op, d = (x >> 23) & 0x1F, (x >> 16) & 0x7F
                text = "%s %s, 0x%x" % (names.get((F.SOPK, op), "sopk_%x" % op), sreg(d), x & 0xFFFF)
            else:
                op, d, s1, s0 = (x >> 23) & 0x7F, (x >> 16) & 0x7F, (x >> 8) & 0xFF, x & 0xFF
                lit = y if 255 in (s0, s1) else None
                size += lit is not None
                text = "%s %s, %s, %s" % (names.get((F.SOP2, op), "sop2_%x" % op), sreg(d), sreg(s0, lit),
                                          sreg(s1, lit))
        elif x >> 31 == 0:
            if x >> 25 == 0x3F:
                op, d, s0 = (x >> 9) & 0xFF, (x >> 17) & 0xFF, x & 0x1FF
                lit = y if s0 == 255 else None
                size += lit is not None
                dst = sreg(d) if op == 0x02 else "v%d" % d  # v_readfirstlane writes an SGPR
                text = "%s %s, %s" % (names.get((F.VOP1, op), "vop1_%x" % op), dst, sreg(s0, lit))
            elif x >> 25 == 0x3E:
                op, v1, s0 = (x >> 17) & 0xFF, (x >> 9) & 0xFF, x & 0x1FF
                lit = y if s0 == 255 else None
                size += lit is not None
                text = "%s vcc, %s, v%d" % (names.get((F.VOPC, op), "vopc_%x" % op), sreg(s0, lit), v1)
            else:
                op, d, v1, s0 = (x >> 25) & 0x3F, (x >> 17) & 0xFF, (x >> 9) & 0xFF, x & 0x1FF
                lit = y if s0 == 255 else None
                size += lit is not None
                text = "%s v%d, %s, v%d" % (names.get((F.VOP2, op), "vop2_%x" % op), d, sreg(s0, lit), v1)
        else:
            t = x >> 26
            if t == 0x35:  # VOP3
                op = (x >> 16) & 0x3FF
                size = 2
                s0, s1, s2 = y & 0x1FF, (y >> 9) & 0x1FF, (y >> 18) & 0x1FF
                lit = w[i + 2] if 255 in (s0, s1, s2) and i + 2 < len(w) else None
                size += lit is not None
                if op < 0x100:
                    nm = names.get((F.VOPC, op), "vopc3_%x" % op)
                elif op < 0x180:
                    nm = names.get((F.VOP2, op - 0x100), "vop2_3_%x" % op)
                elif op < 0x200:
                    nm = names.get((F.VOP1, op - 0x180), "vop1_3_%x" % op)
                else:
                    nm = names.get((F.VOP3, op), "vop3_%x" % op)
                d = x & 0xFF
                dst = sreg(d) if op < 0x100 or "readlane" in nm or "cmp" in nm else "v%d" % d
                text = "%s %s, %s, %s, %s" % (nm, dst, sreg(s0, lit), sreg(s1, lit), sreg(s2, lit))
            elif t == 0x33:
                size = 2
                op = (x >> 16) & 0x7F
                text = "%s (vop3p) %08x %08x" % (names.get((F.VOP3P, op), "vop3p_%x" % op), x, y)
            elif t == 0x32:
                size = 2 + ((x & 0x1FF) == 255 or (y & 0x1FF) == 255)
                text = "v_dual (vopd) %08x %08x" % (x, y)
            elif t == 0x36:  # DS
                size = 2
                op, gds = (x >> 18) & 0xFF, (x >> 17) & 1
                off0, off1 = x & 0xFF, (x >> 8) & 0xFF
                addr, d0, d1, vdst = y & 0xFF, (y >> 8) & 0xFF, (y >> 16) & 0xFF, (y >> 24) & 0xFF
                nm = names.get((F.DS, op), "ds_%x" % op)
                text = "%s vdst=v%d addr=v%d data0=v%d data1=v%d off0=%d off1=%d%s" % (
                    nm, vdst, addr, d0, d1, off0, off1, " gds" if gds else "")
            elif t == 0x3D:  # SMEM
                size = 2
                op = (x >> 18) & 0xFF
                sbase, sdata = (x & 0x3F) * 2, (x >> 6) & 0x7F
                text = "%s %s, s[%d:%d], off=0x%x soff=%s%s%s" % (
                    names.get((F.SMEM, op), "smem_%x" % op), sreg(sdata), sbase, sbase + 1, y & 0x1FFFFF,
                    sreg(y >> 25), " glc" if x >> 14 & 1 else "", " dlc" if x >> 13 & 1 else "")
            elif t == 0x3E:  # EXP
                size = 2
                target, en, done = (x >> 4) & 0x3F, x & 0xF, (x >> 11) & 1
                tname = {20: "prim"}.get(target, "pos%d" % (target - 12) if 12 <= target < 17 else
                                         "mrt%d" % target if target < 8 else "param%d" % (target - 32)
                                         if target >= 32 else "t%d" % target)
                text = "exp %s en=0x%x%s v%d v%d v%d v%d" % (tname, en, " done" if done else "", y & 0xFF,
                                                           (y >> 8) & 0xFF, (y >> 16) & 0xFF, y >> 24)
            elif t in (0x38, 0x3A):  # MUBUF / MTBUF
                size = 2
                fmt = F.MUBUF if t == 0x38 else F.MTBUF
                op = (x >> 18) & 0x7F if t == 0x38 else (x >> 15) & 0xF
                text = "%s vaddr=v%d vdata=v%d srsrc=s[%d] soff=%s off=%d idxen=%d offen=%d" % (
                    names.get((fmt, op), "%s_%x" % (fmt.name.lower(), op)), y & 0xFF, (y >> 8) & 0xFF,
                    ((y >> 16) & 0x1F) * 4, sreg(y >> 24), x & 0xFFF, (y >> 23) & 1 if False else (x >> 13) & 1,
                    (x >> 12) & 1)
            elif t == 0x37:  # FLAT/GLOBAL/SCRATCH
                size = 2
                op, seg = (x >> 18) & 0x7F, (x >> 16) & 3
                fmt = {0: F.FLAT, 1: F.SCRATCH, 2: F.GLOBAL}.get(seg, F.FLAT)
                text = "%s %08x %08x" % (names.get((fmt, op), "flat_%x" % op), x, y)
            elif t == 0x3C:
                size = 2
                text = "mimg %08x %08x" % (x, y)
            else:
                text = "?? %08x" % x
        print("%05x  %-60s ; %s" % (i * 4, text, " ".join("%08x" % w[j] for j in range(i, min(i + size, len(w))))))
        out += 1
        if text.startswith("s_endpgm") and out > 2:
            break
        i += size


if __name__ == "__main__":
    disasm(sys.argv[2], int(sys.argv[3], 16) if len(sys.argv) > 3 else 0,
           int(sys.argv[4]) if len(sys.argv) > 4 else 2000)
