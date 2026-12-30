"""Strict parser for opt-in telemetry emitted by the bundled RADV source.

Only metrics actually printed by RADV are returned. Aggregate submit-profile
values are CPU-side phase durations, not GPU execution time.
"""
from __future__ import annotations
import re
from typing import Iterable

_PROFILE = re.compile(r"radv: submit profile (?P<phase>[a-z_]+) n=(?P<count>\d+) avg_us=(?P<avg>[0-9]+(?:\.[0-9]+)?)")
_QAS03 = re.compile(r"QAS03_SAMPLE timestamp_ns=(?P<ts>\d+) bytes_moved_total=(?P<moved>\d+) evictions_total=(?P<evict>\d+) vram_usage_bytes=(?P<vram>\d+) gtt_usage_bytes=(?P<gtt>\d+) allocated_vram_bytes=(?P<avram>\d+) allocated_gtt_bytes=(?P<agtt>\d+)")


def parse_radv_log(lines: Iterable[str]) -> dict:
    metrics = []
    for line in lines:
        match = _PROFILE.search(line)
        if match:
            phase = match.group("phase")
            metrics.append({"name": f"radv_submit_{phase}_avg", "value": float(match.group("avg")),
                            "unit": "us", "source": "RADV_XCLIPSE_SUBMIT_PROFILE",
                            "quality": "measured", "sample_count": int(match.group("count")),
                            "scope": "CPU_submit_phase", "gpu_execution_time": False})
            continue
        match = _QAS03.search(line)
        if match:
            d = match.groupdict()
            ts = int(d["ts"])
            for field, name in (("moved", "bytes_moved_total"), ("evict", "evictions_total"),
                                ("vram", "vram_usage_bytes"), ("gtt", "gtt_usage_bytes"),
                                ("avram", "allocated_vram_bytes"), ("agtt", "allocated_gtt_bytes")):
                metrics.append({"name": name, "value": int(d[field]), "unit": "bytes" if field != "evict" else "count",
                                "source": "RADV_QAS03_AMDGPU_QUERY", "quality": "counter_derived",
                                "timestamp_ns": ts, "scope": "device_wide_cumulative"})
    return {"schema": "quasar.qas06.radv_telemetry", "version": 1, "metrics": metrics,
            "limitations": ["Submit profile is CPU-side aggregate timing, not GPU execution timing.",
                            "QAS-03 AMDGPU counters are device-wide cumulative values, not per-process DRAM bandwidth.",
                            "No metric is synthesized when its RADV log record is absent."]}
