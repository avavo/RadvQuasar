#!/usr/bin/env python3
"""QUASAR XPC-08 offline integration and build-readiness validator.

Runs the inherited XPC-02..07 host analyzers/tests and reports toolchain
availability. It does not compile Mesa, modify driver behavior, or claim
physical GPU measurements.
"""
from __future__ import annotations
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
MODULES = [
    ("XPC-01 ACO telemetry", [sys.executable, "quasar/scripts/test-aco-telemetry.py"]),
    ("XPC-02 ACO register analyzer", [sys.executable, "quasar/tests/test_aco_register_analysis.py"]),
    ("XPC-03 memory trace", [sys.executable, "quasar/tests/test_xpc03_memory_trace.py"]),
    ("XPC-04 synchronization trace", [sys.executable, "-m", "unittest", "quasar/tests/test_xpc04_sync_trace.py"]),
    ("XPC-05 workload trace", [sys.executable, "-m", "unittest", "quasar/tests/test_xpc05_workload_trace.py"]),
    ("XPC-06 scheduling intelligence", [sys.executable, "-m", "unittest", "quasar/tests/test_xpc06_scheduling_intelligence.py"]),
    ("XPC-07 frame pacing", [sys.executable, "-m", "unittest", "quasar/tests/test_xpc07_frame_pacing.py"]),
]
REQUIRED = [
    "quasar/scripts/test-aco-telemetry.py",
    "quasar/src/quasar_aco_telemetry.c",
    "quasar/tests/test_aco_telemetry.c",
    "quasar/scripts/analyze-aco-registers.py",
    "quasar/scripts/analyze-xpc03-memory-trace.py",
    "quasar/scripts/analyze-xpc04-sync-trace.py",
    "quasar/scripts/analyze-xpc05-workload-trace.py",
    "quasar/scripts/analyze-xpc06-scheduling-intelligence.py",
    "quasar/scripts/analyze-xpc07-frame-pacing.py",
    "quasar/tools/wrapper-frame-trace.c",
    "quasar/tools/wrapper-frame-trace.h",
]

def preflight():
    tools = {name: shutil.which(name) for name in ("meson", "ninja", "clang", "glslangValidator", "pwsh", "powershell", "aarch64-linux-android clang", "python3", "git")}
    ndk = os.environ.get("ANDROID_NDK_HOME") or os.environ.get("ANDROID_NDK_ROOT")
    if not ndk:
        for candidate in ("/opt/android-ndk", "/usr/local/android-ndk", str(Path.home()/"Android/Sdk/ndk")):
            if Path(candidate).exists(): ndk = candidate; break
    return {
        "host": {"platform": sys.platform, "python": sys.version.split()[0]},
        "tools": tools,
        "android_ndk": {"path": ndk, "available": bool(ndk and Path(ndk).exists())},
        "mesa_build_prerequisites": {
            "meson": bool(shutil.which("meson")),
            "ninja": bool(shutil.which("ninja")),
            "clang": bool(shutil.which("clang")),
            "glslangValidator": bool(shutil.which("glslangValidator")),
            "powershell_runner": bool(shutil.which("pwsh") or shutil.which("powershell")),
            "android_ndk": bool(ndk and Path(ndk).exists()),
        },
        "build_status": "not_run_by_xpc08_integration_validator",
    }

def run_all():
    missing = [p for p in REQUIRED if not (ROOT/p).is_file()]
    results = []
    for label, command in MODULES:
        proc = subprocess.run(command, cwd=ROOT, text=True, stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT)
        results.append({"name": label, "command": command, "returncode": proc.returncode,
                        "status": "PASS" if proc.returncode == 0 else "FAIL",
                        "output": proc.stdout.strip()})
    return {"schema": "quasar.xpc08.integration", "version": 1,
            "required_files": {"count": len(REQUIRED), "missing": missing,
                               "status": "PASS" if not missing else "FAIL"},
            "module_tests": results,
            "status": "PASS" if not missing and all(x["returncode"] == 0 for x in results) else "FAIL",
            "interpretation": "Host-side analyzer regression only; not a Mesa build, Vulkan CTS, GPU benchmark, or device validation."}

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--preflight", action="store_true", help="print build toolchain availability")
    parser.add_argument("--output", type=Path, help="write JSON report")
    args = parser.parse_args()
    report = {"preflight": preflight(), "integration": run_all()}
    rendered = json.dumps(report, indent=2, sort_keys=True)
    print(rendered)
    if args.output:
        args.output.write_text(rendered + "\n", encoding="utf-8")
    return 0 if report["integration"]["status"] == "PASS" else 1

if __name__ == "__main__":
    raise SystemExit(main())
