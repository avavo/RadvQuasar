"""Validated host-side ingestion for QNIL JSONL protocol v1.

This module never loads or calls into libvulkan_radeon. The host must provide
records exported by a native consumer through an explicit transport.
"""
from __future__ import annotations

import json
import threading
from collections import Counter, deque
from dataclasses import dataclass, field
from typing import Any, Callable, Iterable

from qas05.telemetry import envelope, metric
from qas05.controller import AdaptivePerformanceController
from qas06.controller import evaluate_native_telemetry

PROTOCOL_VERSION = 1
MAX_MESSAGE_BYTES = 768
EVENT_TYPES = {
    "cache_lookup", "cache_insert", "compile_begin", "compile_end",
    "resource_create", "resource_destroy", "resource_alloc", "resource_bind",
    "resource_free", "controller_decision", "unknown",
}
REQUIRED_INT_FIELDS = (
    "protocol_version", "session_id", "device_id", "sequence", "event_id",
    "timestamp_ns", "resource_id", "allocation_id", "task_id", "status",
    "source", "value0", "value1", "dropped_events", "sequence_gaps",
)


class ProtocolError(ValueError):
    """Malformed or incompatible QNIL event message."""


@dataclass
class ProtocolState:
    last_sequence: dict[tuple[int, int], int] = field(default_factory=dict)
    seen: set[tuple[int, int, int]] = field(default_factory=set)
    duplicates: int = 0
    gaps: int = 0
    malformed: int = 0
    transport_gaps: int = 0
    reported_gaps: dict[tuple[int, int], int] = field(default_factory=dict)
    history_limit: int = 8192
    session_limit: int = 128
    _seen_order: Any = field(default_factory=deque, repr=False)

    def validate(self, record: dict[str, Any]) -> dict[str, Any]:
        if not isinstance(record, dict):
            raise ProtocolError("record must be a JSON object")
        if record.get("protocol_version") != PROTOCOL_VERSION:
            raise ProtocolError("unsupported protocol version")
        for key in REQUIRED_INT_FIELDS:
            value = record.get(key)
            if isinstance(value, bool) or not isinstance(value, int) or value < 0:
                raise ProtocolError(f"invalid integer field: {key}")
            limit = (1 << 32) - 1 if key in {"status", "source"} else (1 << 64) - 1
            if value > limit:
                raise ProtocolError(f"integer field out of range: {key}")
        if record["session_id"] == 0 or record["device_id"] == 0 or record["event_id"] == 0:
            raise ProtocolError("session_id, device_id and event_id must be nonzero")
        if record["sequence"] != record["event_id"]:
            raise ProtocolError("sequence/event_id mismatch")
        event_type = record.get("event_type")
        if not isinstance(event_type, str) or event_type not in EVENT_TYPES:
            raise ProtocolError("unknown event type")
        identity = (record["session_id"], record["device_id"], record["event_id"])
        if identity in self.seen:
            self.duplicates += 1
            raise ProtocolError("duplicate event")
        key = identity[:2]
        if key not in self.last_sequence and len(self.last_sequence) >= self.session_limit:
            oldest = next(iter(self.last_sequence))
            self.last_sequence.pop(oldest, None)
            self.reported_gaps.pop(oldest, None)
        previous = self.last_sequence.get(key)
        observed_gap = 0
        if previous is not None and record["sequence"] > previous + 1:
            observed_gap = record["sequence"] - previous - 1
        if previous is not None and record["sequence"] <= previous:
            raise ProtocolError("out-of-order event")
        reported = record["sequence_gaps"]
        old_reported = self.reported_gaps.get(key, 0)
        reported_delta = max(0, reported - old_reported)
        self.gaps += observed_gap
        self.transport_gaps += max(0, reported_delta - observed_gap)
        self.reported_gaps[key] = max(old_reported, reported)
        self.last_sequence[key] = record["sequence"]
        self.seen.add(identity)
        self._seen_order.append(identity)
        while len(self._seen_order) > self.history_limit:
            self.seen.discard(self._seen_order.popleft())
        return record


