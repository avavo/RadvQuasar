import json
import pytest
from qas07.adaptive_feedback import (AdaptiveFeedbackEngine, AdaptiveStabilityController,
    PolicyCapability, PolicyCapabilityRegistry)
from qas07.native_event_bridge import NativeEventBridge


def event(seq, kind="compile_end", value=5_000_000):
    return {"protocol_version":1,"session_id":77,"device_id":4,"sequence":seq,"event_id":seq,
      "timestamp_ns":1000+seq,"event_type":kind,"resource_id":0,"allocation_id":0,"task_id":0,
      "status":1,"source":0,"value0":value,"value1":0,"dropped_events":0,"sequence_gaps":0}


def test_feedback_consumes_events_and_never_claims_closed_loop():
    engine=AdaptiveFeedbackEngine(NativeEventBridge())
    result=engine.process_jsonl(json.dumps(event(1))+"\n")
    assert result["accepted_events"]==1
    assert result["telemetry"]["schema"]=="quasar.qas05.telemetry"
    assert result["closed_loop"] is False
    assert result["decision"]["device_id"]==4
    assert result["decision"]["result"] in {"OBSERVATION","UNSUPPORTED"}


def test_registry_rejects_unverified_native_owner():
    registry=PolicyCapabilityRegistry()
    cap=PolicyCapability("p","owner","api", "device",0,1,True,lambda v:{"applied":True},lambda:0)
    with pytest.raises(ValueError): registry.register(cap)


def test_no_policy_is_supported_by_default():
    engine=AdaptiveFeedbackEngine(NativeEventBridge())
    result=engine.apply_verified("radv.cache",1,decision_id="d")
    assert result["result"]=="UNSUPPORTED" and not result["applied"]


def test_stability_minimum_window_cooldown_and_hysteresis():
    gate=AdaptiveStabilityController(min_observations=3,cooldown_seconds=10)
    assert not gate.evaluate("p",1,now=1)["eligible"]
    assert not gate.evaluate("p",1,now=2)["eligible"]
    assert gate.evaluate("p",1,now=3)["eligible"]
    assert gate.evaluate("p",1,now=4)["reason"]=="cooldown_active"


def test_verified_capability_requires_independent_readback_and_rollback():
    state={"value":2}
    registry=PolicyCapabilityRegistry()
    registry.register(PolicyCapability("native.limit","RADV owner","verified setter/getter", "device",0,8,True,
        lambda v:(state.update(value=v) or {"applied":True}),lambda:state["value"],
        lambda old:(state.update(value=old) or {"applied":True}),True))
    engine=AdaptiveFeedbackEngine(NativeEventBridge(),registry,AdaptiveStabilityController(min_observations=1,cooldown_seconds=0))
    result=engine.apply_verified("native.limit",4,decision_id="d1",now=100)
    assert result["result"]=="APPLIED" and result["confirmed_value"]==4


def test_readback_mismatch_triggers_supported_rollback():
    state={"value":2}
    registry=PolicyCapabilityRegistry()
    def apply(v): return {"applied":True} # ACK without state change
    def rollback(v): state["value"]=v; return {"applied":True}
    registry.register(PolicyCapability("native.limit","RADV owner","verified setter/getter", "device",0,8,True,
        apply,lambda:state["value"],rollback,True))
    engine=AdaptiveFeedbackEngine(NativeEventBridge(),registry,AdaptiveStabilityController(min_observations=1,cooldown_seconds=0))
    result=engine.apply_verified("native.limit",4,decision_id="d2",now=100)
    assert result["result"]=="UNSUPPORTED" and result["rollback"]["applied"] is True
    assert state["value"]==2


def test_qnil_cache_scheduler_and_resource_metrics_keep_measured_provenance():
    bridge=NativeEventBridge()
    rows=[event(1,"cache_lookup",0), event(2,"cache_lookup",0),
          event(3,"cache_insert",0), event(4,"resource_alloc",4096),
          event(5,"resource_free",2048), event(6,"compile_begin",0),
          event(7,"compile_end",3_000_000)]
    rows[0]["status"]=1
    rows[1]["status"]=0
    rows[2]["status"]=1
    rows[5]["task_id"]=88
    rows[6]["task_id"]=88
    result=bridge.ingest_jsonl("\n".join(json.dumps(row) for row in rows))
    values={m["name"]:m for m in result["telemetry"]["metrics"]}
    assert values["native_cache_hit_events"]["value"]==1
    assert values["native_cache_miss_events"]["value"]==1
    assert values["native_cache_hit_rate"]["value"]==0.5
    assert values["native_resource_allocated_bytes_total"]["value"]==4096
    assert values["native_resource_freed_bytes_total"]["value"]==2048
    assert values["native_compile_max_active_tasks"]["value"]==1
    assert values["native_cache_hit_rate"]["quality"]=="counter_derived"


def test_native_policy_confirmation_requires_ack_and_independent_readback():
    class OwnerAdapter:
        def __init__(self):
            self.value = True
        def readback(self, policy_id):
            assert policy_id == "QNIL_MODULE_ARTIFACT"
            return {"current_value": self.value, "generation": 0}
        def apply(self, policy_id, value):
            old = self.value
            self.value = value
            return {"action": "APPLIED", "applied": True,
                    "evidence": {"request_id": "req-13", "current_value": value,
                                 "previous_value": old}}
    owner = OwnerAdapter()
    bridge = NativeEventBridge(policy_adapter=owner)
    engine = AdaptiveFeedbackEngine(bridge, stability=AdaptiveStabilityController(
        min_observations=1, cooldown_seconds=0))
    result = engine.apply_native_policy("QNIL_MODULE_ARTIFACT", False,
                                        decision_id="decision-13", now=100)
    assert result["result"] == "VERIFIED"
    assert result["transaction"]["confirmed_value"] is False
    assert result["transaction"]["request_id"] == "req-13"


def test_native_policy_readback_mismatch_attempts_linked_rollback():
    class MismatchOwner:
        def __init__(self):
            self.value = True
            self.reads = 0
        def readback(self, policy_id):
            self.reads += 1
            # Simulate a stale independent read after the first application.
            visible = True if self.reads == 2 else self.value
            return {"current_value": visible, "generation": self.reads - 1}
        def apply(self, policy_id, value, *, rollback_of=None):
            previous = self.value
            self.value = value
            return {"action": "APPLIED", "applied": True,
                    "evidence": {"request_id": "req-original" if rollback_of is None else "req-rollback",
                                 "previous_value": previous, "current_value": value,
                                 "rollback_of": rollback_of}}
    owner = MismatchOwner()
    engine = AdaptiveFeedbackEngine(NativeEventBridge(policy_adapter=owner),
        stability=AdaptiveStabilityController(min_observations=1, cooldown_seconds=0))
    result = engine.apply_native_policy("QNIL_MODULE_ARTIFACT", False,
                                        decision_id="decision-rb", now=100)
    assert result["result"] == "FAILED"
    assert result["transaction"]["rollback"]["verified"] is True
    assert owner.value is True
