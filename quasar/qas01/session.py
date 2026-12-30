"""Bounded QAS-01 session sampler. It records telemetry and never gates on temperature/battery."""
from __future__ import annotations
import time
from .telemetry import snapshot
from .analyzer import analyze

def collect_session(samples: int=1, interval_seconds: float=2.0,
                    provider=snapshot, sleeper=time.sleep, **provider_kwargs) -> dict:
    if samples < 1 or samples > 10000: raise ValueError("samples must be between 1 and 10000")
    if interval_seconds < 0 or interval_seconds > 3600: raise ValueError("interval_seconds must be between 0 and 3600")
    records=[]
    analyses=[]
    previous=None
    for index in range(samples):
        item=provider(**provider_kwargs)
        records.append({"index":index,"telemetry":item})
        analyses.append(analyze(item,previous))
        previous=item
        if index+1 < samples and interval_seconds:
            sleeper(interval_seconds)
    temperatures=[z.get("temperature_c") for r in records
        for z in r["telemetry"].get("thermal_zones",[])
        if isinstance(z.get("temperature_c"),(int,float))]
    return {"schema":"quasar.qas01.session","version":1,"sample_count":len(records),
        "interval_seconds":interval_seconds,"records":records,"analyses":analyses,
        "temperature_range_c":{"min":min(temperatures),"max":max(temperatures)} if temperatures else None,
        "sampling_policy":"continues for the requested sample count; no thermal or battery auto-stop"}
