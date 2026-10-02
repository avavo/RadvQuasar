"""Validate native diagnostic controls, not game stability or a real GPU hang."""
import argparse
import hashlib
import json
import re
from pathlib import Path


def read(path):
    return path.read_text(encoding="utf-8-sig", errors="strict")


def verify(root):
    controls = root / "controls"
    labels = {"logger-off", "logger-on", "snapshot", "recorder", "vertex", "finite-dependency", "regression"}
    exits = re.findall(r"^(\S+) exit=(\d+)$", read(controls / "exits.txt"), re.M)
    if len(exits) != len(labels) or {name for name, _ in exits} != labels or any(code != "0" for _, code in exits):
        raise ValueError("Missing or failing diagnostic control")
    for name in labels:
        before = read(controls / f"{name}.gpu-before.txt")
        after = read(controls / f"{name}.gpu-after.txt")
        if before != after or not re.search(r'"GTO_S":"\d+"', before) or '"GPF_S":"0"' not in after:
            raise ValueError(f"GPU counters changed or missing: {name}")
    vertex = root / "vertex-auto-trace"
    if not vertex.exists():
        vertex = root / "vertex"
    for mode in ("static", "library", "dynamic"):
        for alignment in ("aligned", "unaligned"):
            text = read(vertex / f"{mode}-{alignment}.log")
            for draws in (1, 512):
                if not re.search(rf"^vertex_stall=PASS .*draws={draws} wrong=0 guard_violations=0 .*gpu_tested=1 game_tested=0$", text, re.M):
                    raise ValueError("Incomplete diagnostic-enabled vertex readbacks")
            if "READY version=diag6-hang baseline=0022" not in text:
                raise ValueError("Vertex control did not load diag6")
    if "vertex_regression same=220 diff=0 missing=0 outputs=220 game_tested=0" not in read(root / "regression/compare.txt"):
        raise ValueError("220 readback regression incomplete")
    diag_files = list((controls / "diag").glob("quasar-diag6-hang-*.log"))
    all_diag = "\n".join(read(path) for path in diag_files)
    if "GPU_TRACE enabled=1 submit_wait_idle=1 auto_abort_on_hang=1 root_required=0" not in all_diag:
        raise ValueError("Automatic GPU tracing was not enabled")
    if "vs.prolog.bind" not in all_diag or "FORENSIC_BEGIN" not in all_diag:
        raise ValueError("Synthetic recorder missed prolog/forensics")
    if "STALL_CTX" not in all_diag or "dep_fence=pending" not in all_diag:
        raise ValueError("Finite async dependency/reset control incomplete")
    if any(int(age) > 60000 for age in re.findall(r"\bage_ms=(\d+)", all_diag)):
        raise ValueError("Invalid/underflowed age in finite controls")
    if "stall_probe=PASS target_ms=800" not in read(controls / "finite-dependency.log"):
        raise ValueError("Finite async control did not finish")
    snapshot = read(controls / "snapshot.log")
    if "Diagnostic snapshot saved successfully gpu_hang=0" not in snapshot:
        raise ValueError("Successful non-hang snapshot missing")
    if "GPU hang detected" in snapshot or "vertex_stall=PASS" not in snapshot:
        raise ValueError("Snapshot incorrectly classified as hang or broke execution")
    directories = list((controls / "snapshot").glob("radv_dumps_*"))
    if len(directories) != 1:
        raise ValueError("Expected exactly one native report")
    report = directories[0]
    trace = read(report / "trace.log")
    if not re.search(r"^Trace ID: [1-9a-f][0-9a-f]*$", trace, re.M) or "Main IB begin" not in trace or "Trace point ID:" not in trace:
        raise ValueError("GPU trace or decoded main IB missing")
    pipeline = read(report / "pipeline.log")
    for marker in ("Vertex prolog:", "NIR:", "DISASM:", "After lowering to hw instructions:", "Descriptors:"):
        if marker not in pipeline:
            raise ValueError(f"Missing pipeline artifact: {marker}")
    modules = list(report.glob("*.spv"))
    if len(modules) != 2 or any(path.read_bytes()[:4] != b"\x03\x02\x23\x07" for path in modules):
        raise ValueError("Expected two valid SPIR-V modules")
    if "GRBM_STATUS" not in read(report / "registers.log") or "binding_type=" not in read(report / "addr_binding_report.log"):
        raise ValueError("Registers/address binding history missing")
    return {"status": "PASS", "native_gpu_tested": 1, "game_tested": 0, "real_gpu_hang_tested": 0,
            "hang_fix_proven": 0, "control_count": len(labels), "vertex_cases": 6, "readbacks_equal": 220,
            "gpu_error_counters_unchanged": True, "synthetic_snapshot": True,
            "default_serializes_submits": True, "finite_dependency_trace_disabled_explicitly": True,
            "machine_disassembly_available": "LLVM not available" not in pipeline,
            "waves_pc_available": False,
            "bo_ranges_available": bool(read(report / "bo_ranges.log").strip()) and "please specify" not in read(report / "bo_ranges.log"),
            "report_files": [{"name": path.name, "bytes": path.stat().st_size,
                              "sha256": hashlib.sha256(path.read_bytes()).hexdigest()} for path in sorted(report.iterdir()) if path.is_file()],
            "scope": "Recorder, finite stalls and non-hang report controls; no Cuphead fix or guilty-job attribution"}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    result = verify(args.root)
    args.output.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print("gpu_report_verify=PASS native_gpu_tested=1 synthetic_snapshot=1 readbacks=220 game_tested=0 real_gpu_hang_tested=0 hang_fix_proven=0")


if __name__ == "__main__":
    main()
