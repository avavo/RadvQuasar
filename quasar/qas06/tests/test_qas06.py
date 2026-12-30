from quasar.qas06 import parse_radv_log, evaluate_native_telemetry


def test_parse_native_submit_profile_without_calling_it_gpu_time():
    report = parse_radv_log(["radv: submit profile queue_submit n=1000 avg_us=23.5"])
    metric = report["metrics"][0]
    assert metric["value"] == 23.5
    assert metric["scope"] == "CPU_submit_phase"
    assert metric["gpu_execution_time"] is False


def test_parse_qas03_device_wide_counters():
    line = ("QUASAR_MEM: QAS03_SAMPLE timestamp_ns=100 bytes_moved_total=200 evictions_total=3 "
            "vram_usage_bytes=400 gtt_usage_bytes=500 allocated_vram_bytes=600 allocated_gtt_bytes=700")
    report = parse_radv_log([line])
    assert len(report["metrics"]) == 6
    assert all(m["scope"] == "device_wide_cumulative" for m in report["metrics"])


def test_controller_fails_closed_without_gpu_execution_counters():
    report = parse_radv_log(["radv: submit profile queue_submit n=1000 avg_us=23.5"])
    decision = evaluate_native_telemetry(report)
    assert decision["decision"] == "OBSERVE_ONLY"
    assert decision["optimization_enabled"] is False
    assert "gpu_execution_ms" in decision["missing_required_for_optimization"]


def test_empty_input_does_not_fabricate_metrics():
    report = parse_radv_log([])
    assert report["metrics"] == []
    assert evaluate_native_telemetry(report)["decision"] == "NO_ACTION"
