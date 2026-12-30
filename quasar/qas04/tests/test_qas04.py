from qas04.policy import evaluate_policy
from qas04.controller import MemoryOptimizationController
from qas04.pool import TransientResourcePool


def analysis(vram=0.2, evictions=0):
    return {
        "latest_heap_pressure_ratio": {"vram": vram, "gtt": 0.1},
        "intervals": [{"evictions_delta": evictions}],
        "thermal": {"max_temperature_c": 45.0},
    }


def test_policy_requires_evidence_and_keeps_bandwidth_unconfirmed():
    result = evaluate_policy(analysis())
    assert result["proposals"][0]["action"] == "collect_more_samples"
    assert result["signals"]["bandwidth_bottleneck_confirmed"] is False


def test_high_pressure_and_evictions_propose_release():
    result = evaluate_policy(analysis(0.92, 4), thermal_snapshot={"thermal_zones": [{"temperature_c": 50}]})
    assert result["proposals"][0]["id"] == "reduce_transient_retention"


def test_unknown_thermal_blocks_execution():
    ctl = MemoryOptimizationController()
    unknown = analysis(0.92, 4)
    unknown["thermal"]["max_temperature_c"] = None
    policy = ctl.inspect(unknown, thermal_snapshot=None)
    called = []
    ctl.register_adapter("release_transient_resources", lambda p: called.append(p) or {"released": 1})
    applied = ctl.apply(policy, enabled=True)
    assert not applied["applied"]
    assert not called
    assert applied["reason"] == "thermal guard blocks adaptive changes"


def test_adapter_requires_explicit_opt_in():
    ctl = MemoryOptimizationController()
    policy = ctl.inspect(analysis(0.92, 4), thermal_snapshot={"thermal_zones": [{"temperature_c": 45}]})
    called = []
    ctl.register_adapter("release_transient_resources", lambda p: called.append(p) or {"released": 2})
    assert ctl.apply(policy)["applied"] == []
    assert not called
    applied = ctl.apply(policy, enabled=True)
    assert len(applied["applied"]) == 1
    assert called


def test_pool_reuses_and_respects_budget():
    disposed = []
    pool = TransientResourcePool(100, disposed.append)
    resource = object()
    assert pool.release("a", resource, 60)
    assert pool.acquire("a") is resource
    assert pool.stats()["hits"] == 1
    assert pool.release("b", object(), 60)
    assert pool.stats()["retained_bytes"] == 60
    assert pool.stats()["evictions"] == 1
    assert len(disposed) == 1


def test_pool_rejects_oversized_resource():
    disposed = []
    pool = TransientResourcePool(32, disposed.append)
    resource = object()
    assert not pool.release("large", resource, 64)
    assert disposed == [resource]
    assert pool.stats()["retained_bytes"] == 0


def test_pool_clear_disposes_resources():
    disposed = []
    pool = TransientResourcePool(128, disposed.append)
    a, b = object(), object()
    pool.release("a", a, 32)
    pool.release("b", b, 32)
    pool.clear()
    assert set(disposed) == {a, b}
    assert pool.stats()["entries"] == 0


def test_inspect_samples_bridges_qas03_analysis():
    ctl = MemoryOptimizationController()
    samples = [
        {"timestamp_ns": 1_000_000_000, "bytes_moved_total": 10, "evictions_total": 0,
         "vram_usage_bytes": 900, "gtt_usage_bytes": 10, "allocated_vram_bytes": 50,
         "allocated_gtt_bytes": 5},
        {"timestamp_ns": 2_000_000_000, "bytes_moved_total": 20, "evictions_total": 1,
         "vram_usage_bytes": 920, "gtt_usage_bytes": 10, "allocated_vram_bytes": 55,
         "allocated_gtt_bytes": 5},
    ]
    result = ctl.inspect_samples(samples, vram_budget_bytes=1000, gtt_budget_bytes=1000,
                                 thermal_snapshot={"thermal_zones": [{"temperature_c": 40}]})
    assert result["analysis"]["valid_interval_count"] == 1
    assert result["policy"]["signals"]["heap_pressure_high"] is True


def test_qas02_bridge_is_read_only():
    class FakeQAS02:
        def report(self):
            return {"cache": {"hits": 2}, "scheduler": {"pending": 0}}
    result = MemoryOptimizationController().inspect_shader_intelligence(FakeQAS02())
    assert result["qas02_report"]["cache"]["hits"] == 2
    assert "no native RADV" in result["integration_scope"]


def test_pool_threaded_release_acquire_is_bounded():
    from concurrent.futures import ThreadPoolExecutor
    pool = TransientResourcePool(256)
    def worker(i):
        key = f"resource-{i % 8}"
        pool.release(key, object(), 16)
        pool.acquire(key)
    with ThreadPoolExecutor(max_workers=8) as executor:
        list(executor.map(worker, range(200)))
    stats = pool.stats()
    assert stats["retained_bytes"] <= stats["budget_bytes"]
    assert stats["entries"] <= 8


def test_adapter_exception_is_reported_without_crashing():
    ctl = MemoryOptimizationController()
    policy = ctl.inspect(analysis(0.92, 2), thermal_snapshot={"thermal_zones": [{"temperature_c": 42}]})
    def broken(_):
        raise RuntimeError("failure")
    ctl.register_adapter("release_transient_resources", broken)
    result = ctl.apply(policy, enabled=True)
    assert not result["applied"]
    assert result["skipped"][0]["reason"] == "adapter failed: RuntimeError"
