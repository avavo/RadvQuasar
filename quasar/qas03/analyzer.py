"""Conservative memory pressure and bandwidth-counter analysis."""
from __future__ import annotations
from typing import Any

_GIB = 1024 ** 3


def _valid_number(value: Any) -> bool:
    return isinstance(value, (int, float)) and not isinstance(value, bool) and value >= 0


def analyze(samples: list[dict[str, int]], *, vram_budget_bytes: int | None = None,
            gtt_budget_bytes: int | None = None, thermal_snapshot: dict | None = None,
            high_pressure_ratio: float = 0.85, high_temperature_c: float = 80.0) -> dict:
    intervals = []
    for previous, current in zip(samples, samples[1:]):
        elapsed_ns = current["timestamp_ns"] - previous["timestamp_ns"]
        moved = current["bytes_moved_total"] - previous["bytes_moved_total"]
        evictions = current["evictions_total"] - previous["evictions_total"]
        if elapsed_ns <= 0 or moved < 0 or evictions < 0:
            continue
        seconds = elapsed_ns / 1_000_000_000
        intervals.append({
            "start_timestamp_ns": previous["timestamp_ns"],
            "end_timestamp_ns": current["timestamp_ns"],
            "elapsed_seconds": seconds,
            "bytes_moved_delta": moved,
            "evictions_delta": evictions,
            "counter_derived_bytes_moved_per_second": moved / seconds,
            "counter_derived_gib_per_second": moved / seconds / _GIB,
            "quality": "counter_delta_zero_ambiguous" if previous["bytes_moved_total"] == 0 and current["bytes_moved_total"] == 0 else "counter_delta_observed",
            "scope": "GPU-wide AMDGPU counter; not isolated to this process",
        })

    latest = samples[-1] if samples else None
    pressure = {"vram": None, "gtt": None}
    if latest and vram_budget_bytes and vram_budget_bytes > 0:
        pressure["vram"] = latest["vram_usage_bytes"] / vram_budget_bytes
    if latest and gtt_budget_bytes and gtt_budget_bytes > 0:
        pressure["gtt"] = latest["gtt_usage_bytes"] / gtt_budget_bytes

    temperatures = []
    if thermal_snapshot:
        for zone in thermal_snapshot.get("thermal_zones", []):
            value = zone.get("temperature_c")
            if _valid_number(value):
                temperatures.append(float(value))
    max_temp = max(temperatures) if temperatures else None

    warnings = []
    if len(samples) < 2:
        warnings.append("At least two valid counter samples are required to calculate a rate.")
    if not samples:
        warnings.append("No QAS03_SAMPLE records were found; bandwidth activity is unavailable.")
    elif all(item["bytes_moved_total"] == 0 for item in samples):
        warnings.append("Bytes-moved counter stayed at zero; this may mean no activity or an unsupported counter.")
    if vram_budget_bytes is None and gtt_budget_bytes is None:
        warnings.append("Heap capacity was not supplied; occupancy ratios are unavailable.")
    if not thermal_snapshot or max_temp is None:
        warnings.append("QAS-01 thermal readings are unavailable; thermal headroom is unknown.")

    high_pressure = any(value is not None and value >= high_pressure_ratio for value in pressure.values())
    thermal_guard = max_temp is None or max_temp >= high_temperature_c
    recommendations = []
    if high_pressure:
        recommendations.append({"priority": "high", "action": "reduce_transient_resource_retention",
                                "reason": "Measured heap usage reached the configured pressure threshold.",
                                "automatic_change": False})
    if intervals and any(item["evictions_delta"] > 0 for item in intervals):
        recommendations.append({"priority": "medium", "action": "investigate_eviction_churn",
                                "reason": "The cumulative GPU eviction counter increased between samples.",
                                "automatic_change": False})
    if thermal_guard:
        recommendations.append({"priority": "high", "action": "keep_memory_policy_conservative",
                                "reason": "Thermal headroom is high or unknown; do not enable aggressive memory experiments.",
                                "automatic_change": False})
    if not recommendations:
        recommendations.append({"priority": "info", "action": "collect_more_workload_samples",
                                "reason": "No measured pressure trigger was established by the supplied data.",
                                "automatic_change": False})

    return {
        "schema": "quasar.qas03.analysis", "version": 1,
        "sample_count": len(samples), "valid_interval_count": len(intervals),
        "latest_sample": latest,
        "intervals": intervals,
        "latest_heap_pressure_ratio": pressure,
        "heap_usage_scope": "global GPU heap counters; not process-isolated",
        "high_pressure_detected": high_pressure,
        "thermal": {"max_temperature_c": max_temp, "quality": "measured" if max_temp is not None else "unavailable",
                    "guard_active": thermal_guard},
        "cache_metrics": {"hit_rate": None, "miss_rate": None, "status": "not_exposed_by_sample_source"},
        "access_patterns": {"status": "not_inferred", "reason": "Allocation and global counter samples do not expose per-request addresses or cache-line behavior."},
        "bandwidth_interpretation": {
            "metric": "counter-derived bytes moved per second",
            "is_peak_bandwidth": False,
            "is_process_isolated": False,
            "read_write_split_available": False,
            "note": "AMDGPU cumulative bytes-moved delta is a device-wide activity proxy, not a direct DRAM read/write bandwidth measurement.",
        },
        "recommendations": recommendations,
        "warnings": warnings,
        "policy": {"automatic_memory_rewrites": False, "shader_semantics_changed": False,
                   "thermal_policy": "read-only guard; no clocks, voltage, or OS limits changed"},
    }
