#!/usr/bin/env python3
"""Render a packed RGBA8 diagnostic readback; default is the 64x64 triangle."""

import argparse
from pathlib import Path

from PIL import Image


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("input", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--width", type=int, default=64)
    parser.add_argument("--height", type=int, default=64)
    args = parser.parse_args()
    if args.width < 1 or args.height < 1 or args.width * args.height > 16777216:
        parser.error("dimensions must be positive and at most 16M pixels")
    raw = args.input.read_bytes()
    expected = args.width * args.height * 4
    if len(raw) != expected:
        raise ValueError(f"expected {expected} RGBA bytes, got {len(raw)}")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    Image.frombytes("RGBA", (args.width, args.height), raw).save(args.output)


if __name__ == "__main__":
    main()
