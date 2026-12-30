"""QAS-04 coordinator for QAS-01 thermal and QAS-03 memory analysis."""
from __future__ import annotations

from typing import Callable
from .policy import evaluate_policy
from qas03.analyzer import analyze as analyze_qas03


class MemoryOptimizationController:
    def __init__(self, *, high_pressure_ratio: float = 0.85,
                 hot_temperature_c: float = 80.0):
        if not 0.0 < high_pressure_ratio <= 1.0:
            raise ValueError("high_pressure_ratio must be in (0, 1]")
        self.high_pressure_ratio = float(high_pressure_ratio)
        self.hot_temperature_c = float(hot_temperature_c)
        self._adapters: dict[str, Callable[[dict], dict | None]] = {}

    def register_adapter(self, name: str, callback: Callable[[dict], dict | None]) -> None:
        if not name or not callable(callback):
            raise ValueError("adapter name and callable callback are required")
        self._adapters[name] = callback

    def inspect(self, qas03_analysis: dict, *, thermal_snapshot: dict | None = None) -> dict:
        return evaluate_policy(
            qas03_analysis,
            thermal_snapshot=thermal_snapshot,
            high_pressure_ratio=self.high_pressure_ratio,
            hot_temperature_c=self.hot_temperature_c,
        )

    def inspect_samples(self, samples: list[dict], *, vram_budget_bytes: int | None = None,
                        gtt_budget_bytes: int | None = None,
                        thermal_snapshot: dict | None = None) -> dict:
        """Run the QAS-03 analyzer and immediately evaluate its QAS-04 policy."""
        analysis = analyze_qas03(
            samples,
            vram_budget_bytes=vram_budget_bytes,
            gtt_budget_bytes=gtt_budget_bytes,
            thermal_snapshot=thermal_snapshot,
        )
        return {"analysis": analysis, "policy": self.inspect(analysis, thermal_snapshot=thermal_snapshot)}

    def inspect_shader_intelligence(self, qas02_controller) -> dict:
        """Read QAS-02 controller status without altering its cache or scheduler."""
        report = qas02_controller.report()
        return {
            "schema": "quasar.qas04.qas02_bridge",
            "version": 1,
            "qas02_report": report,
            "integration_scope": "read-only host API bridge; no native RADV cache or queue hook is implied",
        }

    def apply(self, policy: dict, *, enabled: bool = False) -> dict:
        """Apply only proposals with explicitly registered adapters and opt-in."""
        result = {"enabled": bool(enabled), "applied": [], "skipped": []}
        if not enabled:
            result["reason"] = "explicit opt-in is required"
            return result
        signals = policy.get("signals", {})
        if signals.get("thermal_state") != "normal":
            result["reason"] = "thermal guard blocks adaptive changes"
            return result
        for proposal in policy.get("proposals", []):
            adapter_name = proposal.get("requires_adapter")
            callback = self._adapters.get(adapter_name) if adapter_name else None
            if callback is None:
                result["skipped"].append({
                    "proposal": proposal.get("id"),
                    "reason": "no compatible integration adapter registered",
                })
                continue
            try:
                adapter_result = callback(proposal)
            except Exception as exc:
                result["skipped"].append({
                    "proposal": proposal.get("id"),
                    "reason": f"adapter failed: {type(exc).__name__}",
                })
                continue
            result["applied"].append({
                "proposal": proposal.get("id"),
                "adapter": adapter_name,
                "result": adapter_result,
            })
        return result
