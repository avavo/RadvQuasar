"""Summarize scoped Cuphead/GTA logcat launches without publishing full ENV."""
import argparse
import datetime
import hashlib
import json
import re
from pathlib import Path

LINE = re.compile(r"^(\d\d-\d\d \d\d:\d\d:\d\d\.\d{3})\s+(\d+)\s+\d+\s+[VDIWEF]\s+.*?:\s?(.*)$")
GAME = re.compile(r"\binfo:\s+Game:\s*(Cuphead\.exe|gta_sa\.exe)\s*$", re.I)
ENV = {
    "WRAPPER_RESOURCE_TYPE": r"auto|opaque|dmabuf|ahb",
    "WRAPPER_EMULATE_BCN": r"\d+",
    "DXVK_LOG_LEVEL": r"none|error|warn|info|debug",
}


def elapsed(start, end):
    # Logcat omits the year. Use a leap year so February 29 remains valid.
    fmt = "%Y-%m-%d %H:%M:%S.%f"
    first = datetime.datetime.strptime("2000-" + start, fmt)
    last = datetime.datetime.strptime("2000-" + end, fmt)
    delta = last - first
    if delta < -datetime.timedelta(days=180):
        delta += datetime.timedelta(days=366)
    return round(delta.total_seconds(), 3)


def summarize(path):
    sessions = []
    current = {}
    context = {}
    crashes = []
    with path.open(encoding="utf-8-sig", errors="replace") as stream:
        for number, line in enumerate(stream, 1):
            match = LINE.match(line)
            if not match:
                continue
            timestamp, pid, body = match.groups()
            pid = int(pid)
            metadata = context.setdefault(pid, {"env_whitelist": {}})
            for key, value_pattern in ENV.items():
                value = re.search(rf"\b{key}\s*[=:]\s*({value_pattern})(?=[,\s}}\]]|$)", body, re.I)
                if value:
                    metadata["env_whitelist"][key] = value.group(1)
            proton = re.search(r"/contents/Proton/([A-Za-z0-9_.+-]+)/bin/wine\b", body)
            if proton:
                metadata["proton"] = proton.group(1)
            package = re.search(r"/adrenotools/(Quasar-[A-Za-z0-9_.+-]+)/vulkan\.quasar\.so\b", body)
            if package:
                metadata["custom_package_seen"] = package.group(1)
            if "FATAL EXCEPTION:" in body:
                crashes.append({"time": timestamp, "pid": pid, "type": "JAVA_APP_EXCEPTION", "line": number})
            signal = re.search(r"Fatal signal (\d+) \((SIG[A-Z]+)\)", body)
            if signal:
                crashes.append({"time": timestamp, "pid": pid, "type": signal.group(2), "line": number})
            if re.search(r"Env Vars|ENV:|Environment", body, re.I):
                continue
            game = GAME.search(body)
            if game:
                session = {"game": game.group(1), "host_pid": pid, "start": timestamp, "start_line": number,
                           "proton": metadata.get("proton"), "custom_package_seen": metadata.get("custom_package_seen"),
                           "env_whitelist": metadata["env_whitelist"].copy(), "device": None, "backend": "UNKNOWN",
                           "device_loss_count": 0, "first_device_loss": None, "last_device_reset": None,
                           "first_surface_loss": None, "last_seen": timestamp}
                sessions.append(session)
                current[pid] = session
            session = current.get(pid)
            if session is None:
                continue
            session["last_seen"] = timestamp
            version = re.search(r"\binfo:\s+DXVK:\s*(v[0-9][A-Za-z0-9_.+-]*)\s*$", body)
            if version:
                session["dxvk"] = version.group(1)
            device = re.search(r"\binfo:\s+Device\s*:\s*(Wrapper\((?:Quasar|Samsung)[^\r\n]*\))\s*$", body)
            if device:
                session["device"] = device.group(1)
                session["backend"] = "QUASAR" if "Wrapper(Quasar" in device.group(1) else "SAMSUNG"
                session["device_line"] = number
            feature = re.search(r"Using feature level (D3D_FEATURE_LEVEL_[0-9_]+)", body)
            if feature:
                session["feature_level"] = feature.group(1)
            if re.search(r"\binfo:\s+Device reset\s*$", body) and session["first_device_loss"] is None:
                session["last_device_reset"] = {"time": timestamp, "line": number}
            if "VK_ERROR_DEVICE_LOST" in body:
                session["device_loss_count"] += 1
                if session["first_device_loss"] is None:
                    session["first_device_loss"] = {"time": timestamp, "line": number}
            if "VK_ERROR_SURFACE_LOST_KHR" in body and session["first_surface_loss"] is None:
                session["first_surface_loss"] = {"time": timestamp, "line": number}
    for session in sessions:
        failure = session["first_device_loss"]
        session["status"] = "DEVICE_LOST" if failure else "NO_DEVICE_LOSS_OBSERVED"
        session["observed_seconds"] = elapsed(session["start"], session["last_seen"])
        if failure:
            session["start_to_loss_seconds"] = elapsed(session["start"], failure["time"])
            reset = session["last_device_reset"]
            if reset:
                session["reset_to_loss_seconds"] = elapsed(reset["time"], failure["time"])
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return {"source_file": path.name, "source_sha256": digest.hexdigest(), "sessions": sessions,
            "other_app_crashes": crashes,
            "scope": "DXVK adapter identity, observed errors and time windows only; no FPS, root cause or stability PASS inferred."}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    report = summarize(args.log)
    args.output.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    for session in report["sessions"]:
        print(f"{session['game']} pid={session['host_pid']} backend={session['backend']} status={session['status']} dxvk={session.get('dxvk')}")


if __name__ == "__main__":
    main()
