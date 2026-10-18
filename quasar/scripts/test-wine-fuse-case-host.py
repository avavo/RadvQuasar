"""Host test of the Wine 10 FUSE case-insensitivity patch, without ADB or Linux.
Copyright 2026 Quasar. SPDX-License-Identifier: MIT

Extracts the real find_file_in_dir() chain from the original and the patched
dlls/ntdll/unix/file.c, compiles each against quasar/tests/wine_fuse_case_lookup_host.c
(a mock filesystem that counts syscalls) and checks that:
  - every lookup returns the same status and name with and without the patch;
  - on Android's case-insensitive FUSE storage a missing name does no getdents64,
    opendir, open, ioctl or statfs once the device has been probed;
  - case-sensitive filesystems (ext4, VFAT, sshfs) still scan exactly as before, and a
    non-Android build behaves exactly like the original.
"""
import argparse
import hashlib
import json
import subprocess
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
HARNESS = REPO / "quasar/tests/wine_fuse_case_lookup_host.c"
ZIG = Path("C:/Users/usuario/tools/zigx/zig-x86_64-windows-0.15.2/zig.exe")
MACROS = ("#define INVALID_NT_CHARS", "#define INVALID_DOS_CHARS", "#define MAX_DIR_ENTRY_LEN")
FUNCTIONS = ("static inline BOOL is_invalid_dos_char(", "static ULONG hash_short_file_name(",
             "static BOOLEAN is_legal_8dot3_name(", "@android",
             "static BOOLEAN get_dir_case_sensitivity_stat(", "static BOOLEAN get_dir_case_sensitivity(",
             "static NTSTATUS find_file_in_dir(")
ANDROID_END = "#endif /* __ANDROID__ */"
SCAN = ("opendir", "getdents64", "ioctl_vfat")
QUIET = ("open", "close", "ioctl_getflags", "ioctl_vfat", "fstatfs", "statfs", "opendir", "getdents64", "closedir")


def extract(text):
    parts = []
    for line in text.splitlines():
        if line.startswith(MACROS): parts.append(line)
    for signature in FUNCTIONS:
        if signature == "@android":
            if "fuse_case_cache" in text:  # the patch's Android block
                start = text.rindex("#ifdef __ANDROID__", 0, text.index("fuse_case_cache"))
                parts.append(text[start:text.index(ANDROID_END, start) + len(ANDROID_END)])
            continue
        start = text.index(signature)
        end = text.index("{", start) + 1
        depth = 1
        while depth:
            depth += (text[end] == "{") - (text[end] == "}")
            end += 1
        parts.append(text[start:end])
    return "\n\n".join(parts) + "\n"


