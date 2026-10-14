"""Copy the verified ZIP to Android and select the separate AdrenoTools build.
Copyright 2026 Quasar. SPDX-License-Identifier: MIT
"""
import hashlib
import argparse
import json
import re
import shlex
import subprocess
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "packages/quasar940-adrenotools/quasar4-throughput-20261012"
APP = "com.winlator.vanilla"
ADB = "C:/Users/usuario/Downloads/platform-tools/adb.exe"


def main():
    global OUT
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--revision", type=int, choices=(1, 2, 3, 4), default=1)
    args = parser.parse_args()
    if args.revision >= 2:
        OUT = ROOT / f"packages/quasar940-adrenotools/quasar4-throughput{args.revision}-20261012"
    def adb(*args):
        return subprocess.check_output([ADB, *args], timeout=30)
    def app_shell(command):
        return adb("shell", "run-as " + APP + " sh -c " + shlex.quote(command))
    if re.search(rb"wineserver|GhostOfTsushima[.]exe|RE2[.]exe|RDR2[.]exe|Cuphead[.]exe", adb("shell", "ps", "-A", "-o", "NAME"), re.I):
        raise ValueError("Game active; driver selection must wait")
    artifact = json.loads((OUT / "artifact.json").read_text(encoding="utf-8"))
    expected_status = {1: "GPU_PROBES_PASS_GAME_PENDING", 2: "GPU_CORE_PASS_BC_LOSSY_FAILURES_GAME_PENDING", 3: "RUNTIME_ADPF_PASS_GAME_PENDING", 4: "GPU_TARGETED_PASS_RUNTIME_PASS_GAME_PENDING"}[args.revision]
    tested = artifact.get("runtime_tested") if args.revision == 3 else artifact["gpu_tested"]
    if artifact["status"] != expected_status or not tested:
        raise ValueError("Missing validated final binary")
    zip_file = OUT / artifact["driver_zip"]
    if hashlib.sha256(zip_file.read_bytes()).hexdigest() != artifact["driver_zip_sha256"]:
        raise ValueError("Package changed")
    remote_zip = "/sdcard/Download/" + zip_file.name
    adb("push", str(zip_file), remote_zip)
    if adb("shell", "sha256sum", remote_zip).decode().split()[0] != artifact["driver_zip_sha256"]:
        raise ValueError("Phone ZIP hash mismatch")
    meta = json.loads((OUT / "meta.json").read_text())
    driver_name = meta["name"]
    if not re.fullmatch(r"[A-Za-z0-9 _-]+", driver_name):
        raise ValueError("Unsafe driver name")
    folder = "files/contents/adrenotools/" + driver_name
    # A separate folder keeps the prior selected driver available for rollback.
    app_shell("test ! -e " + shlex.quote(folder))
    temporary = folder + ".install-" + str(int(time.time()))
    app_shell("mkdir " + shlex.quote(temporary))
    for name in ("meta.json", "vulkan.quasar.so"):
        shared = "/data/local/tmp/quasar-throughput-install-" + name
        adb("push", str(OUT / name), shared)
        app_shell("cp " + shlex.quote(shared) + " " + shlex.quote(temporary + "/" + name))
        expected = hashlib.sha256((OUT / name).read_bytes()).hexdigest()
        actual = app_shell("sha256sum " + shlex.quote(temporary + "/" + name)).decode().split()[0]
        if actual != expected:
            raise ValueError("Installed file hash mismatch")
    app_shell("mv " + shlex.quote(temporary) + " " + shlex.quote(folder))
    config_path = "files/imagefs/home/xuser-1/.container"
    original = adb("exec-out", "run-as", APP, "cat", config_path)
    config = json.loads(original)
    if config.get("graphicsDriver") != "wrapper":
        raise ValueError("Unexpected container graphics driver")
    driver_config = config["graphicsDriverConfig"]
    values = driver_config.split(";")
    old = [x for x in values if x.startswith("version=")]
    if len(old) != 1:
        raise ValueError("Unexpected graphics config version count")
    config["graphicsDriverConfig"] = ";".join("version=" + driver_name if x.startswith("version=") else x for x in values)
    local = OUT / "container1-throughput.json"
    local.write_text(json.dumps(config, ensure_ascii=False, separators=(",", ":")) + "\n", encoding="utf-8")
    shared = "/data/local/tmp/quasar-throughput-container1.json"
    adb("push", str(local), shared)
    # Detect concurrent edits before backing up and replacing the config atomically.
    if adb("exec-out", "run-as", APP, "cat", config_path) != original:
        raise ValueError("Container edited concurrently")
    backup = config_path + ".quasar-before-throughput-" + str(int(time.time()))
    app_shell("cp " + shlex.quote(config_path) + " " + shlex.quote(backup))
    fresh = config_path + ".quasar-throughput-new"
    app_shell("cp " + shlex.quote(shared) + " " + shlex.quote(fresh))
    restored = json.loads(adb("exec-out", "run-as", APP, "cat", fresh))
    if restored != config:
        raise ValueError("Config copy failed")
    app_shell("mv " + shlex.quote(fresh) + " " + shlex.quote(config_path))
    record = {"status": "ZIP_COPIED_DRIVER_SELECTED", "container": 1,
        "previous_version": old[0][8:], "selected_version": driver_name, "phone_zip": remote_zip,
        "zip_sha256": artifact["driver_zip_sha256"], "driver_sha256": artifact["driver_sha256"],
        "container_backup": backup, "config_only_change": "graphicsDriverConfig.version",
        "game_fps_measured": False}
    (OUT / "phone-install.json").write_text(json.dumps(record, indent=2) + "\n", encoding="utf-8")
    # The user closed the game. Restart the manager to reload its driver/config inventory.
    activities = adb("shell", "cmd", "package", "resolve-activity", "--brief", APP).decode().splitlines()
    activity = next((line.strip() for line in activities if line.strip().startswith(APP + "/")), None)
    if not activity:
        raise ValueError("Driver selected; could not resolve the launcher activity")
    adb("shell", "am", "force-stop", APP)
    adb("shell", "am", "start", "-n", activity)
    print(f"phone_driver=SELECTED container=1 name={driver_name} zip={remote_zip}")
    print("old_driver=PRESERVED game_fps_measured=false")


if __name__ == "__main__":
    main()
