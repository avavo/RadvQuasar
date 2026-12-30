"""Safe recommendation profiles. This module never applies system settings."""
PROFILES={
 "Balanced":{"sampling_seconds":2.0,"intent":"balanced monitoring and conservative recommendations"},
 "Performance":{"sampling_seconds":1.0,"intent":"observe performance behavior without changing clocks or limits"},
 "Sustained":{"sampling_seconds":2.0,"intent":"prioritize long-session stability and observe thermal trends"},
 "Efficiency":{"sampling_seconds":5.0,"intent":"reduce monitoring overhead and emphasize energy telemetry"},
}
def recommend(profile: str, telemetry: dict) -> dict:
    if profile not in PROFILES: raise ValueError(f"unknown profile: {profile}")
    zones=telemetry.get("thermal_zones",[])
    temps=[x.get("temperature_c") for x in zones if isinstance(x.get("temperature_c"),(int,float))]
    return {"profile":profile,"settings":PROFILES[profile],"mode":"recommendation-only",
      "recommendations":["Keep Android/kernel thermal protections enabled.",
        "No frequency, voltage, power limit, or thermal setting was modified."],
      "observed_max_temperature_c":max(temps) if temps else None}
