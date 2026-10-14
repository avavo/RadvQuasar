"""Package the exact locally validated private QUASAR candidate.
Copyright 2026 Quasar. SPDX-License-Identifier: MIT
"""
import argparse
import hashlib
import json
import shutil
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path)
    parser.add_argument("evidence", type=Path)
    args = parser.parse_args()
    proof = json.loads((args.evidence / "validation.json").read_text(encoding="utf-8"))
    driver = args.build / "vulkan.quasar.so"
    probe = args.build / "vk-quasar-hints-probe"
    if proof["status"] != "PASS" or digest(driver) != proof["driver_sha256"] or digest(probe) != proof["probe_sha256"]:
        raise ValueError("Package must match the validated driver and probe")
    for mode in proof["modes"]:
        log = (args.evidence / f"{mode}.log").read_text(encoding="utf-8")
        if (args.evidence / f"{mode}.exit-code").read_text().strip() != "0" or "quasar_hints_probe=PASS" not in log:
            raise ValueError(f"Missing passing evidence for {mode}")
        if (args.evidence / f"{mode}.before.json").read_bytes() != (args.evidence / f"{mode}.after.json").read_bytes():
            raise ValueError(f"GPU error counters changed in {mode}")
    out = ROOT / "packages/quasar940-adrenotools/quasar4-experimental"
    out.mkdir(parents=True, exist_ok=True)
    target = out / "vulkan.quasar.so"
    if target.exists() and digest(target) != digest(driver):
        raise ValueError("Refusing to overwrite a different packaged candidate")
    shutil.copyfile(driver, target)
    meta = {
        "schemaVersion": 1,
        "name": "Quasar 4 extensions experimental",
        "description": "Xclipse 940: four private VK_QUASAR extensions, ABI v1, opt-in. API/ADPF/GPU probes passed. Game FPS, Eden integration and Wrapper pending.",
        "author": "Quasar contributors",
        "packageVersion": "Quasar-v0.2.6-quasar4-experimental",
        "vendor": "AMD",
        "driverVersion": "26.3.0-devel, Vulkan 1.4",
        "minApi": 34,
        "libraryName": "vulkan.quasar.so"
    }
    (out / "meta.json").write_text(json.dumps(meta, indent=2) + "\n", encoding="utf-8")
    archive = out / "Quasar-v0.2.6-quasar4-experimental.zip"
    with zipfile.ZipFile(archive, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name in ("meta.json", "vulkan.quasar.so"):
            entry = zipfile.ZipInfo(name, date_time=(2026, 10, 12, 0, 0, 0))
            entry.compress_type = zipfile.ZIP_DEFLATED
            entry.external_attr = 0o644 << 16
            z.writestr(entry, (out / name).read_bytes())
    with zipfile.ZipFile(archive) as z:
        if z.namelist() != ["meta.json", "vulkan.quasar.so"] or z.testzip() is not None:
            raise ValueError("Invalid archive contents")
        if hashlib.sha256(z.read("vulkan.quasar.so")).hexdigest() != proof["driver_sha256"]:
            raise ValueError("Packaged driver differs from device-tested driver")
    artifact = {
        "status": "EXPERIMENTAL",
        "private_abi_version": 1,
        "zip": archive.name,
        "zip_sha256": digest(archive),
        "library_sha256": digest(target),
        "library_bytes": target.stat().st_size,
        "validation": str((args.evidence.resolve() / "validation.json").relative_to(ROOT)).replace("\\", "/"),
        "source_profile": "quasar/radv-integration/magellan-quasar-hints/profile.json",
        "extension_opt_in": "RADV_QUASAR_EXPERIMENTAL_EXTENSIONS=1 or debug.radv_quasar_extensions=1",
        "active_magellan_profile_changed": False
    }
    (out / "artifact.json").write_text(json.dumps(artifact, indent=2) + "\n", encoding="utf-8")
    print(f"quasar4_package=PASS zip={archive} sha256={artifact['zip_sha256']}")

if __name__ == "__main__":
    main()
