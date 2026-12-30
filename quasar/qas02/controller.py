"""QAS-02 orchestration, explicitly separated from actual Mesa compiler hooks."""
from __future__ import annotations
import hashlib, time
from .analyzer import analyze_shader, analyze_nir_text
from .cache import ShaderCache
from .scheduler import CompilationScheduler
from .profiler import CompilationProfiler
from .aco_telemetry import load_records, summarize

class ShaderIntelligenceController:
    def __init__(self, cache_dir: str, *, max_workers: int=2, max_pending: int=128, thermal_limit_c: float=80.0, driver_version: str="unknown"):
        self.cache=ShaderCache(cache_dir); self.scheduler=CompilationScheduler(max_workers,max_pending,thermal_limit_c); self.profiler=CompilationProfiler(); self.driver_version=driver_version
    def inspect(self, shader: bytes, label: str="shader") -> dict: return analyze_shader(shader,label)
    def inspect_nir(self, dump: str, label: str="nir") -> dict: return analyze_nir_text(dump,label)
    def lookup(self, shader: bytes, compiler_key: str="") -> bytes|None: return self.cache.get(shader,compiler_key,self.driver_version)
    def store(self, shader: bytes, artifact: bytes, compiler_key: str="") -> str: return self.cache.put(shader,artifact,compiler_key,self.driver_version)
    def enqueue(self, shader: bytes, priority: int=0) -> bool:
        key=hashlib.sha256(shader).hexdigest(); return self.scheduler.submit(key,shader,priority)
    def ingest_aco_telemetry(self, path: str) -> dict:
        return summarize(load_records(path))
    def report(self) -> dict:
        return {"schema":"quasar.qas02.controller","version":1,"cache":self.cache.stats(),
                "scheduler":self.scheduler.stats(),"profiler":self.profiler.report(self.cache.stats()),
                "integration":{"qas01_thermal":"snapshot input supported by the host-side scheduler",
                               "radv_compile_admission":"native RADV/Xclipse gate has an independent QUASAR_SCHEDULER_COMPILE_JOBS cap; the Python CompilationScheduler is not invoked by RADV",
                               "native_artifact_cache":"RADV device-global vk_pipeline_cache persistence can be controlled with QUASAR_ARTIFACT_CACHE_DISK; QAS-02 JSON artifacts are not imported into RADV binaries",
                               "shader_transforms":"none; analysis-only","hardware_control":"no GPU queue, clock, residency or migration control"}}
