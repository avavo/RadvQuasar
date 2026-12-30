"""Evidence-preserving adaptive feedback orchestration for QAS-07 Round13.

The engine reuses QAS-05 ACO output and QAS-06 fail-closed evaluation. Native
QNIL module controls are explicit, owner-backed capabilities; ACO strategy
labels are never silently translated into policy commands.
"""
from __future__ import annotations

import time
import uuid
from collections import deque
from dataclasses import dataclass
from typing import Any, Callable


@dataclass(frozen=True)
class PolicyCapability:
    policy_id: str
    owner: str
    api: str
    scope: str
    minimum: float
    maximum: float
    reversible: bool
    apply: Callable[[Any], dict[str, Any]]
    readback: Callable[[], Any]
    rollback: Callable[[Any], dict[str, Any]] | None = None
    verified_native_owner: bool = False


class PolicyCapabilityRegistry:
    """Only explicitly verified native-owner capabilities can be registered."""
    def __init__(self) -> None:
        self._items: dict[str, PolicyCapability] = {}

    def register(self, capability: PolicyCapability) -> None:
        if not capability.policy_id or not capability.owner or not capability.api:
            raise ValueError("policy identity, owner and API are required")
        if capability.minimum > capability.maximum:
            raise ValueError("invalid policy range")
        if not capability.verified_native_owner:
            raise ValueError("native policy owner verification is required")
        if not callable(capability.apply) or not callable(capability.readback):
            raise ValueError("apply and readback callbacks are required")
        self._items[capability.policy_id] = capability

    def get(self, policy_id: str) -> PolicyCapability | None:
        return self._items.get(policy_id)

    def supported(self) -> tuple[str, ...]:
        return tuple(sorted(self._items))


class AdaptiveStabilityController:
    """Bounded decision gate with minimum samples, hysteresis and cooldown."""
    def __init__(self, *, min_observations: int = 3, cooldown_seconds: float = 5.0,
                 history_limit: int = 128) -> None:
        if min_observations < 1 or cooldown_seconds < 0 or history_limit < 1:
            raise ValueError("invalid stability configuration")
        self.min_observations = min_observations
        self.cooldown_seconds = cooldown_seconds
        self.history: deque[tuple[str, float]] = deque(maxlen=history_limit)
        self.last_decision: dict[str, float] = {}

    def evaluate(self, policy_id: str, value: Any, *, now: float | None = None) -> dict[str, Any]:
        now = time.time() if now is None else now
        signature = f"{policy_id}:{value!r}"
        self.history.append((signature, now))
        same = sum(1 for item, _ in self.history if item == signature)
        last = self.last_decision.get(policy_id)
        if same < self.min_observations:
            return {"eligible": False, "reason": "minimum_observation_window_not_met", "observations": same}
        if last is not None and now - last < self.cooldown_seconds:
            return {"eligible": False, "reason": "cooldown_active", "observations": same}
        # Hysteresis: the same candidate must dominate the retained window.
        if same * 2 <= len(self.history):
            return {"eligible": False, "reason": "hysteresis_not_satisfied", "observations": same}
        self.last_decision[policy_id] = now
        return {"eligible": True, "reason": "stable_observation_window", "observations": same}


