"""Unified, provenance-preserving telemetry envelope for QAS-01..05."""
from __future__ import annotations
import time
from typing import Any

SCHEMA = "quasar.qas05.telemetry"
VALID_QUALITY = {"measured", "counter_derived", "estimated", "inferred", "unavailable"}

def metric(name: str, value: float | int | None, unit: str, source: str,
           quality: str = "measured", interval_ms: float | None = None,
           confidence: float | None = None) -> dict[str, Any]:
    if quality not in VALID_QUALITY: raise ValueError("invalid metric quality")
    if not name or not unit or not source: raise ValueError("name, unit and source are required")
    if value is not None and (isinstance(value, bool) or not isinstance(value, (int, float))):
        raise TypeError("metric value must be numeric or None")
    if interval_ms is not None and interval_ms < 0: raise ValueError("interval_ms must be non-negative")
    if confidence is not None and not 0 <= confidence <= 1: raise ValueError("confidence must be in [0,1]")
    return {"name":name,"value":value,"unit":unit,"source":source,"quality":quality,
            "interval_ms":interval_ms,"confidence":confidence,"timestamp_unix":time.time()}

def envelope(metrics: list[dict], *, workload_state: str = "UNKNOWN", timestamp_unix: float | None = None) -> dict:
    seen=set()
    for item in metrics:
        required={"name","value","unit","source","quality","interval_ms","confidence","timestamp_unix"}
        if not isinstance(item,dict) or not required.issubset(item): raise ValueError("malformed metric")
        if item["quality"] not in VALID_QUALITY: raise ValueError("invalid metric quality")
        key=(item["name"],item["source"],item["timestamp_unix"])
        if key in seen: raise ValueError("duplicate metric")
        seen.add(key)
    return {"schema":SCHEMA,"version":1,"timestamp_unix":time.time() if timestamp_unix is None else timestamp_unix,
            "workload_state":workload_state,"metrics":list(metrics),
            "policy":"optional low-overhead host telemetry; unavailable sources remain explicit"}

def from_existing(qas01=None, qas02=None, qas03=None, qas04=None) -> dict:
    """Preserve subsystem reports as opaque provenance; do not fabricate missing metrics."""
    sources={"qas01":qas01,"qas02":qas02,"qas03":qas03,"qas04":qas04}
    available=[k for k,v in sources.items() if v is not None]
    return {"schema":"quasar.qas05.unified_sources","version":1,"timestamp_unix":time.time(),
            "sources":sources,"available_sources":available,"missing_sources":[k for k,v in sources.items() if v is None]}
