"""Apply the versioned series to pristine base blobs and compare the built tree."""
import argparse
import hashlib
import io
import json
import subprocess
import tarfile
import tempfile
from pathlib import Path

BASE = "e1f3f372c4a661cd0e71a0cdafc4d469d56ecf35"
SERIES = [
    "0001-xclipse940-quasar.patch",
    "p63-in-progress-20260922/0002-p63-ctxinit940-BREAKTHROUGH.patch",
    "p65-colorexp-fix-20260923/0003-p65-colorexp-fix.patch",
    "p66-descgfxlevel-fix-20260923/0004-p66-descgfxlevel-fix.patch",
    "quasar-device-name-20260923/0005-quasar-device-name.patch",
    "p67-rasterizer-variability-20260923/0006-p67-binning-sync-diagnostics.patch",
    "p69-cachepolicy-fix-20260924/0007-p69-cachepolicy-fix.patch",
    *[f"p69c-register-layout-20260927/{name}.patch" for name in (
        "0008-p69c-cvc-init", "0009-p69c-register-layout-knobs", "0010-p69d-cvc-init-default-on",
        "0011-p69e-preamble-pm4-overflow", "0012-p69f-color-export-32abgr")],
    "p70-level1-20260927/0013-p70-level1-fixes.patch",
    "p71-level2-20260929/0014-p71-devicelocal-gtt-heap.patch",
    "p71-level2-20260929/0015-p71b-honest-bc-feature.patch",
    "rmilayout-default-20261001/0016-rmilayout-default-on.patch",
    "p71f-memory-policy-20261001/0017-p71f-foreign-dmabuf-policy.patch",
    "gta-import-va32-20261001/0018-import-va32.patch",
    "descriptor-pool-exhaustion-20261001/0019-descriptor-pool-exhaustion.patch",
    "vopd-capability-20261002/0020-honor-vopd-capability.patch",
    "delay-capability-20261002/0021-honor-delay-alu-capability.patch",
    "vertex-prolog-desc-20261002/0022-vertex-prolog-descriptor-formats.patch",
]
PROPOSED = [
    "fix-hang-940-20261003/0023-xclipse940-hang-wa.patch",
    "wrapper-driver-id-20261003/0024-xclipse-wrapper-samsung-driver-id.patch",
    "geometry-ngg-only-20261004/0025-xclipse940-ngg-only-geometry.patch",
    "scratch-base-20261005/0026-xclipse940-scratch-base.patch",
    "pws-barrier-20261005/0027-xclipse940-pws-barrier.patch",
    "preamble-lifetime-20261005/0028-xclipse-preamble-lifetime.patch",
    "prefetch-20261005/0029-xclipse940-no-cp-dma-prefetch.patch",
    "bcn-decode-20261005/0030-xclipse940-bcn-decode.patch",
    "bcn-decode-20261005/0031-bcn-decoder-specialization.patch",
    "bcn-astc-20261005/0032-xclipse940-bcn-astc.patch",
    "adpf-hints-20261006/0033-xclipse-adpf-hints.patch",
    "cpu-path-20261006/0034-xclipse-cpu-path.patch",
    "gpu-path-20261006/0035-xclipse-gpu-path-knobs.patch",
    "compiler-isa-20261006/0036-xclipse-compiler-isa.patch",
    "memory-path-20261006/0037-xclipse-memory-path.patch",
    "adpf-lifecycle-20261006/0038-xclipse-adpf-lifecycle.patch",
    "wrapper-device-name-20261006/0039-xclipse940-wrapper-device-name.patch",
]

