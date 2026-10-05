#!/usr/bin/env python3
"""Decode the PM4 packet/register skeleton from a Quasar IB text capture.

The input format is deliberately simple: comments begin with '#', and every
other non-empty line contains one hexadecimal dword.  Register and opcode
names are learned from Mesa's generated/src/amd/common/sid.h, so this helper
does not duplicate a hardware register database.
"""

from __future__ import annotations

import argparse
import re
from pathlib import Path


REGISTER_BASES = {
    0x68: 0x8000,   # SET_CONFIG_REG
    0x69: 0x28000,  # SET_CONTEXT_REG
    0x76: 0xB000,   # SET_SH_REG
    0x79: 0x30000,  # SET_UCONFIG_REG
}

PAIR_REGISTER_BASES = {
    0x6A: 0x28000,  # Xclipse M2 SET_CONTEXT_REG_PAIRS
    0xB8: 0x28000,  # SET_CONTEXT_REG_PAIRS
    0xBA: 0xB000,   # SET_SH_REG_PAIRS
    0xBE: 0x30000,  # SET_UCONFIG_REG_PAIRS
}

INDEXED_REGISTER_BASES = {
    0x77: 0xB000,   # SET_SH_REG_OFFSET
    0x7A: 0x30000,  # SET_UCONFIG_REG_INDEX
    0x9B: 0xB000,   # SET_SH_REG_INDEX
}

DRAW_OPCODES = {0x24, 0x25, 0x27, 0x2C, 0x2D, 0x30, 0x38}


def load_names(sid_path: Path, regs_path: Path) -> tuple[dict[int, str], dict[int, str]]:
    opcodes: dict[int, str] = {}
    registers: dict[int, str] = {}
    define = re.compile(r"^#define\s+(\w+)\s+(0x[0-9A-Fa-f]+)\b")

    for line in sid_path.read_text(encoding="utf-8", errors="replace").splitlines():
        match = define.match(line)
        if not match:
            continue
        name, value_text = match.groups()
        value = int(value_text, 16)
        if name.startswith("PKT3_"):
            opcodes.setdefault(value, name[5:])
        elif name.startswith("R_") and len(name) > 9:
            registers.setdefault(value, name[9:])
    if regs_path != sid_path:
        for line in regs_path.read_text(encoding="utf-8", errors="replace").splitlines():
            match = define.match(line)
            if not match:
                continue
            name, value_text = match.groups()
            if name.startswith("R_") and len(name) > 9:
                registers.setdefault(int(value_text, 16), name[9:])
    return opcodes, registers


def load_dwords(path: Path) -> list[int]:
    dwords: list[int] = []
    for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        try:
            dwords.append(int(line, 16))
        except ValueError as exc:
            raise ValueError(f"{path}:{number}: invalid dword {line!r}") from exc
    return dwords


def register_name(address: int, registers: dict[int, str]) -> str:
    return registers.get(address, f"REG_{address:06x}")


def decode(
    paths: list[Path],
    sid_path: Path,
    regs_path: Path,
    registers_only: bool,
    draw_state: int | None,
    kernel_offsets: Path | None = None,
) -> None:
    opcodes, registers = load_names(sid_path, regs_path)
    if kernel_offsets is not None:
        source = kernel_offsets.read_text(encoding="utf-8")
        segments = {0: 0x1260, 1: 0xA000}
        indexes = {name: int(value) for name, value in re.findall(
            r"^#define\s+mm(\w+)_BASE_IDX\s+(\d+)\s*$", source, re.M)}
        for name, value in re.findall(r"^#define\s+mm(\w+)\s+(0x[0-9a-fA-F]+)\s*$", source, re.M):
            segment = indexes.get(name)
            if segment in segments:
                registers[(segments[segment] + int(value, 16)) * 4] = name
    dwords: list[int] = []
    for path in paths:
        dwords.extend(load_dwords(path))
    index = 0
    state: dict[int, int] = {}
    draw_states: list[dict[int, int]] = []
    quiet = draw_state is not None

    if not quiet:
        print(f"# files={','.join(str(path) for path in paths)} dwords={len(dwords)} bytes={len(dwords) * 4}")
    while index < len(dwords):
        header = dwords[index]
        if header >> 30 != 3:
            if not registers_only and not quiet:
                print(f"{index:04x}: DATA 0x{header:08x}")
            index += 1
            continue

        opcode = (header >> 8) & 0xFF
        payload_count = ((header >> 16) & 0x3FFF) + 1
        end = min(index + 1 + payload_count, len(dwords))
        payload = dwords[index + 1 : end]
        name = opcodes.get(opcode, f"OP_{opcode:02x}")

        if not registers_only and not quiet:
            suffix = " TRUNCATED" if len(payload) != payload_count else ""
            print(f"{index:04x}: {name} count={payload_count}{suffix}")

        if opcode in REGISTER_BASES and payload:
            start = REGISTER_BASES[opcode] + payload[0] * 4
            for offset, value in enumerate(payload[1:]):
                address = start + offset * 4
                state[address] = value
                if not quiet:
                    print(
                        f"        {address:06x} {register_name(address, registers)} "
                        f"= 0x{value:08x}"
                    )
        elif opcode in PAIR_REGISTER_BASES:
            base = PAIR_REGISTER_BASES[opcode]
            for pair in range(0, len(payload) - 1, 2):
                address = base + (payload[pair] & 0xFFFF) * 4
                value = payload[pair + 1]
                state[address] = value
                if not quiet:
                    print(
                        f"        {address:06x} {register_name(address, registers)} "
                        f"= 0x{value:08x}"
                    )
        elif opcode in INDEXED_REGISTER_BASES and payload:
            start = INDEXED_REGISTER_BASES[opcode] + (payload[0] & 0xFFFF) * 4
            for offset, value in enumerate(payload[1:]):
                address = start + offset * 4
                state[address] = value
                if not quiet:
                    print(
                        f"        {address:06x} {register_name(address, registers)} "
                        f"= 0x{value:08x}"
                    )
        elif not registers_only and payload and not quiet:
            preview = " ".join(f"{value:08x}" for value in payload[:12])
            if len(payload) > 12:
                preview += " ..."
            print(f"        {preview}")

        if opcode in DRAW_OPCODES:
            draw_states.append(state.copy())

        index += 1 + payload_count

    if draw_state is not None:
        selected = draw_state - 1 if draw_state > 0 else len(draw_states) + draw_state
        if selected < 0 or selected >= len(draw_states):
            raise ValueError(f"requested draw {draw_state}, capture contains {len(draw_states)} draws")
        print(f"# files={','.join(str(path) for path in paths)} draw={draw_state} draws={len(draw_states)}")
        for address, value in sorted(draw_states[selected].items()):
            print(f"{address:06x} {register_name(address, registers)} 0x{value:08x}")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("capture", nargs="+", type=Path)
    parser.add_argument("--sid", required=True, type=Path, help="Mesa src/amd/common/sid.h")
    parser.add_argument(
        "--regs",
        type=Path,
        help="Mesa generated amdgfxregs.h (defaults to --sid for older trees)",
    )
    parser.add_argument("--registers-only", action="store_true")
    parser.add_argument("--kernel-offsets", type=Path,
                        help="override register names with an SGPU GC offset header (segments 0/1)")
    parser.add_argument(
        "--draw-state",
        type=int,
        help="print the accumulated register state at this 1-based draw (-1 is last)",
    )
    args = parser.parse_args()
    decode(args.capture, args.sid, args.regs or args.sid, args.registers_only, args.draw_state, args.kernel_offsets)


if __name__ == "__main__":
    main()
