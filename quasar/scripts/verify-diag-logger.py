"""Validate the CPU-only Android logger selftest and both output channels."""
import argparse
import importlib.util
import json
import re
from pathlib import Path

spec = importlib.util.spec_from_file_location("gta_diag_summary", Path(__file__).with_name("summarize-gta-diag.py"))
summary = importlib.util.module_from_spec(spec)
spec.loader.exec_module(summary)


def verify(on, off, logcat, profile="diag1", record_file=None):
    if profile not in ("diag1", "memsync"):
        raise ValueError("Unknown logger profile")
    on_text = on.read_text(encoding="utf-8-sig", errors="replace")
    off_text = off.read_text(encoding="utf-8-sig", errors="replace")
    for text, disabled in ((on_text, 0), (off_text, 1)):
        if f"diag_logger_selftest=PASS disabled={disabled} errno_preserved=1 threads=4 gpu_tested=0" not in text:
            raise ValueError(f"Missing PASS from native selftest: disabled={disabled}")
    if "QUASAR_DIAG" in off_text:
        raise ValueError("Disabled logger emitted diagnostic output")
    stderr_report = summary.summarize([on])
    android_report = summary.summarize([logcat])
    if set(stderr_report["markers"]) != set(android_report["markers"]):
        raise ValueError("stderr and Android logcat markers differ")
    if len(stderr_report["ready_markers"]) != 1:
        raise ValueError("Expected exactly one READY")
    capacity = 256 if profile == "diag1" else 2048
    if not re.search(rf"\bcapacity={capacity}\b", stderr_report["ready_markers"][0]):
        raise ValueError("READY ring capacity disagrees with logger profile")
    if len(stderr_report["first_fault_per_process"]) != 1:
        raise ValueError("Expected exactly one first fault")
    faults = stderr_report["fault_markers"]
    fault_count = 8 if profile == "diag1" else 16
    if [int(re.search(r"number=(\d+)", fault).group(1)) for fault in faults] != list(range(1, fault_count + 1)):
        raise ValueError(f"Expected exactly {fault_count} rate-limited faults")
    if "event=selftest.synthetic result=-1 errno=22" not in faults[0] or "gpu_tested=0" not in faults[0]:
        raise ValueError("First fault was not the expected synthetic CPU-only fault")
    events = [marker for marker in stderr_report["markers"] if marker.startswith("EVENT ")]
    sequences = [int(re.search(r"seq=(\d+)", event).group(1)) for event in events]
    times = [int(re.search(r"mono_ns=(\d+)", event).group(1)) for event in events]
    expected_count = 256 if profile == "diag1" else 384
    last_sequence = 402 if profile == "diag1" else 403
    if sequences != list(range(last_sequence + 1 - expected_count, last_sequence + 1)) or times != sorted(times):
        raise ValueError(f"Expected {expected_count} ordered events ending at sequence {last_sequence}")
    file_events = []
    if profile == "memsync":
        if record_file is None:
            raise ValueError("Memsync profile requires the full recorder file")
        file_report = summary.summarize([record_file])
        if not set(stderr_report["markers"]).issubset(set(file_report["markers"])):
            raise ValueError("Recorder file lost stderr markers")
        file_events = [marker for marker in file_report["markers"] if marker.startswith("EVENT ")]
        file_sequences = [int(re.search(r"seq=(\d+)", event).group(1)) for event in file_events]
        file_times = [int(re.search(r"mono_ns=(\d+)", event).group(1)) for event in file_events]
        if file_sequences != list(range(1, 404)) or file_times != sorted(file_times):
            raise ValueError("Expected all 403 ordered events in recorder file")
        if events != file_events[-384:]:
            raise ValueError("stderr/logcat tail differs from recorder file")
        for worker in range(4):
            indices = sorted(int(re.search(r"index=(\d+)", event).group(1)) for event in file_events
                             if f"selftest.event worker={worker} " in event)
            if indices != list(range(100)):
                raise ValueError(f"Incomplete worker {worker}")
    return {"status": "PASS", "scope": "CPU logger only; synthetic faults, not a GTA/GPU result",
            "gpu_tested": 0, "threads": 4, "errno_preserved": True,
            "events": len(events), "profile": profile, "full_file_events": len(file_events),
            "first_sequence": sequences[0], "last_sequence": sequences[-1],
            "faults": len(faults), "stderr_logcat_equivalent": True, "disabled_no_markers": True}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("on", type=Path)
    parser.add_argument("off", type=Path)
    parser.add_argument("logcat", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--profile", choices=("diag1", "memsync"), default="diag1")
    parser.add_argument("--record-file", type=Path)
    args = parser.parse_args()
    result = verify(args.on, args.off, args.logcat, args.profile, args.record_file)
    args.output.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(f"diag_logger_verify=PASS events={result['events']} file_events={result['full_file_events']} faults={result['faults']} errno_preserved=1 stderr_logcat=equal disabled_no_markers=1 gpu_tested=0")


if __name__ == "__main__":
    main()
