"""Inspect a pinned Quasar profile, its materialized source and the matching ELF."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess


def sha256(path, normalize=False):
    data = path.read_bytes()
    if normalize:
        data = data.replace(b"\r\n", b"\n")
    return hashlib.sha256(data).hexdigest()


def occurrences(texts, pattern):
    rx = re.compile(pattern)
    return [
        {"file": name, "line": number, "text": line.strip()}
        for name, text in texts.items()
        for number, line in enumerate(text.splitlines(), 1)
        if rx.search(line)
    ]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("build", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--llvm-bin", type=Path, required=True)
    parser.add_argument("--warnings", action="store_true")
    parser.add_argument("--all-warnings", action="store_true")
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[2]
    profile_path = root / "quasar/radv-integration/magellan-quasar4-parity/profile.json"
    profile = json.loads(profile_path.read_text(encoding="utf-8"))
    source, build = args.source.resolve(), args.build.resolve()
    args.output.mkdir(parents=True, exist_ok=True)
    head = subprocess.check_output(["git", "-C", str(source), "rev-parse", "HEAD"], text=True).strip()
    patch_checks = {
        name: sha256((profile_path.parent / name).resolve()) == digest
        for name, digest in profile["patch_sha256"].items()
    }
    file_checks = {
        name: (sha256(source / name, normalize=True) if (source / name).exists() else None) == digest
        for name, digest in profile["files_lf_sha256"].items()
    }
    recorded_build = json.loads((root / "quasar/build-parity-20261014/driver-build.json").read_text())
    external_checks = {
        name: sha256(root / name) == digest
        for name, digest in recorded_build["external_quasar_inputs"].items()
    }
    elf = build / "src/amd/vulkan/libvulkan_radeon.so"
    package = root / "packages/quasar940-adrenotools/quasar4-parity-20261014/vulkan.quasar.so"
    nm = subprocess.check_output([
        str(args.llvm_bin / "llvm-nm.exe"), "-S", "--size-sort", "--defined-only", str(elf)
    ], text=True)
    symbols = []
    for line in nm.splitlines():
        match = re.match(r"([0-9a-fA-F]+)\s+([0-9a-fA-F]+)\s+(\w)\s+(.+)", line)
        if match:
            symbols.append({"name": match[4], "type": match[3], "bytes": int(match[2], 16)})
    interesting_symbols = [item for item in symbols if re.search(
        r"eac_lut|eac_remap|bc_decoder|ac_mmr_cache|cpushare|xclipse_perf|dump_gpu_status|"
        r"xclipse_ib_cache|xclipse_prologue|xclipse_flag|xclipse_allows_clear_state|xclipse_mtype|"
        r"bc4_on_bc3|bc_hist|viewport_swizzle|viewport_mask|passthrough_gs", item["name"]
    )]
    (args.output / "symbols.txt").write_text("\n".join(
        f"{item['type']} {item['bytes']:8d} {item['name']}" for item in interesting_symbols
    ) + "\n", encoding="utf-8")
    commands = json.loads((build / "compile_commands.json").read_text())
    compiled = {}
    for entry in commands:
        path = (Path(entry["directory"]) / entry["file"]).resolve()
        try:
            name = path.relative_to(source).as_posix()
        except ValueError:
            continue
        compiled[name] = entry
    texts = {
        name: (source / name).read_text(encoding="utf-8", errors="replace")
        for name in profile["files_lf_sha256"]
        if (source / name).is_file()
    }
    copyright_files = [
        {"file": name, "lines": len(text.splitlines()), "lf_bytes": len(text.encode("utf-8")),
         "sha256_lf": sha256(source / name, normalize=True), "compiled_c_or_cpp": name in compiled,
         "spdx": sorted(set(re.findall(r"SPDX-License-Identifier:\s*([^\r\n*]+)", text)))}
        for name, text in texts.items() if "Copyright 2026 JimVulkan" in text
    ]
    watched = {
        "removed_models": r"\b(?:AC_XCLIPSE_(?:530|540|550|920|950|960)|CHIP_TITAN|ac_titan_\w+|radv_xclipse_ctxinit_530|KMAP[012])\b",
        "mmr_cache": r"\bac_mmr_cache(?:_lock)?\b",
        "dump_gpu_status": r"\bac_drm_dump_gpu_status\b",
        "ib_cache_helpers": r"\bradv_xclipse_ib_cache_(?:get|put)\b",
        "ib_cache_state": r"\bib_cache\b",
        "shader_prologue": r"\bradv_xclipse_prologue(?:_size)?\b",
        "unused_xclipse_helpers": r"\bradv_xclipse_(?:flag|allows_clear_state|mtype)\b",
        "bc_target": r"\bradv_bc_(?:target|emulation)_format\b",
        "bc_legacy_carriers": r"BC_VARIANT_(?:EAC|U32X4|BC3)|bc4_on_bc3|\beac_lut\b|\beac_remap\b",
    }
    references = {name: occurrences(texts, pattern) for name, pattern in watched.items()}
    (args.output / "references.json").write_text(json.dumps(references, indent=2) + "\n", encoding="utf-8")
    (args.output / "copyright-files.json").write_text(json.dumps(copyright_files, indent=2) + "\n", encoding="utf-8")
    warnings = []
    if args.warnings or args.all_warnings:
        selected = {
            "src/amd/common/ac_linux_drm.c",
            "src/amd/vulkan/winsys/amdgpu/radv_amdgpu_cs.c",
            "src/amd/vulkan/radv_cmd_buffer.c",
            "src/amd/vulkan/radv_descriptor_pool.c",
            "src/amd/vulkan/radv_shader.c",
            "src/amd/vulkan/meta/radv_meta_bc_decode.c",
            "src/amd/vulkan/radv_image_view.c",
        }
        if args.all_warnings:
            selected = {name for name in texts if name in compiled}

        def check(name):
            entry = compiled[name]
            command = shlex.split(entry["command"])
            command[0:1] = [str(args.llvm_bin / "clang.exe"), "--target=aarch64-linux-android34"]
            output = []
            skip = False
            for arg in command:
                if skip:
                    skip = False
                    continue
                if arg in ("-o", "-MQ", "-MF", "-MT"):
                    skip = True
                elif arg not in ("-c", "-MD", "-MMD", "-MP", "-fdiagnostics-color=always"):
                    output.append(arg)
            output += ["-fsyntax-only", "-fno-color-diagnostics", "-Wunused-function", "-Wunused-variable",
                       "-Wunused-but-set-variable", "-Wno-error=unused-function", "-Wno-error=unused-variable",
                       "-Wno-error=unused-but-set-variable"]
            result = subprocess.run(output, cwd=entry["directory"], capture_output=True, text=True)
            log_name = name.replace("/", "_") + ".log"
            (args.output / log_name).write_text(result.stdout + result.stderr, encoding="utf-8")
            return {"file": name, "exit_code": result.returncode, "log": log_name,
                    "unused_diagnostics": [line.strip() for line in result.stderr.splitlines()
                                           if "[-Wunused-" in line]}

        with ThreadPoolExecutor(max_workers=3) as pool:
            warnings = list(pool.map(check, sorted(selected & compiled.keys())))
    eac_names = {"eac_lut", "eac_remap", "bc_decoder_eac_spv", "bc_decoder_u32x4_spv", "bc_decoder_bc3_spv"}
    eac_bytes = sum(item["bytes"] for item in symbols if item["name"] in eac_names)
    result = {
        "profile": profile["profile"], "base": head, "base_matches": head == profile["base"],
        "source_root": str(source), "build_root": str(build),
        "profile_sha256": sha256(profile_path), "patch_count": len(patch_checks),
        "patch_hashes_ok": all(patch_checks.values()), "patch_hash_mismatches": [n for n, ok in patch_checks.items() if not ok],
        "manifest_source_files": len(file_checks), "source_hashes_ok": all(file_checks.values()),
        "source_hash_mismatches": [n for n, ok in file_checks.items() if not ok],
        "external_quasar_inputs": len(external_checks), "external_inputs_ok": all(external_checks.values()),
        "external_input_mismatches": [n for n, ok in external_checks.items() if not ok],
        "unstripped_sha256": sha256(elf),
        "unstripped_matches_recorded_build": sha256(elf) == recorded_build["unstripped_driver_sha256"],
        "package_sha256": sha256(package), "package_bytes": package.stat().st_size,
        "package_matches_recorded_build": sha256(package) == recorded_build["driver_sha256"],
        "compile_command_entries": len(commands), "compiled_profile_sources": sorted(set(compiled) & texts.keys()),
        "explicit_jim_copyright_files": len(copyright_files),
        "explicit_jim_copyright_files_lines": sum(item["lines"] for item in copyright_files),
        "explicit_jim_copyright_files_lf_bytes": sum(item["lf_bytes"] for item in copyright_files),
        "removed_model_hits_in_manifest_sources": references["removed_models"],
        "legacy_bc_data_symbols_bytes": eac_bytes,
        "legacy_bc_data_symbols_percent_of_package": round(100 * eac_bytes / package.stat().st_size, 3),
        "selected_symbols": interesting_symbols, "compiler_warning_checks": warnings,
        "notes": [
            "Copyright-file totals measure whole files containing the notice, not the author's exclusive contribution.",
            "Symbol sizes measure ELF payload; they do not predict APK/ZIP size, resident RAM or FPS.",
            "A compiler warning or absence from nm is not sufficient alone to prove semantic unreachability.",
            "No source, build object or released driver is modified by this script. Syntax checks produce logs only.",
        ],
    }
    (args.output / "inventory.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({key: result[key] for key in (
        "patch_count", "patch_hashes_ok", "manifest_source_files", "source_hashes_ok", "external_inputs_ok",
        "unstripped_matches_recorded_build", "package_matches_recorded_build", "explicit_jim_copyright_files",
        "legacy_bc_data_symbols_bytes", "legacy_bc_data_symbols_percent_of_package"
    )}, indent=2))
    print(json.dumps({"syntax_checks": len(warnings), "syntax_failures": [x for x in warnings if x["exit_code"]],
                      "unused_diagnostics": sum(len(x["unused_diagnostics"]) for x in warnings)}, indent=2))
    checks = [result["base_matches"], result["patch_hashes_ok"], result["source_hashes_ok"],
              result["external_inputs_ok"], result["unstripped_matches_recorded_build"],
              result["package_matches_recorded_build"], all(item["exit_code"] == 0 for item in warnings)]
    return 0 if all(checks) else 1


if __name__ == "__main__":
    raise SystemExit(main())
