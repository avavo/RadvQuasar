"""Evidence-driven, conservative memory optimization policy.

The policy never treats a device-wide bytes-moved counter as a DRAM bandwidth
measurement. It emits actionable proposals, but execution requires an
explicitly registered adapter and an explicit opt-in.
"""
from __future__ import annotations

from typing import Any


def _peak_temperature(snapshot: dict | None) -> float | None:
    values = []
    for zone in (snapshot or {}).get("thermal_zones", []):
        value = zone.get("temperature_c") if isinstance(zone, dict) else None
        if isinstance(value, (int, float)) and not isinstance(value, bool) and value >= 0:
            values.append(float(value))
    return max(values) if values else None


def evaluate_policy(analysis: dict, *, thermal_snapshot: dict | None = None,
                    high_pressure_ratio: float = 0.85,
                    hot_temperature_c: float = 80.0) -> dict:
    """Convert measured QAS-03 signals into conservative optimization proposals."""
    pressure = analysis.get("latest_heap_pressure_ratio", {})
    vram = pressure.get("vram")
    gtt = pressure.get("gtt")
    known_pressure = [float(v) for v in (vram, gtt)
                      if isinstance(v, (int, float)) and not isinstance(v, bool)]
    pressure_high = any(v >= high_pressure_ratio for v in known_pressure)
    intervals = analysis.get("intervals", [])
    eviction_growth = any(
        isinstance(item, dict) and isinstance(item.get("evictions_delta"), int)
        and item["evictions_delta"] > 0 for item in intervals
    )
    temp = _peak_temperature(thermal_snapshot) or analysis.get("thermal", {}).get("max_temperature_c")
    thermal_unknown = temp is None
    thermal_hot = thermal_unknown or temp >= hot_temperature_c

    proposals: list[dict[str, Any]] = []
    if pressure_high and eviction_growth:
        proposals.append({
            "id": "reduce_transient_retention",
            "action": "release_reusable_transient_resources",
            "priority": "high",
            "reason": "Heap pressure crossed the configured threshold and the eviction counter increased.",
            "requires_adapter": "release_transient_resources",
            "automatic": False,
        })
    elif pressure_high:
        proposals.append({
            "id": "cap_transient_retention",
            "action": "tighten_transient_resource_budget",
            "priority": "medium",
            "reason": "Heap occupancy crossed the configured threshold; eviction growth was not established.",
            "requires_adapter": "set_transient_budget",
            "automatic": False,
        })
    elif eviction_growth:
        proposals.append({
            "id": "investigate_eviction_churn",
            "action": "collect_finer_grained_resource_lifetime_data",
            "priority": "medium",
            "reason": "Evictions increased, but heap pressure alone does not establish a safe release target.",
            "requires_adapter": None,
            "automatic": False,
        })

    if thermal_hot:
        proposals = [p for p in proposals if p["id"] != "cap_transient_retention"]
        proposals.append({
            "id": "thermal_guard",
            "action": "keep_optimization_conservative",
            "priority": "high",
            "reason": "Thermal headroom is unknown or above the configured limit.",
            "requires_adapter": None,
            "automatic": False,
        })

    if not proposals:
        proposals.append({
            "id": "observe",
            "action": "collect_more_samples",
            "priority": "info",
            "reason": "Available measurements do not justify a memory-policy change.",
            "requires_adapter": None,
            "automatic": False,
        })

    return {
        "schema": "quasar.qas04.memory_policy",
        "version": 1,
        "signals": {
            "heap_pressure_high": pressure_high,
            "eviction_growth_observed": eviction_growth,
            "peak_temperature_c": temp,
            "thermal_state": "unknown" if thermal_unknown else ("hot" if temp >= hot_temperature_c else "normal"),
            "bandwidth_bottleneck_confirmed": False,
        },
        "proposals": proposals,
        "execution": {
            "enabled": False,
            "mode": "advisory",
            "reason": "No policy is applied without explicit opt-in and a registered integration adapter.",
        },
    }
