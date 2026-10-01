"""Validate P71f evidence and preserve scene logs and readback hashes."""
import argparse
import hashlib
import json
import re
import shutil
from pathlib import Path


def require(path, text):
    data = path.read_text(encoding="utf-8-sig", errors="replace")
    if text not in data:
        raise ValueError(f"Missing verdict {text!r}: {path}")
    return data


def collect(scenes, evidence):
    files = {}
    for label in ("p71b0016", "p71f-new", "p72-stock"):
        source = scenes / label
        exits = require(source / "exits.txt", "exit=")
        codes = dict(re.findall(r"(\S+) exit=(\d+)", exits))
        if len(codes) != 57 or list(codes.values()).count("0") != 52 or list(codes.values()).count("3") != 5:
            raise ValueError(f"Incomplete/failed scene cohort: {label}")
        destination = evidence / "raw" / "level1" / label
        destination.mkdir(parents=True, exist_ok=True)
        for name, code in codes.items():
            if code == "3":
                require(source / f"{name}.log", f"SCENE {name} status=SKIP")
        files[label] = {}
        for path in sorted(source.iterdir()):
            if path.suffix == ".bin":
                files[label][path.name] = {"bytes": path.stat().st_size, "sha256": hashlib.sha256(path.read_bytes()).hexdigest()}
            elif path.suffix in (".log", ".txt"):
                shutil.copy2(path, destination / path.name)
        if len(files[label]) != 220:
            raise ValueError(f"Incomplete readbacks: {label}")
    if files["p71b0016"] != files["p71f-new"]:
        raise ValueError("0016/0017 readback regression")
    stock_equal = sum(value == files["p72-stock"].get(name) for name, value in files["p71f-new"].items())
    if stock_equal != 210:
        raise ValueError(f"Stock comparison changed: {stock_equal}/220")
    final = evidence / "raw" / "final"
    policies = {}
    for label in ("old", "new", "p71e", "override"):
        data = require(final / f"policy-{label}.log", "memory_policy_audit=COLLECTED gpu_submitted=0 fps_proven=0")
        policies[label] = re.findall(r"^POLICY .+$", data, flags=re.M)
        require(final / f"opaque-{label}.log", "opaque_placed=PASS wrong=0 guard_violations=0 gpu_completed=1")
    if policies["new"] != policies["p71e"] or policies["override"] != policies["old"]:
        raise ValueError("Memory policy differs from p71e / override differs from 0016")
    new = require(final / "policy-new.log", "rmi_vendor_layout=1 (default)")
    for name in ("/dev/dma_heap/system", "/dev/dma_heap/system-uncached"):
        if f"POLICY case={name} result=-1000072003 memoryTypeBits=0x0 hostVisibleBits=0x0" not in new:
            raise ValueError("Foreign FD not rejected")
    require(final / "property-override.log", "case=/dev/dma_heap/system result=0 memoryTypeBits=0x22")
    require(final / "environment-precedence.log", "case=/dev/dma_heap/system result=-1000072003 memoryTypeBits=0x0")
    for label in ("new", "p71e"):
        require(final / f"native-dma-{label}.log", "native_dma_roundtrip=PASS wrong=0 guard_violations=0 gpu_completed=1")
    for label in ("old", "new"):
        require(evidence / "raw" / f"ahb-{label}.log", "RESUMEN: 14 PASS, 0 FAIL")
        triangle = list((evidence / "raw" / "triangle").glob(f"*-{label}.log"))
        if len(triangle) != 10:
            raise ValueError("Incomplete triangle cohort")
        for path in triangle:
            require(path, "first_triangle=PASS wrong_pixels=0 guard_violations=0 gpu_completed=1")
    require(final / "package-hal.log", "RESUMEN: 14 PASS, 0 FAIL")
    require(final / "package-hal.log", "HAL: device version=0x10000")
    require(final / "package-opaque.log", "opaque_placed=PASS wrong=0 guard_violations=0 gpu_completed=1")
    require(evidence / "raw" / "compute-abi.log", "abi_device_matrix pass=9 unsupported=3 fail=0")
    require(evidence / "raw" / "compute-p6.log", "p6_device_matrix pass=35 unsupported=2 fail=0")
    cases = ("xfb", "xfb_resume", "robust_buffer", "null_buffer", "robust_texel", "null_texel", "robust_image", "null_image", "descriptor_array_dynamic")
    dxvk = {}
    for label, passed in (("p71f-baseline", {"robust_buffer", "null_buffer", "descriptor_array_dynamic"}),
                          ("p71f-wave64", set(cases) - {"xfb", "xfb_resume"})):
        directory = evidence / "raw" / label
        exits = dict((f"{case}-{driver}", int(code)) for case, driver, code in
                     re.findall(r"(\S+) (\S+) exit=(\d+)", (directory / "exits.txt").read_text()))
        if len(exits) != 18:
            raise ValueError("Incomplete DXVK probes")
        for case in cases:
            require(directory / f"{case}-stock.log", f"dxvk_probe case={case} status=PASS")
            status = "PASS" if case in passed else "FAIL"
            require(directory / f"{case}-quasar.log", f"dxvk_probe case={case} status={status}")
            if exits[f"{case}-stock"] != 0 or exits[f"{case}-quasar"] != (0 if status == "PASS" else 1):
                raise ValueError("Unexpected DXVK probe exit")
        dxvk[label] = {"stock_pass": 9, "quasar_pass": len(passed), "known_quasar_fail": 9 - len(passed)}
    result = {"status": "PASS", "policy_matches_p71e": True, "override_matches_0016": True,
              "rmilayout_default": 1, "scene_matches_0016": 220, "scene_matches_stock": stock_equal,
              "triangle_pass": {"old": 10, "new": 10}, "AHB": "14/0", "ABI": "9/3/0", "P6": "35/2/0",
              "DXVK_probes": dxvk, "fps_32bit": "NOT TESTED", "readbacks": files}
    (evidence / "verification.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print("p71f_verification=PASS policy=p71e scenes=220/220 stock=210/220 ABI=9/3/0 P6=35/2/0 fps32=NOT_TESTED")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("scenes", type=Path)
    parser.add_argument("evidence", type=Path)
    args = parser.parse_args()
    collect(args.scenes, args.evidence)
