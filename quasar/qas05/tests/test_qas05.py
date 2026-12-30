import pytest
from qas05.analyzer import classify_workload, analyze_workload
from qas05.telemetry import metric, envelope
from qas05.controller import AdaptivePerformanceController
from qas05.profiler import PerformanceProfiler

def test_unknown_when_no_signals():
    assert classify_workload({})["classification"] == "UNKNOWN"

def test_gpu_bound_requires_two_signals():
    assert classify_workload({"gpu_busy_pct":99})["classification"] == "UNKNOWN"
    assert classify_workload({"gpu_busy_pct":99,"gpu_execution_ms":10})["classification"] == "GPU_BOUND"

def test_memory_bound_corroborated():
    assert classify_workload({"memory_pressure_ratio":.95,"bytes_moved_per_second":100})["classification"] == "MEMORY_BOUND"

def test_shader_bound_corroborated():
    assert classify_workload({"shader_compile_ms":20,"pipeline_wait_ms":12})["classification"] == "SHADER_BOUND"

def test_cpu_submission_bound():
    assert classify_workload({"cpu_submit_ms":30,"gpu_execution_ms":10})["classification"] == "CPU_SUBMISSION_BOUND"

def test_unified_metric_provenance():
    m=metric("gpu_busy_pct",90,"percent","test",confidence=.9)
    assert envelope([m])["metrics"][0]["source"]=="test"
    with pytest.raises(ValueError): envelope([m,m])

def test_controller_is_advisory_and_thermal_fail_safe():
    c=AdaptivePerformanceController()
    r=c.evaluate({"memory_pressure_ratio":.9,"bytes_moved_per_second":20})
    assert r["proposal"]["automatic_change"] is False and r["applied"] is False
    c.register_adapter("reduce_transient_retention",lambda p:{"ok":True})
    assert c.apply(r["proposal"],enabled=True,thermal_state="unknown")["applied"] is False
    assert c.apply(r["proposal"],enabled=True,thermal_state="normal")["applied"] is True

def test_disable_strategy():
    c=AdaptivePerformanceController(); c.disable_strategy("reduce_transient_retention")
    p={"strategy":"reduce_transient_retention"}
    assert c.apply(p,enabled=True,thermal_state="normal")["applied"] is False

def test_profiler_only_reports_supplied_samples():
    p=PerformanceProfiler(); p.record("baseline",frame_times_ms=[10,20,30])
    report=p.report(); assert report["modes"]["baseline"]["mean_frame_time_ms"]==20
    assert report["comparison_status"]=="insufficient_modes"

def test_multi_evidence_mixed():
    x=classify_workload({"gpu_busy_pct":99,"gpu_execution_ms":10,"memory_pressure_ratio":.9,"bytes_moved_per_second":100})
    assert x["classification"]=="MIXED_WORKLOAD"