def parse_jsonl(data: str | bytes, state: ProtocolState | None = None) -> list[dict[str, Any]]:
    if isinstance(data, bytes):
        try:
            data = data.decode("utf-8")
        except UnicodeDecodeError as exc:
            raise ProtocolError("message is not UTF-8") from exc
    state = state or ProtocolState()
    records = []
    for line_no, line in enumerate(data.splitlines(), 1):
        if not line:
            continue
        if len(line.encode("utf-8")) > MAX_MESSAGE_BYTES:
            state.malformed += 1
            raise ProtocolError(f"message exceeds maximum size at line {line_no}")
        try:
            item = json.loads(line)
            records.append(state.validate(item))
        except (json.JSONDecodeError, ProtocolError) as exc:
            state.malformed += 1
            raise ProtocolError(f"invalid JSONL at line {line_no}: {exc}") from exc
    return records


class NativePolicyAdapter:
    """Fail-closed adapter registry; callbacks must be supplied by a real host transport."""
    def __init__(self) -> None:
        self._callbacks: dict[str, Callable[[dict[str, Any]], dict[str, Any]]] = {}
        self._readbacks: dict[str, Callable[[], dict[str, Any]]] = {}
        self._generation = 0

    def register(self, policy_id: str, callback: Callable[[dict[str, Any]], dict[str, Any]]) -> None:
        if not policy_id or not callable(callback):
            raise ValueError("policy_id and callable callback are required")
        self._callbacks[policy_id] = callback

    def apply(self, policy_id: str, value: Any, *, rollback_of: str | None = None) -> dict[str, Any]:
        callback = self._callbacks.get(policy_id)
        if callback is None:
            return {"action": "UNSUPPORTED", "applied": False,
                    "reason": "no native host transport registered"}
        try:
            result = callback({"policy_id": policy_id, "value": value, "rollback_of": rollback_of})
        except Exception as exc:  # fail closed; do not leak exception details into telemetry
            return {"action": "UNSUPPORTED", "applied": False,
                    "reason": f"native adapter failed: {type(exc).__name__}"}
        if not isinstance(result, dict) or result.get("applied") is not True:
            action = result.get("action") if isinstance(result, dict) else None
            if action in {"OBSERVATION", "RECOMMENDATION", "CONFIGURATION", "UNSUPPORTED"}:
                return {"action": action, "applied": False, "evidence": result}
            return {"action": "UNSUPPORTED", "applied": False,
                    "reason": "adapter did not provide explicit applied confirmation"}
        if "current_value" in result and result["current_value"] != value:
            return {"action": "UNSUPPORTED", "applied": False,
                    "reason": "native owner read-back differs from requested value", "evidence": result}
        return {"action": "APPLIED", "applied": True, "evidence": result}

    def register_unix_endpoint(self, policy_id: str, socket_path: str, *, session_id: int,
                               device_id: int, expected_generation: int = 0, timeout: float = .25) -> None:
        """Register a real bounded Unix-socket command/ACK client; no implicit application."""
        from .native_policy_control import PolicyCommand, UnixPolicyClient
        client = UnixPolicyClient(socket_path, timeout)
        generation_state = {"value": expected_generation}
        request_lock = threading.Lock()
        def send(payload: dict[str, Any]) -> dict[str, Any]:
            with request_lock:
                command = PolicyCommand(request_id=__import__("uuid").uuid4().hex,
                    session_id=session_id, device_id=device_id, policy_id=policy_id,
                    value=payload.get("value"), expected_generation=generation_state["value"],
                    ttl_ms=1000, reversible=True, rollback_of=payload.get("rollback_of"))
                ack = client.request(command)
                generation_state["value"] = ack["generation"]
                return {"action": ack["action"], "applied": ack["applied"],
                        "generation": ack["generation"], "reason": ack.get("reason", ""),
                        "previous_value": ack.get("previous_value"),
                        "current_value": ack.get("current_value"),
                        "request_id": command.request_id}
        def readback() -> dict[str, Any]:
            with request_lock:
                ack = client.query(policy_id, session_id=session_id, device_id=device_id)
                if ack.get("action") != "CONFIGURATION" or ack.get("applied") is not False:
                    raise RuntimeError("native owner did not return a state query")
                return {"current_value": ack.get("current_value"),
                        "generation": ack.get("generation"), "reason": ack.get("reason", "")}
        self.register(policy_id, send)
        self._readbacks[policy_id] = readback

    def readback(self, policy_id: str) -> dict[str, Any]:
        callback = self._readbacks.get(policy_id)
        if callback is None:
            raise RuntimeError("no native owner read-back endpoint registered")
        return callback()


