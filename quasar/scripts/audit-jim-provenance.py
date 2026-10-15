"""Trace surviving import additions against the original Mesa release and current base."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import difflib
import hashlib
import json
from pathlib import Path
import re
import subprocess
import tarfile
import urllib.request


IMPORT = "b14b8774b8b139a6f11f0948e499ab8cef663d14"
MESA_OLD = "da14d65e4499e66468094be52bff9ea0915a695e"
REPOSITORY = "https://github.com/JimVulkan/radv-xclipse"
REFERENCES = {
    "jim-import": ("JimVulkan/radv-xclipse", IMPORT,
                   "5a248d3c6aba7f46a3b09a8dbe349092387bad86011380f13899299b9bdf0c80"),
    "mesa2621": ("chaotic-cx/mesa-mirror", MESA_OLD,
                 "4adfe81995942b0e9e4920fc6aef74b63a6ce8c8f4724fe9031898bba0d344ad"),
    "jim-followup": ("JimVulkan/radv-xclipse", "a541db3351a497635f417734bd8af70cf1ce0f54",
                     "03739b79a7c3648aa2c356d00ec876d57161154f0e4a5459316ed5cf7ee40273"),
}


def digest(data):
    return hashlib.sha256(data).hexdigest()


def lines(data):
    return data.decode("utf-8", errors="replace").replace("\r\n", "\n").splitlines()


def added_indices(before, after):
    if before == after:
        return set()
    result = set()
    for tag, _, _, start, end in difflib.SequenceMatcher(None, before, after, autojunk=False).get_opcodes():
        if tag in ("insert", "replace"):
            result.update(range(start, end))
    return result


def code_lines(items):
    text = "\n".join(items)
    text = re.sub(r"/\*.*?\*/", lambda m: "\n" * m[0].count("\n"), text, flags=re.S)
    return [re.sub(r"//.*", "", x).strip() for x in text.split("\n")]


def spans(indices):
    result = []
    for n in sorted(indices):
        n += 1
        if result and result[-1][1] == n - 1:
            result[-1][1] = n
        else:
            result.append([n, n])
    return result


def prepare_references(cache, paths):
    cache.mkdir(parents=True, exist_ok=True)
    wanted = set(paths) | {
        "VERSION", "LICENSE", "README.md", "THIRD_PARTY_NOTICES.md",
        "src/amd/common/ac_titan_kmap.h", "src/amd/common/ac_titan_regmap.h",
        "src/amd/vulkan/radv_xclipse_ctxinit_530.h", "src/amd/vulkan/radv_xclipse.h",
    }
    for label, (repo, sha, expected) in REFERENCES.items():
        url = f"https://codeload.github.com/{repo}/tar.gz/{sha}"
        archive = cache / (label + ".tar.gz")
        if not archive.exists():
            partial = archive.with_suffix(".part")
            request = urllib.request.Request(url, headers={"User-Agent": "Quasar-provenance-audit"})
            with urllib.request.urlopen(request, timeout=50) as response, partial.open("wb") as output:
                while chunk := response.read(1024 * 1024):
                    output.write(chunk)
            partial.replace(archive)
        if digest(archive.read_bytes()) != expected:
            raise ValueError("Pinned reference archive mismatch: " + label)
        found, all_paths, total = [], [], 0
        with tarfile.open(archive, "r:gz") as tf:
            for member in tf:
                if not member.isfile():
                    continue
                name = "/".join(member.name.split("/")[1:])
                all_paths.append(name)
                if name not in wanted:
                    continue
                data = tf.extractfile(member).read()
                target = cache / label / name
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes(data)
                found.append(name)
                total += len(data)
        metadata = {
            "repository": repo, "commit": sha, "url": url,
            "archive_sha256": expected, "archive_bytes": archive.stat().st_size,
            "selected_files": found, "selected_bytes": total, "archive_paths": all_paths,
        }
        (cache / (label + "-download.json")).write_text(json.dumps(metadata, indent=2), encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("cache", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[2])
    parser.add_argument("--profile", type=Path, help="Pinned profile manifest (defaults to the original audit baseline).")
    parser.add_argument("--build-dir", type=Path, help="Build whose translation units are inspected.")
    parser.add_argument("--fetch", action="store_true", help="Download and extract the pinned references into the cache.")
    args = parser.parse_args()
    root = args.root.resolve()
    source = args.source.resolve()
    profile_path = args.profile or root / "quasar/radv-integration/magellan-quasar4-own-diag/profile.json"
    profile_bytes = profile_path.read_bytes()
    profile = json.loads(profile_bytes)
    if args.fetch:
        prepare_references(args.cache, profile["files_lf_sha256"])
    args.output.mkdir(parents=True, exist_ok=True)
    imports = args.cache / "jim-import"
    old_mesa = args.cache / "mesa2621"
    download_records = {}
    for label in ("jim-import", "mesa2621", "jim-followup"):
        meta = json.loads((args.cache / (label + "-download.json")).read_text(encoding="utf-8"))
        archive = args.cache / (label + ".tar.gz")
        expected_repo, expected_commit, expected_archive = REFERENCES[label]
        if (meta["repository"], meta["commit"], meta["archive_sha256"]) != (expected_repo, expected_commit, expected_archive):
            raise ValueError("Reference metadata mismatch: " + label)
        if digest(archive.read_bytes()) != expected_archive:
            raise ValueError("Archive digest mismatch: " + label)
        selected = set(meta["selected_files"])
        with tarfile.open(archive, "r:gz") as tf:
            for member in tf:
                name = "/".join(member.name.split("/")[1:])
                if name in selected and member.isfile():
                    if tf.extractfile(member).read() != (args.cache / label / name).read_bytes():
                        raise ValueError("Extracted reference mismatch: " + label + "/" + name)
                    selected.remove(name)
        if selected:
            raise ValueError("Missing selected reference files")
        download_records[label] = {k: v for k, v in meta.items() if k != "archive_paths"}
    if download_records["jim-import"]["commit"] != IMPORT:
        raise ValueError("Wrong import commit")
    if download_records["mesa2621"]["commit"] != MESA_OLD:
        raise ValueError("Wrong Mesa release commit")
    build_dir = args.build_dir or source.parent / "build-mesa263-quasar4-own-diag-20261014"
    commands = json.loads((build_dir / "compile_commands.json").read_text(encoding="utf-8"))
    compiled = set()
    for entry in commands:
        path = (Path(entry["directory"]) / entry["file"]).resolve()
        try:
            compiled.add(path.relative_to(source).as_posix())
        except ValueError:
            pass
    names = list(profile["files_lf_sha256"])
    base = profile["base"]
    base_paths = set(subprocess.check_output(
        ["git", "-C", str(source), "ls-tree", "-r", "--name-only", base], text=True
    ).splitlines())

    def base_blob(name):
        if name not in base_paths:
            return b""
        proc = subprocess.run(["git", "-C", str(source), "show", base + ":" + name], capture_output=True)
        if proc.returncode:
            raise ValueError(proc.stderr.decode(errors="replace"))
        return proc.stdout if proc.returncode == 0 else b""

    with ThreadPoolExecutor(max_workers=6) as pool:
        bases = dict(zip(names, pool.map(base_blob, names)))
    records = []
    rename_candidates = {
        "src/amd/common/ac_mgfx2_kmap.h": "src/amd/common/ac_titan_kmap.h",
    }
    for name in names:
        current_path = source / name
        current_bytes = current_path.read_bytes() if current_path.exists() else None
        actual = digest(current_bytes.replace(b"\r\n", b"\n")) if current_bytes is not None else None
        if actual != profile["files_lf_sha256"][name]:
            raise ValueError("Current profile mismatch: " + name)
        imported_path = name if (imports / name).exists() else rename_candidates.get(name, name)
        old_path = imports / imported_path
        original_bytes = old_path.read_bytes() if old_path.exists() else None
        mesa_path = old_mesa / imported_path
        mesa_bytes = mesa_path.read_bytes() if mesa_path.exists() else b""
        current = lines(current_bytes or b"")
        original = lines(original_bytes or b"")
        baseline = lines(bases[name])
        jim_delta = added_indices(lines(mesa_bytes), original)
        current_delta = added_indices(baseline, current)
        current_code = code_lines(current)
        pairs = []
        if jim_delta and current_delta:
            for block in difflib.SequenceMatcher(None, original, current, autojunk=False).get_matching_blocks():
                context = current_code[block.b:block.b + block.size]
                if sum(bool(re.search(r"\w", x)) for x in context) < 4 or sum(map(len, context)) < 100:
                    continue
                for offset in range(block.size):
                    old_index, new_index = block.a + offset, block.b + offset
                    if old_index in jim_delta and new_index in current_delta and re.search(r"\w", current_code[new_index]):
                        pairs.append({"import_line": old_index + 1, "current_line": new_index + 1,
                                      "text": current[new_index], "matching_context_lines": block.size})
        explicit = bool(current_bytes and b"Copyright 2026 JimVulkan" in current_bytes)
        count = len(pairs)
        record = {
            "file": name, "import_file": imported_path,
            "compiled_translation_unit": name in compiled,
            "explicit_jim_notice": explicit,
            "current_present": current_bytes is not None,
            "original_present": original_bytes is not None,
            "original_changed_from_mesa2621": bool(jim_delta),
            "import_sha256": digest(original_bytes) if original_bytes is not None else None,
            "mesa2621_sha256": digest(mesa_bytes) if mesa_path.exists() else None,
            "current_sha256": digest(current_bytes) if current_bytes is not None else None,
            "current_base_sha256": digest(bases[name]) if bases[name] else None,
            "retained_import_delta_code_lines": count,
            "current_ranges": spans({p["current_line"] - 1 for p in pairs}),
            "classification": "removed" if current_bytes is None else
                "retained_import_delta" if count else
                "no_exact_import_delta_match" if original_bytes is not None else
                "not_in_import_snapshot",
            "github_import": f"{REPOSITORY}/blob/{IMPORT}/{imported_path}" if original_bytes is not None else None,
            "matches": pairs,
        }
        records.append(record)
        print(name, count, flush=True)
    retained = [r for r in records if r["retained_import_delta_code_lines"]]
    implicit = [r for r in retained if not r["explicit_jim_notice"]]
    external_checks = {}
    external_names = profile.get("external_quasar_inputs", {})
    for name, expected in external_names.items():
        external_checks[name] = digest((root / name).read_bytes()) == expected
    if external_checks and not all(external_checks.values()):
        raise ValueError("External source input mismatch")
    result = {
        "status": "PASS", "scope": "textual provenance, not exclusive authorship or GPU validation",
        "profile_sha256": digest(profile_bytes), "current_mesa_base": base,
        "audit_script_sha256": digest(Path(__file__).read_bytes()),
        "import_commit": IMPORT, "original_mesa_release": "26.2.1", "original_mesa_commit": MESA_OLD,
        "reference_downloads": download_records,
        "manifest_entries_verified": len(names), "external_inputs_verified": len(external_checks),
        "retained_import_delta_files": len(retained),
        "retained_import_delta_code_lines": sum(r["retained_import_delta_code_lines"] for r in retained),
        "implicit_retained_import_delta_files": len(implicit),
        "implicit_retained_import_delta_code_lines": sum(r["retained_import_delta_code_lines"] for r in implicit),
        "explicit_notice_files": [r["file"] for r in records if r["explicit_jim_notice"]],
        "implicit_files": [r["file"] for r in implicit],
        "method": [
            "Compute additions/replacements between upstream Mesa 26.2.1 and the documented Jim import snapshot.",
            "Compute additions/replacements between the current pinned Mesa base and each current manifest file.",
            "Match identical line blocks from the import snapshot into the current file, requiring >=4 code-bearing context lines and >=100 context characters.",
            "Count only noncomment code-bearing lines that belong to both deltas and to a retained matching block.",
            "Same-path matches plus one explicit ac_titan_kmap.h -> ac_mgfx2_kmap.h rename candidate; no identifier rewriting or semantic similarity.",
            "Followup Jim snapshot is preserved as a reference, but does not contribute to the primary counts.",
        ],
        "limitations": [
            "This is a conservative textual trace of a documented import; it is not a complete semantic provenance proof.",
            "A retained match is not exclusive authorship: Jim's import also includes upstream and third-party contributions.",
            "Rewritten or moved code, short matching contexts, renamed identifiers and later adopted contributions can be missed.",
            "Files without an exact match are not automatically Quasar-owned.",
            "Counts are source lines, not percentages of the binary, runtime usage or FPS.",
            "Only manifest Mesa paths are compared for lineage; external Quasar inputs are integrity-checked only.",
        ],
        "files": records,
    }
    (args.output / "provenance.json").write_text(json.dumps(result, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({k: result[k] for k in ("status", "manifest_entries_verified", "external_inputs_verified", "retained_import_delta_files", "retained_import_delta_code_lines", "implicit_retained_import_delta_files", "implicit_retained_import_delta_code_lines")}, indent=2))


if __name__ == "__main__":
    main()
