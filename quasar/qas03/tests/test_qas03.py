from quasar.qas03.telemetry import parse_samples
from quasar.qas03.analyzer import analyze


def sample(t, moved, evict=0, vram=100, gtt=50):
    return {"timestamp_ns": t, "bytes_moved_total": moved, "evictions_total": evict,
            "vram_usage_bytes": vram, "gtt_usage_bytes": gtt,
            "allocated_vram_bytes": 80, "allocated_gtt_bytes": 40}


def test_parse_and_counter_rate():
    lines = ["I/RADV: QAS03_SAMPLE timestamp_ns=1000000000 bytes_moved_total=1000 evictions_total=2 vram_usage_bytes=100 gtt_usage_bytes=50 allocated_vram_bytes=80 allocated_gtt_bytes=40\n",
             "I/RADV: QAS03_SAMPLE timestamp_ns=3000000000 bytes_moved_total=5000 evictions_total=3 vram_usage_bytes=200 gtt_usage_bytes=60 allocated_vram_bytes=90 allocated_gtt_bytes=45\n"]
    parsed = parse_samples(lines)
    assert len(parsed) == 2
    result = analyze(parsed, vram_budget_bytes=1000, gtt_budget_bytes=1000,
                     thermal_snapshot={"thermal_zones": [{"temperature_c": 45.0}]})
    assert result["intervals"][0]["bytes_moved_delta"] == 4000
    assert result["intervals"][0]["counter_derived_bytes_moved_per_second"] == 2000
    assert result["latest_heap_pressure_ratio"]["vram"] == 0.2
    assert result["cache_metrics"]["hit_rate"] is None


def test_invalid_or_incomplete_samples_are_ignored():
    parsed = parse_samples(["QAS03_SAMPLE timestamp_ns=1 bytes_moved_total=2\n",
                            "QAS03_SAMPLE timestamp_ns=2 bytes_moved_total=3 evictions_total=0 vram_usage_bytes=0 gtt_usage_bytes=0 allocated_vram_bytes=0 allocated_gtt_bytes=0\n"])
    assert len(parsed) == 1
    assert parsed[0]["timestamp_ns"] == 2


def test_pressure_recommendation_is_not_automatic():
    result = analyze([sample(1_000_000_000, 100), sample(2_000_000_000, 200, vram=900)],
                     vram_budget_bytes=1000, gtt_budget_bytes=1000,
                     thermal_snapshot={"thermal_zones": [{"temperature_c": 50.0}]})
    assert result["high_pressure_detected"] is True
    assert any(r["action"] == "reduce_transient_resource_retention" and not r["automatic_change"]
               for r in result["recommendations"])


def test_thermal_unknown_keeps_guard_active():
    result = analyze([sample(1, 1), sample(2, 2)])
    assert result["thermal"]["guard_active"] is True
    assert result["policy"]["automatic_memory_rewrites"] is False


def test_counter_reset_does_not_create_negative_bandwidth():
    result = analyze([sample(1, 100), sample(2, 10)])
    assert result["valid_interval_count"] == 0
    assert result["intervals"] == []


def test_gpu_wide_counter_scope_is_explicit():
    result = analyze([sample(1, 100), sample(1_000_000_001, 200)])
    assert result["bandwidth_interpretation"]["is_process_isolated"] is False
    assert result["bandwidth_interpretation"]["is_peak_bandwidth"] is False


def test_zero_counter_is_ambiguous_not_proven_idle():
    result = analyze([sample(1, 0), sample(1_000_000_001, 0)])
    assert result["intervals"][0]["quality"] == "counter_delta_zero_ambiguous"
    assert any("unsupported counter" in warning for warning in result["warnings"])