class NativeEventBridge:
    def __init__(self, policy_adapter: NativePolicyAdapter | None = None) -> None:
        self.protocol = ProtocolState()
        self.counts: Counter[str] = Counter()
        self.events: deque[dict[str, Any]] = deque(maxlen=4096)
        self.policy_adapter = policy_adapter or NativePolicyAdapter()
        self.aco = AdaptivePerformanceController()
        self.last_dropped_events = 0
        self._resource_allocated_bytes = 0
        self._resource_freed_bytes = 0
        self._active_compile_tasks: set[int] = set()
        self._max_active_compile_tasks = 0

    def ingest(self, records: Iterable[dict[str, Any]]) -> dict[str, Any]:
        accepted = []
        for record in records:
            self.protocol.validate(record)
            self.counts[record["event_type"]] += 1
            self.last_dropped_events = max(self.last_dropped_events, record["dropped_events"])
            accepted.append(record)
            self.events.append(record)
        metrics = [
            metric("native_cache_lookup_events", self.counts["cache_lookup"], "events", "QNIL", "counter_derived"),
            metric("native_cache_insert_events", self.counts["cache_insert"], "events", "QNIL", "counter_derived"),
            metric("native_compile_begin_events", self.counts["compile_begin"], "events", "QNIL", "counter_derived"),
            metric("native_compile_end_events", self.counts["compile_end"], "events", "QNIL", "counter_derived"),
            metric("native_resource_bind_events", self.counts["resource_bind"], "events", "QNIL", "counter_derived"),
            metric("native_dropped_events", self.last_dropped_events, "events", "QNIL", "counter_derived"),
        ]
        compile_durations = [r["value0"] for r in accepted
                             if r["event_type"] == "compile_end" and r["value0"] >= 0]
        if compile_durations:
            metrics.append(metric("native_compile_duration_mean_ms",
                                  sum(compile_durations) / len(compile_durations) / 1_000_000,
                                  "ms", "QNIL", "measured"))
        report = envelope(metrics, workload_state="NATIVE_RADV_OBSERVATION")
        # QAS-06 accepts a native telemetry envelope; it remains fail-closed.
        qas06 = evaluate_native_telemetry(report)
        # QAS-05 consumes only metrics that are semantically supported by its classifier.
        qas05_input: dict[str, Any] = {}
        if compile_durations:
            qas05_input["shader_compile_ms"] = sum(compile_durations) / len(compile_durations) / 1_000_000
        aco = self.aco.evaluate(qas05_input)
        return {
            "accepted_events": len(accepted),
            "telemetry": report,
            "qas05_aco": aco,
            "qas06_native_decision": qas06,
            "protocol": {"duplicates": self.protocol.duplicates,
                         "sequence_gaps": self.protocol.gaps + self.protocol.transport_gaps,
                         "malformed": self.protocol.malformed},
            "policy_application": "not_attempted_without_registered_native_transport",
        }

    def ingest_jsonl(self, data: str | bytes) -> dict[str, Any]:
        records = parse_jsonl(data, self.protocol)
        # parse_jsonl has already advanced protocol state; ingest only updates aggregation.
        accepted = []
        for record in records:
            self.counts[record["event_type"]] += 1
            kind = record["event_type"]
            if kind == "cache_lookup":
                self.counts["cache_hits" if record["status"] else "cache_misses"] += 1
            elif kind == "cache_insert" and record["status"]:
                self.counts["cache_insert_success"] += 1
            elif kind == "resource_alloc":
                self._resource_allocated_bytes += record["value0"]
            elif kind == "resource_free":
                self._resource_freed_bytes += record["value0"]
            elif kind == "compile_begin" and record["task_id"]:
                self._active_compile_tasks.add(record["task_id"])
                self._max_active_compile_tasks = max(self._max_active_compile_tasks, len(self._active_compile_tasks))
            elif kind == "compile_end" and record["task_id"]:
                self._active_compile_tasks.discard(record["task_id"])
            self.last_dropped_events = max(self.last_dropped_events, record["dropped_events"])
            accepted.append(record)
            self.events.append(record)
        metrics = [
            metric("native_cache_lookup_events", self.counts["cache_lookup"], "events", "QNIL", "counter_derived"),
            metric("native_cache_hit_events", self.counts["cache_hits"], "events", "QNIL", "counter_derived"),
            metric("native_cache_miss_events", self.counts["cache_misses"], "events", "QNIL", "counter_derived"),
            metric("native_cache_insert_events", self.counts["cache_insert"], "events", "QNIL", "counter_derived"),
            metric("native_cache_insert_success_events", self.counts["cache_insert_success"], "events", "QNIL", "counter_derived"),
            metric("native_compile_begin_events", self.counts["compile_begin"], "events", "QNIL", "counter_derived"),
            metric("native_compile_end_events", self.counts["compile_end"], "events", "QNIL", "counter_derived"),
            metric("native_compile_active_tasks", len(self._active_compile_tasks), "tasks", "QNIL", "counter_derived"),
            metric("native_compile_max_active_tasks", self._max_active_compile_tasks, "tasks", "QNIL", "counter_derived"),
            metric("native_resource_create_events", self.counts["resource_create"], "events", "QNIL", "counter_derived"),
            metric("native_resource_destroy_events", self.counts["resource_destroy"], "events", "QNIL", "counter_derived"),
            metric("native_resource_alloc_events", self.counts["resource_alloc"], "events", "QNIL", "counter_derived"),
            metric("native_resource_free_events", self.counts["resource_free"], "events", "QNIL", "counter_derived"),
            metric("native_resource_allocated_bytes_total", self._resource_allocated_bytes, "bytes", "QNIL", "counter_derived"),
            metric("native_resource_freed_bytes_total", self._resource_freed_bytes, "bytes", "QNIL", "counter_derived"),
            metric("native_resource_bind_events", self.counts["resource_bind"], "events", "QNIL", "counter_derived"),
            metric("native_dropped_events", self.last_dropped_events, "events", "QNIL", "counter_derived"),
        ]
        lookups = self.counts["cache_hits"] + self.counts["cache_misses"]
        if lookups:
            metrics.append(metric("native_cache_hit_rate", self.counts["cache_hits"] / lookups,
                                  "ratio", "QNIL", "counter_derived"))
        durations = [r["value0"] for r in accepted if r["event_type"] == "compile_end"]
        if durations:
            metrics.append(metric("native_compile_duration_mean_ms", sum(durations) / len(durations) / 1e6,
                                  "ms", "QNIL", "measured"))
        report = envelope(metrics, workload_state="NATIVE_RADV_OBSERVATION")
        qas06 = evaluate_native_telemetry(report)
        qas05_input = {"shader_compile_ms": sum(durations) / len(durations) / 1e6} if durations else {}
        aco = self.aco.evaluate(qas05_input)
        return {"accepted_events": len(accepted), "telemetry": report, "qas05_aco": aco,
                "qas06_native_decision": qas06,
                "protocol": {"duplicates": self.protocol.duplicates,
                             "sequence_gaps": self.protocol.gaps,
                             "malformed": self.protocol.malformed},
                "policy_application": "not_attempted_without_registered_native_transport"}


def main(argv: list[str] | None = None) -> int:
    """Consume protocol-v1 JSONL from a file or stdin and emit a QAS report."""
    import argparse
    import sys
    parser = argparse.ArgumentParser(description="Consume QNIL native event JSONL")
    parser.add_argument("input", nargs="?", help="JSONL path; stdin when omitted or '-' ")
    args = parser.parse_args(argv)
    if not args.input or args.input == "-":
        data = sys.stdin.buffer.read(MAX_MESSAGE_BYTES * 100000)
    else:
        with open(args.input, "rb") as stream:
            data = stream.read(MAX_MESSAGE_BYTES * 100000)
    bridge = NativeEventBridge()
    result = bridge.ingest_jsonl(data)
    json.dump(result, sys.stdout, sort_keys=True, indent=2)
    sys.stdout.write("\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
