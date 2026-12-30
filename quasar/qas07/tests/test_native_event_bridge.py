import json
import pytest
from qas07.native_event_bridge import (
    NativeEventBridge, NativePolicyAdapter, ProtocolError, ProtocolState, parse_jsonl,
)


def record(seq=1, kind="cache_lookup", **kw):
    item = {"protocol_version": 1, "session_id": 9, "device_id": 2,
            "sequence": seq, "event_id": seq, "timestamp_ns": 1234 + seq,
            "event_type": kind, "resource_id": 0, "allocation_id": 0,
            "task_id": 0, "status": 1, "source": 0, "value0": 5000000,
            "value1": 0, "dropped_events": 0, "sequence_gaps": 0}
    item.update(kw)
    return item


def test_protocol_roundtrip_and_validation():
    state = ProtocolState()
    parsed = parse_jsonl(json.dumps(record()) + "\n", state)
    assert len(parsed) == 1
    with pytest.raises(ProtocolError):
        parse_jsonl(json.dumps(record()) + "\n", state)
    with pytest.raises(ProtocolError):
        parse_jsonl(json.dumps(record(2, protocol_version=99)))
    with pytest.raises(ProtocolError):
        parse_jsonl(json.dumps(record(2)) + " " * 800)


def test_gap_and_out_of_order_detection():
    state = ProtocolState()
    parse_jsonl(json.dumps(record(1)) + "\n" + json.dumps(record(4)) + "\n", state)
    assert state.gaps == 2
    with pytest.raises(ProtocolError):
        parse_jsonl(json.dumps(record(3)), state)


def test_bridge_consumes_events_and_preserves_provenance():
    bridge = NativeEventBridge()
    result = bridge.ingest_jsonl("\n".join(json.dumps(record(i, "compile_end" if i == 2 else "cache_lookup")) for i in (1, 2)))
    assert result["accepted_events"] == 2
    assert result["telemetry"]["schema"] == "quasar.qas05.telemetry"
    assert result["qas05_aco"]["schema"] == "quasar.qas05.controller"
    assert result["qas06_native_decision"]["optimization_enabled"] is False
    assert result["policy_application"].startswith("not_attempted")


def test_policy_adapter_fails_closed_without_native_transport():
    adapter = NativePolicyAdapter()
    assert adapter.apply("qnil_module_mask", {"enabled": False})["action"] == "UNSUPPORTED"
    adapter.register("qnil_module_mask", lambda request: {"applied": True, "request": request})
    assert adapter.apply("qnil_module_mask", {"enabled": False})["action"] == "APPLIED"


def test_protocol_rejects_untrusted_types_and_integer_overflow():
    with pytest.raises(ProtocolError):
        parse_jsonl(json.dumps(record(1, event_type=["cache_lookup"])))
    with pytest.raises(ProtocolError):
        parse_jsonl(json.dumps(record(1, value0=1 << 80)))
    with pytest.raises(ProtocolError):
        parse_jsonl(json.dumps(record(1, status=True)))
