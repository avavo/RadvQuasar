#!/usr/bin/env python3
"""Check the RGBA8 readbacks produced by vk-fma-probe."""
import argparse
from pathlib import Path


def check(directory, require_fused=False):
    expected = {"precise": {0x33800000}, "relaxed": {0x337ffffc} if require_fused else {0x337ffffc, 0x33800000}}
    results = {}
    for name, allowed in expected.items():
        data = (directory / f"fma__{name}__16x16__RGBA8__4.bin").read_bytes()
        if len(data) != 16 * 16 * 4:
            raise ValueError(f"{name} has an unexpected readback size")
        values = {int.from_bytes(data[i:i + 4], "little") for i in range(0, len(data), 4)}
        if not values <= allowed:
            raise ValueError(f"{name} produced unexpected values {sorted(hex(v) for v in values)}")
        results[name] = sorted(hex(v) for v in values)
    return results


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--require-fused", action="store_true")
    args = parser.parse_args()
    print(check(args.directory, args.require_fused))
