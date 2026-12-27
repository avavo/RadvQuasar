#!/usr/bin/env python3
"""Build two raw-access SPIR-V variants from the small compute test shader."""

import argparse
import struct
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def instruction(opcode, operands):
    return [((len(operands) + 1) << 16) | opcode, *operands]


def literal_string(value):
    data = value.encode() + b"\0"
    data += b"\0" * (-len(data) % 4)
    return list(struct.unpack("<" + "I" * (len(data) // 4), data))


def transform(source, destination, robustness):
    data = source.read_bytes()
    words = list(struct.unpack("<" + "I" * (len(data) // 4), data))
    if words[0] != 0x07230203:
        raise ValueError("Invalid SPIR-V magic")
    instructions = []
    pos = 5
    while pos < len(words):
        size, opcode = words[pos] >> 16, words[pos] & 0xffff
        if not size or pos + size > len(words):
            raise ValueError("Invalid SPIR-V instruction")
        instructions.append((opcode, words[pos + 1:pos + size]))
        pos += size

    # Binding 0 is the input storage buffer. This deliberately accepts only
    # the exact access-chain shape generated for raw-access-chain.comp.
    inputs = [a[0] for op, a in instructions if op == 71 and len(a) == 3 and a[1:] == [33, 0]]
    uints = [a[0] for op, a in instructions if op == 21 and a[1:] == [32, 0]]
    if len(inputs) != 1 or len(uints) != 1:
        raise ValueError("Expected one input binding and one uint32 type")
    zero, stride = words[3], words[3] + 1
    words[3] += 2
    result, raw_pointers = words[:5], set()
    added_extension = added_constants = False
    for opcode, args in instructions:
        if opcode != 17 and not added_extension:
            result += instruction(17, [5414])
            result += instruction(10, literal_string("SPV_NV_raw_access_chains"))
            added_extension = True
        if opcode == 54 and not added_constants:
            result += instruction(43, [uints[0], zero, 0])
            result += instruction(43, [uints[0], stride, 4])
            added_constants = True
        if opcode == 65 and len(args) == 5 and args[2] == inputs[0]:
            pointer_type, pointer, base, _, index = args
            result += instruction(5398, [pointer_type, pointer, base, stride, index, zero, robustness])
            raw_pointers.add(pointer)
        elif opcode == 61 and len(args) == 3 and args[2] in raw_pointers:
            # OpLoad requires an explicit Aligned operand for raw pointers.
            result += instruction(61, [*args, 2, 4])
        else:
            result += instruction(opcode, args)
    if len(raw_pointers) != 1 or not added_constants:
        raise ValueError("The shader did not contain the expected input access")
    destination.write_bytes(struct.pack("<" + "I" * len(result), *result))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--glslang", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--spirv-val", type=Path)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=False)
    base = args.output / "raw-base.spv"
    subprocess.run([str(args.glslang), "-V", "--target-env", "vulkan1.1",
                    str(ROOT / "quasar/tests/graphics/raw-access-chain.comp"),
                    "-o", str(base)], check=True)
    for name, robustness in (("component", 1), ("element", 2)):
        output = args.output / f"raw-{name}.spv"
        transform(base, output, robustness)
        if args.spirv_val:
            subprocess.run([str(args.spirv_val), "--target-env", "vulkan1.1", str(output)], check=True)
    overflow_base = args.output / "raw-overflow-base.spv"
    subprocess.run([str(args.glslang), "-V", "--target-env", "vulkan1.1", "-DQUASAR_RAW_OVERFLOW=1",
                    str(ROOT / "quasar/tests/graphics/raw-access-chain.comp"), "-o", str(overflow_base)], check=True)
    overflow = args.output / "raw-overflow.spv"
    transform(overflow_base, overflow, 1)
    if args.spirv_val:
        subprocess.run([str(args.spirv_val), "--target-env", "vulkan1.1", str(overflow)], check=True)


if __name__ == "__main__":
    main()
