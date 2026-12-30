"""QAS-05 orchestration with conservative advisory-only decisions."""
from __future__ import annotations
from typing import Callable
from .analyzer import analyze_workload
from .telemetry import from_existing
from .profiler import PerformanceProfiler

class AdaptivePerformanceController:
    def __init__(self): self.profiler=PerformanceProfiler(); self._adapters={}; self._disabled=set()
    def register_adapter(self,name: str,callback: Callable):
        if not name or not callable(callback): raise ValueError("valid adapter required")
        self._adapters[name]=callback
    def disable_strategy(self,name: str): self._disabled.add(name)
    def enable_strategy(self,name: str): self._disabled.discard(name)
    def evaluate(self, metrics: dict, *, qas01=None,qas02=None,qas03=None,qas04=None) -> dict:
        analysis=analyze_workload(metrics)
        sources=from_existing(qas01,qas02,qas03,qas04)
        classification=analysis["classification"]["classification"]
        strategy={"GPU_BOUND":"profile_gpu_execution","MEMORY_BOUND":"reduce_transient_retention",
          "SHADER_BOUND":"reuse_validated_shader_artifacts","CPU_SUBMISSION_BOUND":"profile_submission_path",
          "TRANSFER_BOUND":"inspect_transfer_path","COMPUTE_HEAVY":"profile_compute_dispatch",
          "GRAPHICS_HEAVY":"profile_graphics_submission","MIXED_WORKLOAD":"conservative_mixed_profile"}.get(classification)
        proposal={"strategy":strategy,"automatic_change":False,"reason":"advisory proposal only; native RADV adapter not implied"} if strategy else None
        return {"schema":"quasar.qas05.controller","version":1,"analysis":analysis,"sources":sources,
          "proposal":proposal,"applied":False,"disabled_strategies":sorted(self._disabled),
          "integration":{"native_radv_workload_hooks":False,"native_qas04_memory_adapter":False,
             "qas02_native_cache_scheduler_hooks":False,"thermal_controls_modified":False}}
    def apply(self, proposal: dict, *, enabled: bool=False, thermal_state: str="unknown") -> dict:
        name=proposal.get("strategy") if proposal else None
        if not enabled: return {"applied":False,"reason":"explicit opt-in required"}
        if thermal_state!="normal": return {"applied":False,"reason":"thermal state is hot or unknown; fail-safe"}
        if not name or name in self._disabled: return {"applied":False,"reason":"strategy unavailable or disabled"}
        callback=self._adapters.get(name)
        if callback is None: return {"applied":False,"reason":"no verified compatible adapter registered"}
        try: return {"applied":True,"result":callback(proposal)}
        except Exception as exc: return {"applied":False,"reason":"adapter error: "+type(exc).__name__}
