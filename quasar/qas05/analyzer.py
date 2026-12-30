"""Evidence-weighted workload classification; never infer unavailable GPU counters."""
from __future__ import annotations
from typing import Any

CLASSES=("GPU_BOUND","MEMORY_BOUND","SHADER_BOUND","CPU_SUBMISSION_BOUND","TRANSFER_BOUND","COMPUTE_HEAVY","GRAPHICS_HEAVY","MIXED_WORKLOAD")

def _num(d: dict, key: str):
    v=d.get(key)
    return float(v) if isinstance(v,(int,float)) and not isinstance(v,bool) and v >= 0 else None

def classify_workload(metrics: dict[str, Any], *, min_confidence: float = 0.60) -> dict:
    """Input keys are documented measurements, not guesses. Thresholds require multi-signal evidence."""
    if not 0 < min_confidence <= 1: raise ValueError("min_confidence must be in (0,1]")
    evidence=[]
    def add(label, reason, confidence): evidence.append({"class":label,"reason":reason,"confidence":confidence})
    gpu=_num(metrics,"gpu_busy_pct"); cpu=_num(metrics,"cpu_submit_ms"); gpu_ms=_num(metrics,"gpu_execution_ms")
    mem=_num(metrics,"memory_pressure_ratio"); moved=_num(metrics,"bytes_moved_per_second")
    shader=_num(metrics,"shader_compile_ms"); transfers=_num(metrics,"transfer_bytes_per_second")
    dispatch=_num(metrics,"compute_dispatches"); draws=_num(metrics,"draw_calls")
    # Each classification requires corroborating signals; a single high counter is insufficient.
    if gpu is not None and gpu >= 90 and gpu_ms is not None and gpu_ms > 0:
        add("GPU_BOUND","high measured GPU busy with measured GPU execution time",0.78)
    if mem is not None and mem >= .85 and moved is not None and moved > 0:
        add("MEMORY_BOUND","high heap pressure corroborated by nonzero counter-derived traffic",0.82)
    if shader is not None and shader > 0 and _num(metrics,"pipeline_wait_ms") is not None and _num(metrics,"pipeline_wait_ms") >= shader*.5:
        add("SHADER_BOUND","shader compilation time corroborated by pipeline wait time",0.78)
    if cpu is not None and gpu_ms is not None and cpu >= gpu_ms*1.5:
        add("CPU_SUBMISSION_BOUND","CPU submission duration materially exceeds measured GPU execution",0.75)
    if transfers is not None and moved is not None and transfers > 0 and moved > 0 and transfers >= moved*.7:
        add("TRANSFER_BOUND","transfer throughput is corroborated by device-wide bytes-moved counter",0.68)
    if dispatch is not None and draws is not None and dispatch > draws*2 and dispatch >= 10:
        add("COMPUTE_HEAVY","compute dispatch count dominates draw-call count",0.65)
    if draws is not None and dispatch is not None and draws > dispatch*2 and draws >= 10:
        add("GRAPHICS_HEAVY","draw-call count dominates compute dispatch count",0.65)
    strong=[e for e in evidence if e["confidence"] >= min_confidence]
    if len(strong)>1:
        result={"classification":"MIXED_WORKLOAD","confidence":min(0.9,sum(e["confidence"] for e in strong)/len(strong)),
                "evidence":strong}
    elif len(strong)==1:
        result={"classification":strong[0]["class"],"confidence":strong[0]["confidence"],"evidence":strong}
    else:
        result={"classification":"UNKNOWN","confidence":0.0,"evidence":evidence}
    result["available_signals"]=sorted(k for k,v in metrics.items() if isinstance(v,(int,float)) and not isinstance(v,bool))
    result["limitations"]=["No hardware counters are synthesized.","Classification is advisory and requires corroborating inputs."]
    return result

def analyze_workload(metrics: dict[str,Any]) -> dict:
    classification=classify_workload(metrics)
    return {"schema":"quasar.qas05.workload_analysis","version":1,"classification":classification,
            "bottlenecks":identify_bottlenecks(metrics,classification)}

def identify_bottlenecks(metrics: dict, classification: dict | None = None) -> list[dict]:
    c=classification or classify_workload(metrics); out=[]
    if c["classification"]=="UNKNOWN": return [{"type":"UNKNOWN","confidence":0.0,"reason":"insufficient corroborating telemetry"}]
    for e in c.get("evidence",[]):
        out.append({"type":e["class"],"confidence":e["confidence"],"reason":e["reason"],"causality":"not_proven"})
    return out
