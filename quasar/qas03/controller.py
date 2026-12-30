"""QAS-03 orchestration over RADV counter samples and QAS-01 telemetry."""
from __future__ import annotations
from .analyzer import analyze
from .telemetry import load_samples


class MemoryBandwidthController:
    def __init__(self, *, vram_budget_bytes: int | None = None, gtt_budget_bytes: int | None = None):
        self.vram_budget_bytes = vram_budget_bytes
        self.gtt_budget_bytes = gtt_budget_bytes

    def inspect_log(self, path: str, *, thermal_snapshot: dict | None = None) -> dict:
        samples = load_samples(path)
        return analyze(samples, vram_budget_bytes=self.vram_budget_bytes,
                       gtt_budget_bytes=self.gtt_budget_bytes, thermal_snapshot=thermal_snapshot)

    def inspect_samples(self, samples: list[dict], *, thermal_snapshot: dict | None = None) -> dict:
        return analyze(samples, vram_budget_bytes=self.vram_budget_bytes,
                       gtt_budget_bytes=self.gtt_budget_bytes, thermal_snapshot=thermal_snapshot)