PERF_RESTORED_SERIES = SERIES + PROPOSED[:7] + PROPOSED[10:]
EXTENSIONS1_SERIES = PERF_RESTORED_SERIES + [
    "extensions-debug-marker-20261006/0040-xclipse940-debug-marker.patch",
]
EXTENSIONS2_SERIES = EXTENSIONS1_SERIES + [
    "extensions-pipeline-properties-20261006/0041-xclipse940-pipeline-properties.patch",
]
EXTENSIONS3_SERIES = EXTENSIONS2_SERIES + [
    "extensions-barycentric-20261006/0042-xclipse940-nv-barycentric-alias.patch",
]
EXTENSIONS4_SERIES = EXTENSIONS3_SERIES + [
    "extensions-memory-20261006/0043-xclipse940-memory-descriptor-extensions.patch",
]
EXTENSIONS250_SERIES = EXTENSIONS4_SERIES + [
    "extensions-batch250-20261006/0044-xclipse940-extensions-batch250.patch",
]
EXTENSIONS250_R1_SERIES = EXTENSIONS250_SERIES + [
    "wrapper-bc-features-20261009/0045-xclipse940-wrapper-bc47-format-properties3.patch",
]
REENGINE_R8_SERIES = EXTENSIONS250_R1_SERIES + [
    "wrapper-bcn-memory-20261009/0046-xclipse940-wrapper-bcn-memory-query.patch",
    *["reengine-bcn-20261010/" + p.name for p in sorted(
        (Path(__file__).parents[1] / "radv-integration/mesa-26.3-devel/reengine-bcn-20261010").glob("*.patch"))],
]
MAGELLAN_SERIES = [
    "../magellan-940/quasar-magellan.patch",
    "../magellan-940/format-p01-20261012.patch",
    "../magellan-940/format-p23-20261012.patch",
    "../magellan-940/device-type-integrated-20261014.patch",
]


def require_tracked_source_coverage(changed_paths, replay_paths):
    omitted = sorted(set(changed_paths) - set(replay_paths))
    if omitted:
        raise ValueError(f"Tracked build inputs absent from replay patches: {omitted}")


