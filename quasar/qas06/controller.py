"""Fail-closed adaptive execution policy over parsed native RADV observations."""
from __future__ import annotations


def evaluate_native_telemetry(report: dict) -> dict:
    metrics = report.get("metrics", []) if isinstance(report, dict) else []
    names = {m.get("name") for m in metrics if isinstance(m, dict)}
    queue = [m for m in metrics if isinstance(m, dict) and m.get("name") == "radv_submit_queue_submit_avg"]
    memory = {m.get("name") for m in metrics if isinstance(m, dict) and m.get("source") == "RADV_QAS03_AMDGPU_QUERY"}
    signals = []
    if queue:
        signals.append({"signal": "cpu_queue_submit_phase", "value_us": queue[-1].get("value"),
                        "sample_count": queue[-1].get("sample_count"), "quality": "measured"})
    if {"bytes_moved_total", "vram_usage_bytes", "gtt_usage_bytes"}.issubset(memory):
        signals.append({"signal": "device_memory_activity", "quality": "counter_derived",
                        "scope": "device_wide", "causality": "not_proven"})
    # These RADV logs do not expose GPU busy %, per-process bandwidth, or GPU execution duration.
    return {"schema": "quasar.qas06.adaptive_decision", "version": 1,
            "decision": "OBSERVE_ONLY" if signals else "NO_ACTION",
            "signals": signals, "missing_required_for_optimization": [
                key for key in ("gpu_busy_pct", "gpu_execution_ms", "per_process_dram_bytes_per_second") if key not in names],
            "optimization_enabled": False,
            "reason": "Available native observations are insufficient to prove a safe optimization target."}