def build_and_run(name, source, build, out, zig, android):
    folder = build / name
    folder.mkdir(parents=True, exist_ok=True)
    (folder / "tested_lookup.inc").write_text(extract(source.read_text(encoding="utf-8")), encoding="utf-8", newline="\n")
    binary = folder / "wine-fuse-case-lookup.exe"
    command = [str(zig), "cc", "-std=gnu11", "-O2", "-Wall", "-Wextra", "-Werror", "-Wno-unused-function",
               "-Wno-sign-compare", "-I" + str(folder), str(HARNESS), "-o", str(binary)]
    if android: command.insert(2, "-DTEST_ANDROID")
    subprocess.run(command, check=True)
    result = subprocess.run([str(binary)], capture_output=True, text=True, check=True)
    (out / f"lookups-{name}.jsonl").write_text(result.stdout, encoding="utf-8", newline="\n")
    return {row["scenario"]: row for row in map(json.loads, result.stdout.splitlines())}


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("original", type=Path, help="unpatched dlls/ntdll/unix/file.c")
    parser.add_argument("patched", type=Path, help="patched dlls/ntdll/unix/file.c")
    parser.add_argument("--out", type=Path, default=REPO / "artifacts/wine-fuse-case-20261018/host-test")
    parser.add_argument("--build", type=Path, default=REPO / "quasar/build-wine-fuse-case-20261018/host-test")
    parser.add_argument("--zig", type=Path, default=ZIG)
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)

    runs = {"original": build_and_run("original", args.original, args.build, args.out, args.zig, False),
            "patched": build_and_run("patched", args.patched, args.build, args.out, args.zig, False),
            "patched_android": build_and_run("patched-android", args.patched, args.build, args.out, args.zig, True)}
    base, linux, android = runs["original"], runs["patched"], runs["patched_android"]
    failures = []

    def check(condition, message):
        if not condition: failures.append(message)

    for scenario, row in base.items():
        for variant in ("patched", "patched_android"):
            other = runs[variant][scenario]
            check((other["status"], other["result"]) == (row["status"], row["result"]),
                  f"{scenario}: {variant} returned {other['status']} {other['result']!r}, original {row['status']} {row['result']!r}")

    check(base["fuse_ci_83_missing_first"]["getdents64"] > 0, "original no longer scans for 'natives' on FUSE")
    check(base["fuse_ci_long_missing"]["getdents64"] > 0, "original no longer scans for '_Authoring' on FUSE")
    for scenario, row in base.items():
        check(linux[scenario] == row, f"{scenario}: non-Android build differs from the original: {linux[scenario]} vs {row}")
    for scenario in ("fuse_ci_83_missing_first", "fuse_ci_83_missing_cached", "fuse_ci_83_missing_cached_upper",
                     "fuse_ci_long_missing", "fuse_ci_relative_dot", "fuse_ci_empty_dir", "fuse_num_cached"):
        row = android[scenario]
        check(row["status"] == "c0000034", f"{scenario}: expected STATUS_OBJECT_NAME_NOT_FOUND")
        check(all(row[key] == 0 for key in SCAN), f"{scenario}: Android build still scans: {row}")
        if scenario != "fuse_ci_83_missing_first":
            check(all(row[key] == 0 for key in QUIET), f"{scenario}: cached lookup still does {row}")
            check(row["fuse_requests"] == 1, f"{scenario}: expected one FUSE request (the failed stat), got {row}")
    check(android["fuse_ci_hashed_short_name"]["result"].endswith("/Re_Chunk_000.pak"),
          "hashed short name no longer resolves on FUSE")
    probe = android["fuse_num_readdir_probe"]
    check(probe["opendir"] == 1 and probe["getdents64"] == 1 and probe["ioctl_vfat"] == 0,
          f"readdir probe should list one batch and skip the scan: {probe}")
    for index in range(16):
        row = android[f"fuse_digits_undetermined_{index:02d}"]
        check(row["getdents64"] > base[f"fuse_digits_undetermined_{index:02d}"]["getdents64"],
              f"undetermined probe {index} did not run: {row}")
    last = "fuse_digits_undetermined_16"
    check({k: v for k, v in android[last].items() if k != "stat"} == {k: v for k, v in base[last].items() if k != "stat"}
          and android[last]["stat"] == base[last]["stat"] + 1,
          f"after 16 undetermined probes the lookup should be the original plus one stat: {android[last]} vs {base[last]}")
    for scenario in ("ext4_wrong_case", "ext4_83_missing", "ext4_long_missing", "ext4_long_wrong_case",
                     "ext4_casefold_83_missing", "vfat_short_name", "vfat_83_missing", "sshfs_wrong_case",
                     "sshfs_83_missing", "sshfs_ciopfs_83_missing", "fuse_ci_hashed_short_name",
                     "fuse_ci_hashed_shape_missing"):
        check(all(android[scenario][key] == base[scenario][key] for key in SCAN),
              f"{scenario}: Android scan changed: {android[scenario]} vs {base[scenario]}")

    sources = {"original": args.original, "patched": args.patched, "harness": HARNESS}
    summary = {"result": "FAIL" if failures else "PASS", "failures": failures,
               "sha256": {k: hashlib.sha256(v.read_bytes()).hexdigest() for k, v in sources.items()},
               "lookups": {name: list(rows.values()) for name, rows in runs.items()}}
    (args.out / "summary.json").write_text(json.dumps(summary, indent=1) + "\n", encoding="utf-8", newline="\n")

    header = "| Lookup | Status | Original getdents64/opendir/FUSE req. | Patched (Linux) | Patched (Android) |"
    lines = [header, "| --- | --- | ---: | ---: | ---: |"]
    for scenario, row in base.items():
        cells = [f"{runs[v][scenario]['getdents64']}/{runs[v][scenario]['opendir']}/{runs[v][scenario]['fuse_requests']}"
                 for v in ("original", "patched", "patched_android")]
        status = "found" if row["status"] == "00000000" else "not found"
        lines.append(f"| `{scenario}` ({row['name']}) | {status} | " + " | ".join(cells) + " |")
    (args.out / "summary.md").write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
    print("\n".join(lines))
    for failure in failures: print("FAIL:", failure)
    print(f"wine_fuse_case_host={summary['result']}")
    raise SystemExit(1 if failures else 0)


if __name__ == "__main__":
    main()
