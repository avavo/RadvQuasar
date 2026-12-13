#!/usr/bin/env python3
"""Package the PR #10 BCnShim in front of an existing AdrenoTools driver ZIP."""

import argparse
import base64
import hashlib
import json
import struct
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile

ROOT = Path(__file__).resolve().parents[2]
SHIM_DIR = ROOT / "quasar/radv-integration/bcnshim-1.0.12"
SHIM_SHA256 = "4e6df07db09475572fbff730a739c3b809e207097936b252600c1cd30d5e02ea"


def check_android_arm64_elf(data, name):
    if len(data) < 64 or data[:6] != b"\x7fELF\x02\x01" or struct.unpack_from("<H", data, 18)[0] != 183:
        raise ValueError(f"{name} is not a little-endian ARM64 ELF")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("driver_zip", type=Path)
    parser.add_argument("output_zip", type=Path)
    parser.add_argument("--selector", type=Path, help="ARM64 Android HAL selector shared object")
    parser.add_argument("--shim-payload", type=Path,
                        help="ARM64 BCnShim HMI payload; defaults to the pinned PR #10 binary")
    parser.add_argument("--version", help="package version for the selector build")
    args = parser.parse_args()
    if args.output_zip.exists() or args.driver_zip.resolve() == args.output_zip.resolve():
        parser.error("choose a new output ZIP")
    if args.shim_payload:
        shim = args.shim_payload.read_bytes()
        shim_sha256 = hashlib.sha256(shim).hexdigest()
    else:
        shim = base64.b64decode((SHIM_DIR / "vulkan.samsung.so.b64").read_bytes(), validate=False)
        shim_sha256 = hashlib.sha256(shim).hexdigest()
        if shim_sha256 != SHIM_SHA256:
            raise ValueError("BCnShim hash mismatch")
    check_android_arm64_elf(shim, "BCnShim")
    with ZipFile(args.driver_zip) as source:
        entries = {info.filename: source.read(info) for info in source.infolist()}
    meta = json.loads(entries["meta.json"])
    library_name = meta["libraryName"]
    driver = entries[library_name]
    check_android_arm64_elf(driver, "driver")
    if driver[-32:-24] == b"BCNREAL:":
        raise ValueError("driver already contains a BCnShim trailer")
    trailer = b"BCNREAL:" + f"{len(shim):024d}".encode("ascii")
    if args.selector:
        selector = args.selector.read_bytes()
        check_android_arm64_elf(selector, "selector")
        entries[library_name] = selector + shim + driver + b"QSELECT:" + f"{len(shim):016x}{len(driver):016x}".encode("ascii")
    else:
        entries[library_name] = shim + driver + trailer
    if "build-info.json" in entries:
        build_info = json.loads(entries["build-info.json"])
        build_info["driver_library_sha256"] = hashlib.sha256(driver).hexdigest()
        build_info["bcnshim_sha256"] = shim_sha256
        build_info["library_sha256"] = hashlib.sha256(entries[library_name]).hexdigest()
        build_info["bcnshim_gpu_tested"] = False
        if args.selector:
            build_info["selector_sha256"] = hashlib.sha256(selector).hexdigest()
            build_info["selector_game_tested"] = False
            build_info["underlying_driver_version"] = meta["packageVersion"]
        entries["build-info.json"] = (json.dumps(build_info, ensure_ascii=False, indent=2) + "\n").encode()
    meta["name"] = (args.version if args.version else meta["name"]) + " + BCnShim 1.0.12"
    meta["packageVersion"] = args.version if args.version else meta["packageVersion"] + "-BCnShim"
    meta["description"] += " BCnShim 1.0.12 (Kirimu): BC via ASTC; build experimental."
    if args.selector:
        meta["description"] += (" Padrão: BCnShim. QUASAR_BCN=1 ou QUASAR_RAM=1 seleciona RADV. "
                                "QUASAR_BCN_FIDELITY=1, QUASAR_BCN_LOW_MEMORY=1 e "
                                "QUASAR_BCN_EXTREME_MEMORY=1 selecionam o perfil BC7 do Quasar.")
    entries["meta.json"] = (json.dumps(meta, ensure_ascii=False, indent=2) + "\n").encode()
    entries["BCnShim-PROVENIENCIA.md"] = (SHIM_DIR / "PROVENIENCIA.md").read_bytes()
    entries["BCnShim-NOTICE.txt"] = (SHIM_DIR / "NOTICE-PR.txt").read_bytes()
    entries["BCnShim-INTEGRACAO.md"] = (SHIM_DIR / "INTEGRACAO.md").read_bytes()
    entries["BCnShim-README.txt"] = (
        "BCnShim v1.0.12 (Kirimu) é um componente binário externo que intercepta texturas BC.\n"
        "Pacote experimental: o teste BC7 na 940 apresentou diferenças; veja BCnShim-INTEGRACAO.md.\n"
        "O pacote não é uma correção comprovada para o travamento do RDR2.\n"
    ).encode()
    if args.selector:
        entries["BCnShim-README.txt"] += (
            "Padrão: BCnShim. QUASAR_BCN=1: driver anterior; QUASAR_RAM=1: driver anterior com perfil de RAM comprimido.\n"
            "A seleção ocorre ao abrir o driver; configure as variáveis antes de iniciar o aplicativo.\n"
        ).encode()
    entries = {name: entries[name] for name in ("meta.json", library_name)}
    with ZipFile(args.output_zip, "x", compression=ZIP_DEFLATED, compresslevel=9) as output:
        for name, data in entries.items():
            output.writestr(name, data)
    with ZipFile(args.output_zip) as output:
        if output.testzip() is not None or output.read(library_name) != entries[library_name]:
            raise ValueError("output ZIP verification failed")
    print(json.dumps({"zip": str(args.output_zip), "shim_sha256": shim_sha256,
                      "driver_sha256": hashlib.sha256(driver).hexdigest(),
                      "fused_sha256": hashlib.sha256(entries[library_name]).hexdigest()}))


if __name__ == "__main__":
    main()
