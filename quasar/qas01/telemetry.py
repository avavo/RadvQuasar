"""Read-only Android/Linux telemetry discovery for QAS-01.

No sysfs writes, frequency changes, thermal overrides, or safety-limit changes.
Values are explicitly tagged as measured, estimated, or unavailable.
"""
from __future__ import annotations
import glob, json, os, re, subprocess, time
from pathlib import Path
from typing import Any

def _read(path: str) -> str | None:
    try:
        return Path(path).read_text(encoding="utf-8", errors="replace").strip()
    except (OSError, ValueError):
        return None

def _number(value: str | None) -> float | None:
    if value is None: return None
    m = re.search(r"-?\d+(?:\.\d+)?", value)
    return float(m.group(0)) if m else None

def _temperature_c(raw: float | None) -> float | None:
    if raw is None: return None
    # Linux thermal sysfs commonly reports millidegrees; accept Celsius too.
    return raw / 1000.0 if abs(raw) > 1000 else raw

def collect_thermal(root: str = "/sys/class/thermal") -> list[dict[str, Any]]:
    result=[]
    for zone in sorted(glob.glob(os.path.join(root, "thermal_zone*"))):
        temp=_temperature_c(_number(_read(os.path.join(zone,"temp"))))
        typ=_read(os.path.join(zone,"type")) or Path(zone).name
        if temp is not None:
            result.append({"source":zone,"type":typ,"temperature_c":temp,"quality":"measured"})
    return result

def collect_devfreq(root: str = "/sys/class/devfreq") -> list[dict[str, Any]]:
    result=[]
    for dev in sorted(glob.glob(os.path.join(root,"*"))):
        name=Path(dev).name
        cur=_number(_read(os.path.join(dev,"cur_freq")))
        avail=_read(os.path.join(dev,"available_frequencies"))
        maximum=_number(_read(os.path.join(dev,"max_freq")))
        minimum=_number(_read(os.path.join(dev,"min_freq")))
        if cur is not None or avail or maximum is not None or minimum is not None:
            result.append({"device":name,"current_hz":cur,
                "min_hz":minimum,"max_hz":maximum,
                "available_hz":[float(x) for x in re.findall(r"\d+(?:\.\d+)?",avail or "")],
                "quality":"measured"})
    return result

def collect_cpu_frequencies(root: str = "/sys/devices/system/cpu") -> list[dict[str, Any]]:
    result=[]
    for policy in sorted(glob.glob(os.path.join(root,"cpufreq/policy*"))):
        name=Path(policy).name
        cur=_number(_read(os.path.join(policy,"scaling_cur_freq")))
        minimum=_number(_read(os.path.join(policy,"cpuinfo_min_freq")))
        maximum=_number(_read(os.path.join(policy,"cpuinfo_max_freq")))
        available=_read(os.path.join(policy,"scaling_available_frequencies"))
        if cur is not None or minimum is not None or maximum is not None or available:
            result.append({"policy":name,"current_khz":cur,"min_khz":minimum,
                "max_khz":maximum,
                "available_khz":[float(x) for x in re.findall(r"\d+(?:\.\d+)?",available or "")],
                "quality":"measured"})
    return result

def collect_power_supply(root: str = "/sys/class/power_supply") -> list[dict[str, Any]]:
    result=[]
    for supply in sorted(glob.glob(os.path.join(root,"*"))):
        typ=_read(os.path.join(supply,"type"))
        if typ is None: continue
        entry={"name":Path(supply).name,"type":typ}
        for key in ("capacity","voltage_now","current_now","power_now","temp","status"):
            value=_read(os.path.join(supply,key))
            if value is not None: entry[key]=value
        # Current/voltage-derived power is an estimate, not a direct measurement.
        voltage=_number(entry.get("voltage_now")); current=_number(entry.get("current_now"))
        direct_power=_number(entry.get("power_now"))
        if direct_power is not None:
            entry["power_w_measured"] = abs(direct_power)/1_000_000
            entry["power_quality"]="measured"
        elif voltage is not None and current is not None:
            entry["power_w_estimated"]=abs(voltage*current)/1_000_000_000_000
            entry["power_quality"]="estimated"
        result.append(entry)
    return result

def collect_android_thermal_status() -> dict[str, Any]:
    try:
        p=subprocess.run(["dumpsys","thermalservice"],capture_output=True,text=True,timeout=2)
        if p.returncode == 0:
            return {"available":True,"quality":"measured","raw":p.stdout[:20000]}
    except (OSError, subprocess.TimeoutExpired):
        pass
    return {"available":False,"quality":"unavailable","reason":"dumpsys thermalservice unavailable"}

def snapshot(sys_root: str = "/sys", include_android_service: bool = True) -> dict[str, Any]:
    thermal_root=os.path.join(sys_root,"class/thermal")
    devfreq_root=os.path.join(sys_root,"class/devfreq")
    power_root=os.path.join(sys_root,"class/power_supply")
    cpu_root=os.path.join(sys_root,"devices/system/cpu")
    return {"schema":"quasar.qas01.telemetry","version":1,
        "timestamp_unix":time.time(),"platform":os.uname().sysname,
        "thermal_zones":collect_thermal(thermal_root),
        "devfreq":collect_devfreq(devfreq_root),
        "cpu_frequencies":collect_cpu_frequencies(cpu_root),
        "power_supplies":collect_power_supply(power_root),
        "android_thermal_service":collect_android_thermal_status() if include_android_service else
            {"available":False,"quality":"unavailable","reason":"not requested"},
        "policy":"read-only; no sysfs writes or thermal-control changes"}
