"""Extract first-failure diagnostic events without publishing the guest ENV dump."""
import argparse
import json
import re
from pathlib import Path

MARKER = re.compile(r"\b(READY version=(?:diag[123]|diag4-uf[01]|diag5-prolog|diag6-hang|diag7-split|diag6-visual[123])(?=\s)|FAULT number=\d+|EVENT pid=\d+|HISTORY_BEGIN pid=\d+|HISTORY_END pid=\d+).*"
                    r"$")


def summarize(paths):
    unique = set()
    markers = []
    configuration = []
    for path in paths:
        for line in path.read_text(encoding="utf-8-sig", errors="replace").splitlines():
            if "Env Vars" in line or "env vars" in line or "ENV:" in line:
                continue
            match = MARKER.search(line)
            if match and ("QUASAR_DIAG" in line or line.startswith(match.group(0))):
                marker = match.group(0)
                if marker not in unique:
                    markers.append(marker)
                    unique.add(marker)
            if re.search(r"descriptorBuffer\s*:\s*[01]\b|Adrenotools DriverID:\s*Quasar-|Presenter: Got VK_ERROR_DEVICE_LOST", line):
                if "Env" not in line and line not in configuration:
                    configuration.append(line)
    faults = [marker for marker in markers if marker.startswith("FAULT ")]
    ready = [marker for marker in markers if marker.startswith("READY ")]
    return {"status": "FAULT_CAPTURED" if faults else "READY_ONLY" if ready else "TRACE_INCOMPLETE" if markers else "NO_DIAG_MARKERS",
            "ready_markers": ready,
            "history_event_count": sum(marker.startswith("EVENT ") for marker in markers),
            "first_fault_per_process": [marker for marker in faults if marker.startswith("FAULT number=1 ")],
            "fault_markers": faults, "markers": markers, "configuration": configuration,
            "scope": "First observed instrumented failure; not automatically the root cause or a kernel fault."}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", type=Path, nargs="+")
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    report = summarize(args.logs)
    args.output.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(f"gta_diag={report['status']} markers={len(report['markers'])} faults={len(report['fault_markers'])}")
    for fault in report["first_fault_per_process"]:
        print(fault)


if __name__ == "__main__":
    main()
