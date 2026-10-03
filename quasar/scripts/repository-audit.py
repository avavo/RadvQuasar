"""Inventory repository areas and check local Markdown navigation without device access."""
import argparse
import json
import re
import subprocess
from collections import Counter
from pathlib import Path
from urllib.parse import unquote


INLINE_LINK = re.compile(r"!?\[[^\]\n]*\]\(\s*(<[^>\n]+>|[^\s)]+)(?:\s+[^)]+)?\)")
REFERENCE_LINK = re.compile(r"^\s*\[[^\]\n]+\]:\s*(<[^>\n]+>|\S+)", re.MULTILINE)
SCHEME = re.compile(r"^[a-zA-Z][a-zA-Z0-9+.-]*:")
NAVIGATION = (
    "README.md", "STATUS.md", "ROADMAP.md", "PORT_STATUS.md", "CONTRIBUTING.md",
    "docs/README.md", "docs/current-status.md", "docs/repository-layout.md",
    "docs/architecture/README.md", "docs/history/README.md", "docs/investigations/README.md",
    "docs/references/README.md", "archive/documentation/README.md",
    "docs/investigations/cuphead-0.2.3/README.md", "quasar/README.md", "quasar/BUILDING.md",
    "quasar/docs/README.md", "quasar/scripts/README.md", "quasar/tools/README.md",
    "quasar/tests/README.md", "quasar/radv-integration/README.md",
    "quasar/radv-integration/mesa-26.3-devel/README.md", "data/README.md",
    "data/devices/README.md", "packages/README.md", "packages/quasar940-adrenotools/README.md",
    "packages/quasar940-adrenotools/visual1/README.md", "reports/README.md",
    "references/README.md", "archive/README.md", "evidence/README.md",
    "tests/README.md", "tools/README.md",
)
DOCUMENT_AREAS = {"docs", "quasar", "packages", "reports", "source-analysis", "evidence", "data", "artifacts"}


def markdown_targets(source):
    source = re.sub(r"(?ms)^\s*```.*?^\s*```[^\n]*", "", source)
    source = re.sub(r"`[^`\n]*`", "", source)
    return [match.group(1).strip("<>") for regex in (INLINE_LINK, REFERENCE_LINK)
            for match in regex.finditer(source)]


def local_target(root, document, target):
    if not target or target.startswith(("#", "//")) or SCHEME.match(target):
        return None
    target = unquote(target.split("#", 1)[0].split("?", 1)[0])
    target = re.sub(r":\d+$", "", target)
    if not target:
        return None
    return ((root / target.lstrip("/")) if target.startswith("/") else
            (root / document).parent / target).resolve()


def broken_links(root, documents):
    broken = []
    checked = 0
    for document in documents:
        path = root / document
        if not path.is_file():
            continue
        for target in markdown_targets(path.read_text(encoding="utf-8-sig")):
            resolved = local_target(root, document, target)
            if resolved is None:
                continue
            checked += 1
            if not resolved.exists():
                broken.append({"document": document, "target": target})
    return checked, broken


def tracked_entries(root):
    output = subprocess.check_output(["git", "-C", str(root), "ls-files", "--stage", "-z"])
    result = []
    for entry in output.split(b"\0"):
        if entry:
            metadata, path = entry.split(b"\t", 1)
            result.append((metadata.split()[0].decode(), path.decode("utf-8")))
    return result


def audit(root):
    root = root.resolve()
    entries = tracked_entries(root)
    untracked = subprocess.check_output(
        ["git", "-C", str(root), "ls-files", "--others", "--exclude-standard", "-z"]
    ).decode("utf-8").split("\0")
    document_paths = [path for mode, path in entries if mode != "160000"] + untracked
    owned_docs = sorted({path for path in document_paths if path.endswith(".md") and (root / path).is_file()
                         and ("/" not in path or path.split("/", 1)[0] in DOCUMENT_AREAS)})
    for area in ("docs", "archive/documentation"):
        for path in root.joinpath(area).rglob("*.md"):
            relative = path.relative_to(root).as_posix()
            if relative not in owned_docs:
                owned_docs.append(relative)
    navigation = [path for path in NAVIGATION if (root / path).is_file()]
    nav_checked, nav_broken = broken_links(root, navigation)
    all_checked, all_broken = broken_links(root, sorted(set(owned_docs)))
    return {
        "schema_version": 1,
        "head": subprocess.check_output(["git", "-C", str(root), "rev-parse", "HEAD"], text=True).strip(),
        "tracked_paths": len(entries),
        "top_level_counts": dict(sorted(Counter(path.split("/", 1)[0] for _, path in entries).items())),
        "gitlinks": [path for mode, path in entries if mode == "160000"],
        "tracked_build_snapshots": sum(path.startswith("quasar/build-") for _, path in entries),
        "navigation": {"documents": len(navigation), "links_checked": nav_checked, "broken": nav_broken},
        "all_owned_documents": {"documents": len(owned_docs), "links_checked": all_checked, "broken": all_broken},
        "limitations": ["Local targets only; no HTTP requests or GPU tests.",
                        "Historical missing links are reported, not erased or fabricated.",
                        "Gitlinks counted as references; third-party contents are not audited as project code.",
                        "Markdown headings/anchors and balanced-parenthesis link syntax are not validated."],
    }


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[2])
    parser.add_argument("--output", type=Path)
    parser.add_argument("--check-navigation", action="store_true")
    args = parser.parse_args()
    result = audit(args.root)
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(json.dumps(result, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(json.dumps({"tracked_paths": result["tracked_paths"],
                      "navigation_broken": len(result["navigation"]["broken"]),
                      "historical_and_owned_broken": len(result["all_owned_documents"]["broken"])},
                     ensure_ascii=False))
    if args.check_navigation and result["navigation"]["broken"]:
        raise SystemExit(1)
