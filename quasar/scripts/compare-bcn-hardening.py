"""Validate BCn readbacks, native Samsung controls, query contracts and complete GPU counters."""
import argparse
import hashlib
import itertools
import json
import re
from pathlib import Path

FORMATS = ("bc1", "bc2", "bc3", "bc4", "bc5", "bc7", "bc1s", "bc2s", "bc3s",
           "bc4sn", "bc5sn", "bc6u", "bc6s", "bc7s")
VARIANTS = ("tight", "padded", "mip", "unaligned")
APIS = ("legacy", "core", "khr")
NATIVE_FORMATS = ("bc1rgb", "bc1", "bc2", "bc3", "bc1rgbs", "bc1s", "bc2s", "bc3s")
NATIVE = set(NATIVE_FORMATS)
NATIVE_VARIANTS = (*VARIANTS, "tiny")


def inspect_case(directory, name, variant, layer_directory="layer"):
    log = (directory / "probe.log").read_text(encoding="utf-8")
    if "bcn_queries=PASS" not in log or "bcn_pattern=SKIP" in log:
        raise ValueError(f"Missing query contract or skipped case: {directory}")
    match = re.search(r"^bcn_pattern=(PASS|FAIL) .*size=(\d+)x(\d+) wrong=(\d+) .*guard_violations=(\d+)", log, re.M)
    if not match:
        raise ValueError(f"Missing result: {directory}")
    status, width, height, wrong, guards = match.groups()
    if int(guards) or (name not in NATIVE and (status != "PASS" or int(wrong))):
        raise ValueError(f"Oracle/guard failure: {directory}")
    if not re.search(r"Loading layer library [^\n ]*/" + re.escape(layer_directory) + r"/(?:\./)?libbcn_layer\.so", log):
        raise ValueError(f"Layer not isolated: {directory}")
    before = (directory / "gpu-before.txt").read_bytes()
    after = (directory / "gpu-after.txt").read_bytes()
    if before != after or not all(key.encode() in before for key in ("GHG_S", "GPF_S", "GTO_S", "GCF_S", "GRH_S", "GRF_S")):
        raise ValueError(f"GPU counter change or incomplete counters: {directory}")
    pixels = (directory / f"{name}-{variant}.rgba").read_bytes()
    if len(pixels) != int(width) * int(height) * 4:
        raise ValueError(f"Readback size mismatch: {directory}")
    alpha = pixels[3::4]
    if name in {"bc1rgb", "bc1rgbs"} and any(a != 255 for a in alpha):
        raise ValueError(f"BC1 RGB alpha not opaque: {directory}")
    if name in {"bc1", "bc1s"} and any(a not in (0, 255) for a in alpha):
        raise ValueError(f"BC1 RGBA alpha not binary: {directory}")
    if name in {"bc2", "bc2s"} and any(a % 17 for a in alpha):
        raise ValueError(f"BC2 explicit alpha mismatch: {directory}")
    return pixels


def compare(stock, quasar, native_only=False, layer_directory="layer", formats=None, variants=None):
    cases = []
    api_controls = {}
    formats = formats or (NATIVE_FORMATS if native_only else FORMATS)
    variants = variants or (NATIVE_VARIANTS if native_only else VARIANTS)
    if native_only and not set(formats) <= NATIVE:
        raise ValueError("Non-native format in native-only matrix")
    for name, variant, api in itertools.product(formats, variants, APIS):
        relative = Path(f"{name}-{variant}") / api
        a = inspect_case(stock / relative, name, variant, layer_directory)
        b = inspect_case(quasar / relative, name, variant, layer_directory)
        if len(a) != len(b):
            raise ValueError(f"Driver size mismatch: {relative}")
        key = (name, variant)
        control = api_controls.setdefault(key, (a, b))
        if (a, b) != control:
            raise ValueError(f"Upload API mismatch: {relative}")
        maximum = max(abs(x - y) for x, y in zip(a, b))
        if maximum > (0 if name in NATIVE else 1):
            raise ValueError(f"Stock comparison mismatch: {relative}, max_delta={maximum}")
        cases.append(dict(format=name, variant=variant, api=api, native=name in NATIVE,
                          exact=a == b, max_delta=maximum,
                          stock_log_sha256=hashlib.sha256((stock / relative / "probe.log").read_bytes()).hexdigest(),
                          quasar_log_sha256=hashlib.sha256((quasar / relative / "probe.log").read_bytes()).hexdigest(),
                          gpu_counter_sha256=hashlib.sha256((quasar / relative / "gpu-before.txt").read_bytes()).hexdigest(),
                          stock_sha256=hashlib.sha256(a).hexdigest(), quasar_sha256=hashlib.sha256(b).hexdigest()))
    return dict(result="PASS", formats=list(formats), variants=list(variants), apis=list(APIS),
                layer_directory=layer_directory, cases=len(cases), native_exact=sum(c["native"] for c in cases),
                exact_pairs=sum(c["exact"] for c in cases), gpu_tested=1, game_tested=0, details=cases)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("stock", type=Path)
    parser.add_argument("quasar", type=Path)
    parser.add_argument("--native-only", action="store_true")
    parser.add_argument("--layer-directory", default="layer")
    parser.add_argument("--formats", nargs="+", choices=sorted(set(FORMATS) | NATIVE))
    parser.add_argument("--variants", nargs="+", choices=NATIVE_VARIANTS)
    args = parser.parse_args()
    print(json.dumps(compare(args.stock, args.quasar, args.native_only, args.layer_directory,
                             args.formats, args.variants), indent=2))


if __name__ == "__main__":
    main()
