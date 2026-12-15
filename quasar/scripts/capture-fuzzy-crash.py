"""Capture Android logs and memory evidence while the user reproduces a crash."""
import argparse
import json
from pathlib import Path
import re
import shutil
import subprocess
import time


def parse_meminfo(text):
    return {key: int(value) for key, value in re.findall(
        r"^(MemTotal|MemAvailable|SwapTotal|SwapFree|CmaTotal|CmaFree):\s+(\d+) kB",
        text, re.MULTILINE)}


def read_command(adb, *args):
    try:
        result = subprocess.run([*adb, *args], capture_output=True, timeout=20)
        return {"exit_code": result.returncode, "stdout": result.stdout.decode(errors="replace"),
                "stderr": result.stderr.decode(errors="replace")}
    except (OSError, subprocess.TimeoutExpired) as error:
        return {"exit_code": None, "stdout": "", "stderr": str(error)}


def save_log_snapshot(adb, output, name, *args):
    """Save logcat output and errors separately, including partial output on timeout."""
    with (output / (name + ".txt")).open("wb") as log, (output / (name + "-stderr.txt")).open("wb") as errors:
        try:
            result = subprocess.run([*adb, "logcat", *args], stdout=log, stderr=errors, timeout=30)
            return {"exit_code": result.returncode}
        except (OSError, subprocess.TimeoutExpired) as error:
            return {"exit_code": None, "error": str(error)}


def collect_context(adb, app):
    return {
        "app": app,
        "exit_info": read_command(adb, "shell", "dumpsys", "activity", "exit-info", app),
        "app_memory": read_command(adb, "shell", "dumpsys", "meminfo", app),
        "package": read_command(adb, "shell", "dumpsys", "package", app),
        "crash_buffer": read_command(adb, "logcat", "-b", "crash", "-t", "500", "-v", "threadtime"),
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--adb", default=shutil.which("adb") or "adb")
    parser.add_argument("--serial")
    parser.add_argument("--app", default="com.thegwchr.fuzzy")
    parser.add_argument("--seconds", type=int, default=120)
    parser.add_argument("--snapshot", action="store_true", help="Save existing log buffers without reproducing the crash")
    parser.add_argument("--output", type=Path, required=True, help="New local output directory")
    args = parser.parse_args()
    if not re.fullmatch(r"[A-Za-z0-9_]+(?:\.[A-Za-z0-9_]+)+", args.app):
        parser.error("Invalid Android package name")
    if not 1 <= args.seconds <= 3600:
        parser.error("--seconds must be between 1 and 3600")
    adb = [args.adb] + (["-s", args.serial] if args.serial else [])
    state = read_command(adb, "get-state")
    if state["exit_code"] != 0 or state["stdout"].strip() != "device":
        parser.error("ADB device unavailable or unauthorized: " + state["stderr"].strip())
    args.output.mkdir(parents=True, exist_ok=False)
    if args.snapshot:
        snapshots = {
            "crash": save_log_snapshot(adb, args.output, "crash", "-b", "crash", "-d", "-v", "threadtime"),
            "recent": save_log_snapshot(adb, args.output, "recent", "-b", "main", "-b", "system", "-b", "crash",
                                        "-t", "6000", "-v", "threadtime"),
        }
        context = collect_context(adb, args.app)
        context["snapshots"] = snapshots
        (args.output / "context.json").write_text(json.dumps(context, indent=2) + "\n", encoding="utf-8")
        print("Snapshot saved locally. Review logs for private information before sharing.")
        return int(any(result["exit_code"] != 0 for result in context["snapshots"].values()))
    samples = []
    stopped_early = False
    interrupted = False
    with (args.output / "logcat.txt").open("wb") as log, (args.output / "logcat-stderr.txt").open("wb") as errors:
        # Keep the crash buffer even when its lines come from debuggerd rather than the game PID.
        process = subprocess.Popen([*adb, "logcat", "-b", "main", "-b", "system", "-b", "crash",
                                    "-v", "threadtime"], stdout=log, stderr=errors)
        try:
            deadline = time.monotonic() + args.seconds
            print("Capture running. Reproduce the crash on the device.")
            while time.monotonic() < deadline:
                if process.poll() is not None:
                    stopped_early = True
                    break
                mem = read_command(adb, "shell", "cat", "/proc/meminfo")
                psi = read_command(adb, "shell", "cat", "/proc/pressure/memory")
                gpu = read_command(adb, "shell", "cat", "/sys/devices/platform/16e00000.sgpu/mem_info_gtt_used")
                samples.append({"time_unix": time.time(), "memory_kib": parse_meminfo(mem["stdout"]),
                                "meminfo": mem, "psi": psi, "global_gtt": gpu})
                time.sleep(min(1, max(0, deadline - time.monotonic())))
        except KeyboardInterrupt:
            interrupted = True
        finally:
            if process.poll() is None:
                process.terminate()
                try:
                    process.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()
    context = {
        **collect_context(adb, args.app), "logcat_exit_code": process.returncode,
        "logcat_stopped_early": stopped_early, "interrupted": interrupted,
    }
    (args.output / "samples.json").write_text(json.dumps(samples, indent=2) + "\n", encoding="utf-8")
    (args.output / "context.json").write_text(json.dumps(context, indent=2) + "\n", encoding="utf-8")
    print("Capture saved locally. Review logs for private information before sharing.")
    if stopped_early:
        print("Logcat stopped early. Check logcat-stderr.txt.")
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
