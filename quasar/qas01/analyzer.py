"""Thermal behavior analysis; never claims FPS or power absent measured inputs."""
from __future__ import annotations

def analyze(snapshot: dict, previous: dict | None = None) -> dict:
    zones=snapshot.get("thermal_zones",[])
    temps=[z["temperature_c"] for z in zones if isinstance(z.get("temperature_c"),(int,float))]
    devices=snapshot.get("devfreq",[])
    warnings=[]
    if not zones: warnings.append("No readable thermal zones were found.")
    if not devices: warnings.append("No readable devfreq devices were found.")
    drops=[]
    cpu_drops=[]
    if previous:
        old={d.get("device"):d.get("current_hz") for d in previous.get("devfreq",[])}
        for d in devices:
            before=old.get(d.get("device")); now=d.get("current_hz")
            if isinstance(before,(int,float)) and isinstance(now,(int,float)) and now < before:
                drops.append({"device":d.get("device"),"previous_hz":before,"current_hz":now,
                              "drop_ratio":(before-now)/before if before else None,
                              "interpretation":"frequency decreased; cause not established"})
        old_cpu={d.get("policy"):d.get("current_khz") for d in previous.get("cpu_frequencies",[])}
        for d in snapshot.get("cpu_frequencies",[]):
            before=old_cpu.get(d.get("policy")); now=d.get("current_khz")
            if isinstance(before,(int,float)) and isinstance(now,(int,float)) and now < before:
                cpu_drops.append({"policy":d.get("policy"),"previous_khz":before,"current_khz":now,
                                  "interpretation":"frequency decreased; cause not established"})
    return {"schema":"quasar.qas01.analysis","version":1,
        "max_temperature_c":max(temps) if temps else None,
        "mean_temperature_c":sum(temps)/len(temps) if temps else None,
        "thermal_zone_count":len(zones),"devfreq_device_count":len(devices),
        "observed_frequency_decreases":drops,"observed_cpu_frequency_decreases":cpu_drops,"warnings":warnings,
        "throttling_status":"not-determined",
        "fps_status":"not-measured",
        "power_status":"measured-or-estimated-only-see-telemetry",
        "note":"A frequency decrease alone does not prove thermal throttling; correlate with kernel/thermal status and workload."}