class AdaptiveFeedbackEngine:
    """Connect real received QNIL events to ACO decisions without false APPLIED."""
    def __init__(self, bridge: Any, registry: PolicyCapabilityRegistry | None = None,
                 stability: AdaptiveStabilityController | None = None) -> None:
        self.bridge = bridge
        self.registry = registry or PolicyCapabilityRegistry()
        self.stability = stability or AdaptiveStabilityController()
        self.decisions: deque[dict[str, Any]] = deque(maxlen=4096)
        self.confirmations: deque[dict[str, Any]] = deque(maxlen=4096)

    @staticmethod
    def _metric_index(report: dict[str, Any]) -> dict[str, dict[str, Any]]:
        return {m["name"]: m for m in report.get("metrics", [])
                if isinstance(m, dict) and isinstance(m.get("name"), str)}

    def process_jsonl(self, data: str | bytes, *, now: float | None = None) -> dict[str, Any]:
        now = time.time() if now is None else now
        result = self.bridge.ingest_jsonl(data)
        metrics = self._metric_index(result["telemetry"])
        aco = result.get("qas05_aco", {})
        proposal = aco.get("proposal") if isinstance(aco, dict) else None
        decision_id = uuid.uuid4().hex
        recommendation = proposal.get("strategy") if isinstance(proposal, dict) else None
        # Existing ACO strategy names are advisory categories, not native policy IDs.
        decision = {
            "decision_id": decision_id,
            "timestamp_unix": now,
            "device_id": self._last_identity("device_id"),
            "session_id": self._last_identity("session_id"),
            "subsystem": "QAS05_ACO",
            "metrics": [{"name": name, "value": item.get("value"),
                         "unit": item.get("unit"), "quality": item.get("quality"),
                         "source": item.get("source")}
                        for name, item in sorted(metrics.items())],
            "condition": (aco.get("analysis", {}).get("classification", {}).get("classification", "UNKNOWN")
                          if isinstance(aco, dict) else "UNKNOWN"),
            "policy_id": recommendation,
            "previous_value": None,
            "requested_value": None,
            "result": "RECOMMENDATION" if recommendation else "OBSERVATION",
            "justification": (proposal.get("reason") if isinstance(proposal, dict)
                              else "insufficient measured telemetry for an ACO proposal"),
            "application_evidence": None,
            "missing_metrics": [name for name in (
                "gpu_busy_pct", "gpu_execution_ms", "vram_usage_bytes", "gtt_usage_bytes",
                "thermal_temperature_c") if name not in metrics],
        }
        # No native policy mapping is inferred from an ACO strategy label.
        if recommendation and self.registry.get(recommendation) is None:
            decision["result"] = "UNSUPPORTED"
            decision["justification"] += "; no verified native policy capability is registered"
        self.decisions.append(decision)
        return {"feedback_schema": "quasar.qas07.feedback", "version": 1,
                "accepted_events": result.get("accepted_events", 0),
                "telemetry": result.get("telemetry"), "aco": aco,
                "native_decision": result.get("qas06_native_decision"),
                "decision": decision,
                "loop_state": "OBSERVATION_ONLY" if decision["result"] in {"OBSERVATION", "UNSUPPORTED"}
                             else "RECOMMENDATION_ONLY",
                "closed_loop": False,
                "reason": "ACO strategy labels are not native policy IDs; an explicit supported policy binding is required before control."}

    def _last_identity(self, field: str) -> int | None:
        if not self.bridge.events:
            return None
        return int(self.bridge.events[-1].get(field, 0))

    def apply_verified(self, policy_id: str, value: Any, *, decision_id: str,
                       now: float | None = None) -> dict[str, Any]:
        """Apply only a registered native-owner capability, then independently read back."""
        cap = self.registry.get(policy_id)
        if cap is None:
            return {"result": "UNSUPPORTED", "applied": False, "reason": "no verified native policy capability"}
        if isinstance(value, bool) or not isinstance(value, (int, float)) or not cap.minimum <= value <= cap.maximum:
            return {"result": "UNSUPPORTED", "applied": False, "reason": "value outside verified policy range"}
        stable = self.stability.evaluate(policy_id, value, now=now)
        if not stable["eligible"]:
            return {"result": "RECOMMENDATION", "applied": False, "stability": stable}
        before = cap.readback()
        ack = cap.apply(value)
        if not isinstance(ack, dict) or ack.get("applied") is not True:
            return {"result": "UNSUPPORTED", "applied": False, "previous_value": before,
                    "ack": ack, "reason": "native owner did not confirm application"}
        confirmed = cap.readback()
        if confirmed != value:
            rollback = cap.rollback(before) if cap.reversible and cap.rollback else None
            return {"result": "UNSUPPORTED", "applied": False, "previous_value": before,
                    "requested_value": value, "confirmed_value": confirmed, "rollback": rollback,
                    "reason": "independent read-back did not match requested value"}
        return {"result": "APPLIED", "applied": True, "decision_id": decision_id,
                "policy_id": policy_id, "previous_value": before, "requested_value": value,
                "confirmed_value": confirmed, "ack": ack, "timestamp_unix": time.time() if now is None else now}
    def apply_native_policy(self, policy_id: str, value: bool, *, decision_id: str,
                            now: float | None = None) -> dict[str, Any]:
        """Apply an explicit QNIL module policy and independently query its owner state."""
        if not isinstance(value, bool):
            return {"result": "UNSUPPORTED", "applied": False, "reason": "QNIL module policy requires a boolean value"}
        stable = self.stability.evaluate(policy_id, value, now=now)
        if not stable["eligible"]:
            return {"result": "RECOMMENDATION", "applied": False, "stability": stable}
        try:
            before = self.bridge.policy_adapter.readback(policy_id)
        except Exception as exc:
            return {"result": "UNSUPPORTED", "applied": False,
                    "reason": f"native owner read-back unavailable: {type(exc).__name__}"}
        ack = self.bridge.policy_adapter.apply(policy_id, value)
        if ack.get("applied") is not True or ack.get("action") != "APPLIED":
            return {"result": "FAILED", "applied": False, "previous_value": before.get("current_value"),
                    "ack": ack, "reason": "native owner did not confirm application"}
        try:
            after = self.bridge.policy_adapter.readback(policy_id)
        except Exception as exc:
            return {"result": "APPLIED", "applied": True, "verified": False,
                    "reason": f"independent state query failed: {type(exc).__name__}", "ack": ack}
        verified = after.get("current_value") is value
        rollback = None
        if not verified and isinstance(before.get("current_value"), bool):
            request_id = ack.get("evidence", {}).get("request_id")
            try:
                rollback_ack = self.bridge.policy_adapter.apply(
                    policy_id, before["current_value"], rollback_of=request_id)
                rollback_state = self.bridge.policy_adapter.readback(policy_id)
                rollback = {"ack": rollback_ack, "readback": rollback_state,
                            "verified": rollback_state.get("current_value") is before["current_value"]}
            except Exception as exc:
                rollback = {"verified": False, "error": type(exc).__name__}
        record = {"request_id": ack.get("evidence", {}).get("request_id"),
                  "decision_id": decision_id, "policy_id": policy_id,
                  "previous_value": before.get("current_value"), "requested_value": value,
                  "applied_value": ack.get("evidence", {}).get("current_value"),
                  "confirmed_value": after.get("current_value"),
                  "generation": after.get("generation"), "timestamp_unix": time.time() if now is None else now,
                  "result": "VERIFIED" if verified else "FAILED",
                  "rollback": rollback,
                  "evidence": {"ack": ack, "independent_readback": after}}
        self.confirmations.append(record)
        for decision in reversed(self.decisions):
            if decision.get("decision_id") == decision_id:
                decision["previous_value"] = record["previous_value"]
                decision["requested_value"] = value
                decision["application_evidence"] = record["evidence"]
                decision["result"] = record["result"]
                break
        return {"result": record["result"], "applied": True, "verified": verified,
                "transaction": record}
