"""Parse opt-in RADV QAS-03 memory-counter samples.

The AMDGPU bytes-moved counter is cumulative and device-wide. It is not a
separate DRAM read/write counter and must not be presented as theoretical or
peak memory bandwidth. Cache hit/miss counters are not emitted by this source.
"""
from __future__ import annotations
import re
from pathlib import Path
from typing import Any, Iterable

_FIELDS = (
    "timestamp_ns", "bytes_moved_total", "evictions_total",
    "vram_usage_bytes", "gtt_usage_bytes",
    "allocated_vram_bytes", "allocated_gtt_bytes",
)
_LINE = re.compile(r"QAS03_SAMPLE\s+([^\r\n]+)")
_PAIR = re.compile(r"([a-z_]+)=([0-9]+)")


def parse_samples(lines: Iterable[str]) -> list[dict[str, int]]:
    samples: list[dict[str, int]] = []
    for line in lines:
        match = _LINE.search(line)
        if not match:
            continue
        fields = {key: int(value) for key, value in _PAIR.findall(match.group(1))}
        if not all(key in fields for key in _FIELDS):
            continue
        if any(fields[key] < 0 for key in _FIELDS):
            continue
        sample = {key: fields[key] for key in _FIELDS}
        if samples and sample["timestamp_ns"] <= samples[-1]["timestamp_ns"]:
            continue
        samples.append(sample)
    return samples


def load_samples(path: str | Path) -> list[dict[str, int]]:
    with Path(path).open("r", encoding="utf-8", errors="replace") as stream:
        return parse_samples(stream)