def verify(source, delta_output=None, extra_paths=()):
    source = source.resolve()
    patches = Path(__file__).parents[1] / "radv-integration" / "mesa-26.3-devel"
    paths = set()
    for path in extra_paths:
        if Path(path).is_absolute() or ".." in Path(path).parts:
            raise ValueError(f"Unsafe extra path: {path}")
        paths.add(path)
    for name in SERIES:
        for line in (patches / name).read_text(encoding="utf-8").splitlines():
            if line.startswith("+++ b/") or line.startswith("--- a/"):
                path = line[6:].split("\t", 1)[0]
                if Path(path).is_absolute() or ".." in Path(path).parts:
                    raise ValueError(f"Unsafe patch path: {path}")
                paths.add(path)
    header = "src/amd/vulkan/radv_xclipse_ctxinit_940.h"
    paths.add(header)
    changed_build_inputs = subprocess.check_output(
        ["git", "-C", str(source), "diff", "--name-only", "--diff-filter=ACDMRT", BASE,
         "--", "src", "include", "meson.build", "meson.options", "meson_options.txt"], text=True).splitlines()
    stub = "include/android_stub/sync/sync.h"
    if stub not in paths and stub in changed_build_inputs:
        official = subprocess.check_output(["git", "-C", str(source), "show",
                                           BASE + ":include/android_stub/android/sync.h"])
        if (source / stub).read_bytes().replace(b"\r\n", b"\n") == official.replace(b"\r\n", b"\n"):
            changed_build_inputs.remove(stub)
    if delta_output:
        paths.update(changed_build_inputs)
    else:
        require_tracked_source_coverage(changed_build_inputs, paths)
    tracked = set(subprocess.check_output(["git", "-C", str(source), "ls-tree", "-r", "--name-only", BASE], text=True).splitlines())
    archive = subprocess.check_output(["git", "-C", str(source), "archive", BASE, "--", *sorted(paths & tracked)])
    with tempfile.TemporaryDirectory(prefix="quasar-series-verify-") as temporary:
        root = Path(temporary)
        symlinks = {}
        with tarfile.open(fileobj=io.BytesIO(archive)) as tar:
            for member in tar:
                if member.name not in paths:
                    continue
                target = root / member.name
                target.parent.mkdir(parents=True, exist_ok=True)
                if member.issym():
                    target.write_bytes(member.linkname.encode("utf-8"))
                    symlinks[member.name] = target.read_bytes()
                elif member.isfile():
                    target.write_bytes(tar.extractfile(member).read().replace(b"\r\n", b"\n"))
                else:
                    raise ValueError(f"Unexpected archive entry: {member.name}")
        subprocess.run(["git", "init", "-q"], cwd=root, check=True)
        subprocess.run(["git", "config", "core.symlinks", "false"], cwd=root, check=True)
        subprocess.run(["git", "config", "core.autocrlf", "false"], cwd=root, check=True)
        subprocess.run(["git", "add", "."], cwd=root, check=True)
        for path, data in symlinks.items():
            blob = subprocess.check_output(["git", "hash-object", "-w", "--stdin"], input=data, cwd=root).decode().strip()
            subprocess.run(["git", "update-index", "--cacheinfo", f"120000,{blob},{path}"], cwd=root, check=True)
        for index, name in enumerate(SERIES, 1):
            command = ["git", "-c", "core.symlinks=false", "apply"] + (["--recount"] if index == 14 else [])
            normalized = root / f".replay-{index:04d}.patch"
            normalized.write_bytes((patches / name).read_bytes().replace(b"\r\n", b"\n"))
            patch = str(normalized)
            subprocess.run(command + ["--check", patch], cwd=root, check=True)
            subprocess.run(command + [patch], cwd=root, check=True)
            if name == "p63-in-progress-20260922/0002-p63-ctxinit940-BREAKTHROUGH.patch":
                (root / header).write_bytes((patches / "p63-in-progress-20260922/radv_xclipse_ctxinit_940.h").read_bytes())
        if delta_output:
            replayed_paths = sorted(path for path in paths if (root / path).exists())
            subprocess.run(["git", "add", "--", *replayed_paths], cwd=root, check=True)
            for path in extra_paths:
                if Path(path).is_absolute() or ".." in Path(path).parts:
                    raise ValueError(f"Unsafe extra path: {path}")
            for path in sorted(paths | set(extra_paths)):
                target = root / path
                target.parent.mkdir(parents=True, exist_ok=True)
                if (source / path).exists():
                    target.write_bytes((source / path).read_bytes().replace(b"\r\n", b"\n"))
                elif target.exists():
                    target.unlink()
            indexed = set(subprocess.check_output(["git", "ls-files"], cwd=root, text=True).splitlines())
            added = [path for path in paths if (root / path).exists() and path not in indexed]
            if added:
                subprocess.run(["git", "add", "-N", "--", *sorted(added)], cwd=root, check=True)
            delta = subprocess.check_output(["git", "diff", "--no-ext-diff", "--",
                                             *sorted(paths | set(extra_paths))], cwd=root)
            delta_output.parent.mkdir(parents=True, exist_ok=True)
            delta_output.write_bytes(delta)
            return {"base": BASE, "series": SERIES, "status": "GENERATED",
                    "delta_sha256": hashlib.sha256(delta).hexdigest()}
        files = {}
        for path in sorted(paths):
            expected = (root / path).read_bytes().replace(b"\r\n", b"\n") if (root / path).exists() else None
            actual = (source / path).read_bytes().replace(b"\r\n", b"\n") if (source / path).exists() else None
            if expected != actual:
                raise ValueError(f"Built tree differs from replayed series: {path}")
            files[path] = hashlib.sha256(expected).hexdigest() if expected is not None else None
    return {"base": BASE, "series": SERIES, "status": "PASS", "files_lf_sha256": files,
            "tracked_build_input_coverage": "PASS", "tracked_changed_build_inputs": len(changed_build_inputs),
            "patch_sha256": {name: hashlib.sha256((patches / name).read_bytes()).hexdigest() for name in SERIES}}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--through", type=int, choices=tuple(range(22, 40)), default=22,
                        help="Include proposed patches through this number (default: consolidated 22)")
    parser.add_argument("--profile", choices=("perf-restored", "extensions1", "extensions2", "extensions3", "extensions4",
                                              "extensions250", "extensions250-r1", "reengine-r8", "magellan", "quasar4-integrated", "quasar4-parity", "quasar4-minimal", "quasar4-own-diag", "quasar4-own-raster", "quasar4-own-platform", "quasar4-own-common", "quasar4-own-isa", "quasar4-own-memory", "quasar4-own-runtime", "quasar4-own-runtime2", "quasar4-own-bc", "quasar4-own-port", "quasar4-own-bc2", "quasar4-own-bc3", "quasar4-own-closure", "quasar4-own-residual"),
                        help="Replay the safe performance profile or the extension candidates")
    parser.add_argument("--emit-delta", type=Path, help="Generate a mechanical patch against this replay instead of verifying")
    parser.add_argument("--extra-path", action="append", default=[], help="Explicit new source file to include in the delta")
    args = parser.parse_args()
    if args.extra_path and not args.emit_delta:
        parser.error("--extra-path requires --emit-delta")
    if args.emit_delta and args.emit_delta.resolve() == args.output.resolve():
        parser.error("Delta patch and JSON output must be different paths")
    if args.profile:
        if args.through != 22:
            parser.error("--profile cannot be combined with a non-default --through")
        if args.profile in ("quasar4-integrated", "quasar4-parity", "quasar4-minimal", "quasar4-own-diag", "quasar4-own-raster", "quasar4-own-platform", "quasar4-own-common", "quasar4-own-isa", "quasar4-own-memory", "quasar4-own-runtime", "quasar4-own-runtime2", "quasar4-own-bc", "quasar4-own-port", "quasar4-own-bc2", "quasar4-own-bc3", "quasar4-own-closure", "quasar4-own-residual"):
            manifest = json.loads((Path(__file__).parents[1] /
                ("radv-integration/magellan-" + args.profile + "/profile.json")).read_text())
            SERIES = manifest["series"][:]
        else:
            SERIES = {"perf-restored": PERF_RESTORED_SERIES, "extensions1": EXTENSIONS1_SERIES,
                      "extensions2": EXTENSIONS2_SERIES, "extensions3": EXTENSIONS3_SERIES,
                      "extensions4": EXTENSIONS4_SERIES, "extensions250": EXTENSIONS250_SERIES,
                      "extensions250-r1": EXTENSIONS250_R1_SERIES,
                      "reengine-r8": REENGINE_R8_SERIES, "magellan": MAGELLAN_SERIES}[args.profile][:]
    else:
        SERIES.extend(PROPOSED[:args.through - 22])
    result = verify(args.source, args.emit_delta, args.extra_path)
    if args.profile in ("quasar4-integrated", "quasar4-parity", "quasar4-minimal", "quasar4-own-diag", "quasar4-own-raster", "quasar4-own-platform", "quasar4-own-common", "quasar4-own-isa", "quasar4-own-memory", "quasar4-own-runtime", "quasar4-own-runtime2", "quasar4-own-bc", "quasar4-own-port", "quasar4-own-bc2", "quasar4-own-bc3", "quasar4-own-closure", "quasar4-own-residual") and not args.emit_delta:
        for key in ("files_lf_sha256", "patch_sha256"):
            if result[key] != manifest[key]:
                raise ValueError(f"Source differs from the pinned {args.profile} manifest: {key}")
    if args.profile:
        result["profile"] = args.profile
        if args.profile not in ("quasar4-integrated", "quasar4-parity", "quasar4-minimal", "quasar4-own-diag", "quasar4-own-raster", "quasar4-own-platform", "quasar4-own-common", "quasar4-own-isa", "quasar4-own-memory", "quasar4-own-runtime", "quasar4-own-runtime2", "quasar4-own-bc", "quasar4-own-port", "quasar4-own-bc2", "quasar4-own-bc3", "quasar4-own-closure", "quasar4-own-residual"):
            result["disabled_patches"] = [30, 31, 32]
    args.output.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(f"mesa_series={result['status']} patches={len(SERIES)} files={len(result.get('files_lf_sha256', {}))}")
