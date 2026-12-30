"""Create a self-contained, source-only archive for the pinned Quasar build."""

import argparse
import hashlib
import json
from pathlib import Path
import stat
import subprocess
import zipfile

ROOT = Path(__file__).resolve().parents[2]
PROFILE = ROOT / "quasar/radv-integration/vendored-mesa-v058-r18/source.json"
PREFIX = "Quasar_0.5.8_rc18_source/"
EXTRA_PREFIXES = (
    ".github/workflows/",
    "docs/releases/", "docs/status/", "docs/architecture/",
    "quasar/include/", "quasar/src/", "quasar/shaders/", "quasar/scripts/",
    "quasar/tools/", "quasar/tests/", "quasar/extensions/", "quasar/pgo/940/",
    "quasar/pgo/540/", "quasar/pgo/940-r14/", "quasar/pgo/combined-540-940/",
    "quasar/third_party/", "quasar/compat/", "quasar/wine-integration/",
    "quasar/wrapper-integration/",
)
EXTRA_FILES = {
    ".gitattributes", "LICENSE", "NOTICE.md", "README.md", "CONTRIBUTORS.md",
    "PUBLIC_DISTRIBUTION.md", "ROADMAP.md", "CREDITOS.md",
    "docs/bcn-configuration.md", "docs/repository-layout.md", "docs/validation-and-evidence.md",
    "CODE_OF_CONDUCT.md", "CONTRIBUTING.md", "SECURITY.md", "meta.json",
    "CHANGELOG.md", "docs/README.md", "docs/glibc.md", "docs/status/STATUS.md",
    "docs/releases/0.5.8.md", "docs/releases/0.5.8-validation.md",
    "docs/investigations/ludashi-5-hotfix-graphics.md",
    "data/devices/SM-S926B/2026-12-28-ludashi-graphics/benchmark.json",
    "data/devices/SM-S926B/2026-12-28-ludashi-graphics/benchmark-rc9-rc11.json",
    "data/devices/SM-S926B/2026-12-28-ludashi-graphics/cube-reproduction.json",
    "docs/investigations/system-reboots-20261228.md",
    "docs/investigations/legacy-t-comparison-20261228.md",
    "docs/releases/0.5.7.md", "docs/releases/0.5.7-validation.md",
    "docs/releases/0.5.6.md", "docs/releases/0.5.6-validation.md",
    "docs/releases/0.5.6-940-benchmarks.md", "docs/releases/0.5.6-940-benchmarks.json",
    "docs/releases/0.5.5.md", "docs/releases/0.5.5-validation.md",
    "docs/releases/0.5.5-940-benchmarks.md", "docs/releases/0.5.5-940-benchmarks.json",
    "docs/releases/0.5.5-940-validation.json", "docs/releases/0.5.5-host-tests.json",
    "docs/releases/0.5.4.md", "docs/releases/0.5.4-validation.md", "docs/releases/0.5.3.md", "docs/releases/0.5.3-validation.md",
    "docs/releases/0.5.2.md", "docs/releases/0.5.2-validation.md", "packages/README.md",
    "quasar/BUILDING.md", "quasar/README.md", "quasar/meson.build",
    "quasar/meson_options.txt", "dist/THIRD_PARTY_NOTICES.txt",
    "quasar/assets/quasar-logo.jpg",
    "quasar/radv-integration/vendored-mesa-v058/source.json",
    "quasar/radv-integration/vendored-mesa-v058-r2/source.json",
    "quasar/radv-integration/vendored-mesa-v058-r4/source.json",
    "quasar/radv-integration/vendored-mesa-v058-r5/source.json",
    "quasar/radv-integration/vendored-mesa-v058-r6/source.json",
    "quasar/radv-integration/vendored-mesa-v058-r17/source.json",
    "quasar/radv-integration/vendored-mesa-v058-r18/source.json",
    "quasar/radv-integration/vendored-mesa-v058-r16/source.json",
    "quasar/radv-integration/vendored-mesa-v058-r15/source.json",
    "quasar/radv-integration/vendored-mesa-v058-r14/source.json",
    "quasar/radv-integration/vendored-mesa-v058-r13/source.json",
    "quasar/radv-integration/vendored-mesa-v058-r12/source.json",
    "quasar/radv-integration/vendored-mesa-v058-r9/source.json",
    "quasar/radv-integration/vendored-mesa-v058-r8/source.json",
    "quasar/radv-integration/vendored-mesa-v058-r7/source.json",
    "quasar/radv-integration/vendored-mesa-v058-r3/source.json",
    "quasar/radv-integration/vendored-mesa-v057/source.json",
    "quasar/radv-integration/vendored-mesa-v055/source.json",
    "quasar/radv-integration/vendored-mesa-v054/source.json",
    "quasar/radv-integration/vendored-mesa-v053/source.json",
    "quasar/radv-integration/vendored-mesa-v052/source.json",
    "quasar/docs/xclipse-920-530-review.md",
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    output = args.output.resolve()
    if output.exists():
        parser.error("Output already exists; choose a new path")
    profile = json.loads(PROFILE.read_bytes())
    files = set(profile["repository_inputs_sha256"]) | EXTRA_FILES
    # Include tracked support files only, plus this packager itself.
    staged = subprocess.check_output(
        ["git", "-C", str(ROOT), "ls-files", "--stage", "-z"]
    ).decode("utf-8").split("\0")
    modes = {}
    for entry in filter(None, staged):
        header, name = entry.split("\t", 1)
        mode = header.split()[0]
        modes[name] = mode
        if name.startswith(EXTRA_PREFIXES):
            files.add(name)
    files.update({
        "quasar/scripts/package-source-compact.py",
        "quasar/tests/memory-policy-compare.c",
        "quasar/docs/memory-policy-comparison.md",
        "quasar/scripts/compare-device-extensions.py",
        "quasar/tests/test_compare_device_extensions.py",
    "quasar/tests/test_push_constant_invalidation.py",
    })
    for name in sorted(files):
        if not (ROOT / name).is_file() and not (ROOT / name).is_symlink():
            parser.error(f"Missing source file: {name}")
    output.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(output, "x", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
        for name in sorted(files):
            path = ROOT / name
            data = str(path.readlink()).encode() if path.is_symlink() else path.read_bytes()
            mode = modes.get(name, "100644")
            info = zipfile.ZipInfo(PREFIX + name, (1980, 1, 1, 0, 0, 0))
            info.create_system = 3
            permissions = (stat.S_IFLNK | 0o777) if mode == "120000" else (
                stat.S_IFREG | (0o755 if mode == "100755" else 0o644)
            )
            info.external_attr = permissions << 16
            info.compress_type = zipfile.ZIP_DEFLATED
            archive.writestr(info, data, compresslevel=6)
    print(f"{output} files={len(files)} bytes={output.stat().st_size}")
    print("sha256=" + hashlib.sha256(output.read_bytes()).hexdigest())


if __name__ == "__main__":
    main()
