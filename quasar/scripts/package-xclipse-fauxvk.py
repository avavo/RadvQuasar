#!/usr/bin/env python3
"""Package the Android Xclipse compatibility candidate without claiming GPU validation."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[2]
PROFILE = ROOT / "quasar/radv-integration/vendored-mesa-v051/source.json"


def sha(data):
    return hashlib.sha256(data).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--manifest", type=Path, required=True)
    parser.add_argument("--strip", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--name", default="Quasar-v0.5.1-dev-Xclipse-FauxVK")
    args = parser.parse_args()
    if args.output.exists():
        parser.error("Output already exists")
    build = json.loads(args.manifest.read_text(encoding="utf-8-sig"))
    source = Path(build["artifact"])
    if sha(source.read_bytes()) != build["artifactSha256"].lower():
        raise ValueError("Build artifact hash does not match the build manifest")
    if sha(PROFILE.read_bytes()) != build["sourceProfileSha256"].lower():
        raise ValueError("The source profile changed after the build")
    if build["gpuTested"]:
        raise ValueError("This package expects a build without device validation")
    with tempfile.TemporaryDirectory(prefix="quasar-package-") as temp:
        library = Path(temp) / "vulkan.quasar.so"
        shutil.copyfile(source, library)
        subprocess.run([str(args.strip), "--strip-unneeded", str(library)], check=True)
        binary = library.read_bytes()
        if binary[:6] != b"\x7fELF\x02\x01" or struct.unpack_from("<HH", binary, 16) != (3, 183):
            raise ValueError("Expected a little-endian AArch64 ELF shared object")
        meta = json.loads((ROOT / "meta.json").read_text(encoding="utf-8-sig"))
        meta["name"] = meta["packageVersion"] = args.name
        meta["description"] = "Experimental Android ARM64 Xclipse compatibility candidate. GPU validation pending."
        manifest = {
            "sourceProfileSha256": build["sourceProfileSha256"].lower(),
            "sourceArtifactSha256": build["artifactSha256"].lower(),
            "librarySha256": sha(binary),
            "target": build["target"],
            "thinLto": build["thinLto"],
            "portableProfile": build["portableProfile"],
            "pgoReused": build.get("pgoReused", False),
            "pgoTrainingSourceProfileSha256": build.get("pgoTrainingSourceProfileSha256"),
            "deviceValidated": False,
        }
        entries = {
            "meta.json": (json.dumps(meta, indent=2) + "\n").encode(),
            "vulkan.quasar.so": binary,
            "build-manifest.json": (json.dumps(manifest, indent=2) + "\n").encode(),
            "SHA256SUMS.txt": (sha(binary) + "  vulkan.quasar.so\n").encode(),
            "LICENSE": (ROOT / "LICENSE").read_bytes(),
            "THIRD_PARTY_NOTICES.txt": (ROOT / "dist/THIRD_PARTY_NOTICES.txt").read_bytes(),
        }
        args.output.parent.mkdir(parents=True, exist_ok=True)
        with zipfile.ZipFile(args.output, "x", zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
            for name, data in entries.items():
                info = zipfile.ZipInfo(name, (2026, 12, 26, 0, 0, 0))
                info.compress_type = zipfile.ZIP_DEFLATED
                info.external_attr = 0o100644 << 16
                archive.writestr(info, data, compresslevel=9)
        with zipfile.ZipFile(args.output) as archive:
            if archive.testzip() is not None or sha(archive.read("vulkan.quasar.so")) != manifest["librarySha256"]:
                raise ValueError("Package verification failed")
    print(f"{args.output} sha256={sha(args.output.read_bytes())}")


if __name__ == "__main__":
    main()
