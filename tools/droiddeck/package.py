#!/usr/bin/env python3
"""Package separately built Android and Linux ICDs for DroidDeck import."""
import argparse
import json
from pathlib import Path
import zipfile

from build import ROOT, sha, validate_elf


def encoded(value):
    return (json.dumps(value, indent=2) + "\n").encode("utf-8")


def package(android, linux, output):
    am = json.loads((android / "build-manifest.json").read_text(encoding="utf-8"))
    lm = json.loads((linux / "build-manifest.json").read_text(encoding="utf-8"))
    if (am["target"] != "android" or lm["target"] != "linux"
            or am["sourceProfileSha256"] != lm["sourceProfileSha256"]
            or am["combinedProfileSha256"] != lm["combinedProfileSha256"]):
        raise ValueError("Both halves must come from the same source and PGO profile")
    a = android / "vulkan.quasar.so"
    l = linux / "libvulkan_radeon.so"
    for file, manifest, target in ((a, am, "android"), (l, lm, "linux")):
        validate_elf(file, target)
        if sha(file) != manifest["librarySha256"]:
            raise ValueError("Library checksum mismatch: " + target)
    manifest = {"package": "Quasar 0.5.9", "version": "0.5.9",
                "tag": "RADV-Xclipse-Quasar-059",
                "drivers": {"android": {"path": "android"}, "linux": {"path": "linux"}}}
    android_meta = json.loads((ROOT / "meta.json").read_text(encoding="utf-8-sig"))
    android_meta.update(name="Quasar 0.5.9 Android", packageVersion="Quasar-0.5.9",
                        libraryName=a.name)
    linux_meta = {"schemaVersion": 1, "kind": "linux-vulkan-icd", "name": "Quasar 0.5.9 Linux",
                  "driver": "radv", "driverVersion": "0.5.9", "libraryName": l.name,
                  "libc": "glibc", "minGlibc": "2.31", "displayBuffers": False,
                  "icd": "icd.json"}
    icd = {"file_format_version": "1.0.0", "ICD": {"library_path": "./" + l.name, "api_version": "1.4.0"}}
    files = {"manifest.json": encoded(manifest), "android/meta.json": encoded(android_meta),
             "linux/meta.json": encoded(linux_meta), "linux/icd.json": encoded(icd),
             "android/build-manifest.json": encoded(am), "linux/build-manifest.json": encoded(lm),
             "android/" + a.name: a.read_bytes(), "linux/" + l.name: l.read_bytes()}
    for name in ("LICENSE", "NOTICE.md", "dist/THIRD_PARTY_NOTICES.txt"):
        for platform in ("android", "linux"):
            files[platform + "/" + Path(name).name] = (ROOT / name).read_bytes()
    output.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(output, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as z:
        for name, data in files.items():
            z.writestr(name, data)
    with zipfile.ZipFile(output) as z:
        if z.testzip() is not None:
            raise ValueError("ZIP CRC verification failed")
    return sha(output)


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--android", type=Path, required=True)
    ap.add_argument("--linux", type=Path, required=True)
    ap.add_argument("--output", type=Path, required=True)
    args = ap.parse_args()
    print(package(args.android, args.linux, args.output), args.output)
