#!/usr/bin/env python3
"""Freeze or rebase LLVM IR profile names for a Quasar checkout."""

import argparse
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
REL = "__QUASAR_SRC_REL__/"
ABS = "__QUASAR_SRC_ABS__/"
SCENES = (
    "tex_sampling", "tex_mip", "tex_formats", "tex_bc", "tex_int", "tex_dims",
    "depth_ops", "blend_factors_rgba8", "blend_ops_rgba8", "msaa_4x",
    "draw_indexed16", "draw_restart", "draw_instanced", "draw_indirect",
    "draw_topology", "mrt4", "clear_rp", "copy_img", "mipgen",
)


def temperature_snapshot(shell):
    """Read temperatures for evidence without changing device thermal settings."""
    battery = shell("dumpsys battery | grep -m 1 '^[[:space:]]*temperature:' || true").stdout.strip()
    thermal = shell("dumpsys thermalservice | grep -Ei 'Temperature|Thermal Status' || true").stdout.strip()
    return {"utc": datetime.now(timezone.utc).isoformat(), "battery": battery, "thermal": thermal}


def verify_training(profile, report, source_profile):
    digest = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
    data = json.loads(report.read_text(encoding="utf-8"))
    if data["profileSha256"] != digest(profile):
        raise ValueError("The PGO profile does not match its training report")
    if data["soc"] != "s5e9945" or not any(s["status"] == "DONE" for s in data["scenes"]):
        raise ValueError("The training report has no successful Exynos 2400 scenes")
    source_hash = digest(source_profile)
    if data["sourceProfileSha256"] != source_hash:
        compatibility = report.with_name("compatibility.json")
        if not compatibility.is_file():
            raise ValueError("The source profile has no approved PGO reuse record")
        current = report.with_name("compatibility-v054.json")
        if current.is_file() and json.loads(current.read_text(encoding="utf-8"))["sourceProfileSha256"] == source_hash:
            compatibility = current
        reuse = json.loads(compatibility.read_text(encoding="utf-8"))
        if (reuse["sourceProfileSha256"] != source_hash or
            reuse["trainingSourceProfileSha256"] != data["sourceProfileSha256"] or
            reuse["profileSha256"] != data["profileSha256"]):
            raise ValueError("The PGO reuse record does not match these exact inputs")
    return data


def convert(llvm, source, output, build, freeze):
    """Preserve LLVM counters while translating source filenames in function names."""
    try:
        relative = Path(os.path.relpath(ROOT, build.resolve())).as_posix() + "/"
    except ValueError:
        relative = ROOT.as_posix() + "/"
    absolute = ROOT.as_posix() + "/"
    with tempfile.TemporaryDirectory(prefix="quasar-pgo-") as tmp:
        text = Path(tmp) / "input.txt"
        rewritten = Path(tmp) / "rewritten.txt"
        subprocess.run([str(llvm), "merge", "--text", str(source), "-o", str(text)], check=True)
        lines = text.read_text(encoding="utf-8").splitlines(keepends=True)
        changes = 0
        for i, line in enumerate(lines):
            pairs = ((relative, REL), (absolute, ABS)) if freeze else ((REL, relative), (ABS, absolute))
            for old, new in pairs:
                if line.startswith(old) and ";" in line:
                    lines[i] = new + line[len(old):]
                    changes += 1
                    break
        if not changes:
            raise ValueError("No matching Quasar source filenames in the LLVM profile")
        rewritten.write_text("".join(lines), encoding="utf-8", newline="\n")
        subprocess.run([str(llvm), "merge", "-sparse", str(rewritten), "-o", str(output)], check=True)
    return changes


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=("freeze", "materialize"))
    parser.add_argument("--llvm-profdata", required=True, type=Path)
    parser.add_argument("--build", required=True, type=Path)
    parser.add_argument("--input", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    print(convert(args.llvm_profdata, args.input, args.output, args.build, args.mode == "freeze"))


if __name__ == "__main__":
    main()
