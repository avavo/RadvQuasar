"""Validate the CPU-only Android logger selftest and both output channels."""
import argparse
import importlib.util
import json
import re
from pathlib import Path

spec = importlib.util.spec_from_file_location("gta_diag_summary", Path(__file__).with_name("summarize-gta-diag.py"))
summary = importlib.util.module_from_spec(spec)
spec.loader.exec_module(summary)


def verify(on, off, logcat):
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
    if len(stderr_report["first_fault_per_process"]) != 1:
        raise ValueError("Expected exactly one first fault")
    faults = stderr_report["fault_markers"]
    if [int(re.search(r"number=(\d+)", fault).group(1)) for fault in faults] != list(range(1, 9)):
        raise ValueError("Expected exactly eight rate-limited faults")
    if "event=selftest.synthetic result=-1 errno=22" not in faults[0] or "gpu_tested=0" not in faults[0]:
        raise ValueError("First fault was not the expected synthetic CPU-only fault")
    events = [marker for marker in stderr_report["markers"] if marker.startswith("EVENT ")]
    sequences = [int(re.search(r"seq=(\d+)", event).group(1)) for event in events]
    times = [int(re.search(r"mono_ns=(\d+)", event).group(1)) for event in events]
    if sequences != list(range(147, 403)) or times != sorted(times):
        raise ValueError("Expected a full ordered 256-event ring ending at sequence 402")
    return {"status": "PASS", "scope": "CPU logger only; synthetic faults, not a GTA/GPU result",
            "gpu_tested": 0, "threads": 4, "errno_preserved": True,
            "events": len(events), "first_sequence": sequences[0], "last_sequence": sequences[-1],
            "faults": len(faults), "stderr_logcat_equivalent": True, "disabled_no_markers": True}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("on", type=Path)
    parser.add_argument("off", type=Path)
    parser.add_argument("logcat", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    result = verify(args.on, args.off, args.logcat)
    args.output.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print("diag_logger_verify=PASS events=256 faults=8 errno_preserved=1 stderr_logcat=equal disabled_no_markers=1 gpu_tested=0")


if __name__ == "__main__":
    main()
