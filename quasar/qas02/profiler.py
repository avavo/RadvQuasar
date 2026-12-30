"""Constant-memory compile and queue metrics accumulator."""
from __future__ import annotations
import threading

class CompilationProfiler:
    def __init__(self):
        self._lock=threading.Lock(); self._shaders=0; self._elapsed_sum=0.0; self._elapsed_max=0.0
        self._failures=0; self._recompiles=0; self._cpu_seconds=0.0
        self._queue_count=0; self._queue_sum=0.0; self._queue_max=0.0
    def record(self, elapsed_seconds: float, *, success: bool=True, recompile: bool=False, cpu_seconds: float|None=None, queue_latency_seconds: float|None=None):
        elapsed=max(0.0,float(elapsed_seconds))
        with self._lock:
            self._shaders+=1; self._elapsed_sum+=elapsed; self._elapsed_max=max(self._elapsed_max,elapsed)
            self._failures+=not success; self._recompiles+=bool(recompile)
            if cpu_seconds is not None: self._cpu_seconds+=max(0.0,float(cpu_seconds))
            if queue_latency_seconds is not None:
                q=max(0.0,float(queue_latency_seconds)); self._queue_count+=1; self._queue_sum+=q; self._queue_max=max(self._queue_max,q)
    def report(self, cache_stats: dict|None=None) -> dict:
        with self._lock:
            n=self._shaders; qn=self._queue_count
            return {"schema":"quasar.qas02.profiler","version":1,"shaders_processed":n,
                    "compile_time_mean_ms":self._elapsed_sum*1000/n if n else 0.0,"compile_time_max_ms":self._elapsed_max*1000,
                    "compile_failures":self._failures,"recompilations":self._recompiles,
                    "cpu_time_seconds_recorded":self._cpu_seconds,"queue_latency_mean_ms":self._queue_sum*1000/qn if qn else 0.0,
                    "queue_latency_max_ms":self._queue_max*1000,"cache":cache_stats or {"hits":0,"misses":0}}
