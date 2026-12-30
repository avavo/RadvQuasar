"""Comparison harness for supplied real measurements; does not synthesize benchmark gains."""
from __future__ import annotations
import statistics, time

class PerformanceProfiler:
    def __init__(self): self._runs={}
    def record(self, mode: str, *, frame_times_ms: list[float] | None = None, metrics: dict | None = None):
        if mode not in {"baseline","telemetry_only","adaptive"}: raise ValueError("unknown profile mode")
        vals=list(frame_times_ms or [])
        if any(not isinstance(x,(int,float)) or isinstance(x,bool) or x <= 0 for x in vals): raise ValueError("frame times must be positive numbers")
        entry={"timestamp_unix":time.time(),"frame_times_ms":vals,"metrics":dict(metrics or {})}
        self._runs.setdefault(mode,[]).append(entry); return entry
    def report(self):
        out={}
        for mode,runs in self._runs.items():
            frames=[x for r in runs for x in r["frame_times_ms"]]
            out[mode]={"run_count":len(runs),"frame_sample_count":len(frames),
                "mean_frame_time_ms":statistics.fmean(frames) if frames else None,
                "median_frame_time_ms":statistics.median(frames) if frames else None,
                "p95_frame_time_ms":sorted(frames)[min(len(frames)-1,int((len(frames)-1)*.95))] if frames else None,
                "source":"caller-supplied measurements"}
        return {"schema":"quasar.qas05.profiler","version":1,"modes":out,
                "comparison_status":"insufficient_modes" if len(out)<3 else "descriptive_only_no_causal_attribution"}
