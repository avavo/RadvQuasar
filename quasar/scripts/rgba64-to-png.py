#!/usr/bin/env python3
"""Convert the triangle harness's packed 64x64 RGBA8 capture to PNG."""

import argparse
from pathlib import Path

from PIL import Image


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("input", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    raw = args.input.read_bytes()
    if len(raw) != 64 * 64 * 4:
        raise ValueError(f"expected 16384 RGBA bytes, got {len(raw)}")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    Image.frombytes("RGBA", (64, 64), raw).save(args.output)


if __name__ == "__main__":
    main()
