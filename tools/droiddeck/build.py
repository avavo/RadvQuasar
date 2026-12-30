#!/usr/bin/env python3
"""Build a Quasar ICD for one half of a DroidDeck driver pair on Linux."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import runpy
import shutil
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
PROFILE = ROOT / "quasar/radv-integration/vendored-mesa-v059-qas07/source.json"
COMBINED = ROOT / "quasar/pgo/combined-540-940"
SCRIPTS = ROOT / "quasar/scripts"


def sha(path):
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def run(*args):
    subprocess.run([str(a) for a in args], cwd=ROOT, check=True)


def verify_inputs():
    profile = json.loads(PROFILE.read_text(encoding="utf-8"))
    runpy.run_path(str(SCRIPTS / "mesa-source.py"))["verify"](profile)
    record = json.loads((COMBINED / "merge.json").read_text(encoding="utf-8"))
    if record["sourceProfileSha256"] != sha(PROFILE):
        compatibility = json.loads((Path(__file__).parent / "pgo-compatibility.json").read_text(encoding="utf-8"))
        if (compatibility["mergedForSourceSha256"] != record["sourceProfileSha256"]
                or compatibility["buildSourceSha256"] != sha(PROFILE)):
            raise ValueError("No recorded compatibility for this source profile")
    if record["profileSha256"] != sha(COMBINED / "quasar-540-940.profdata"):
        raise ValueError("Combined profile checksum mismatch")
    for entry, directory, name in zip(record["inputs"], ("540", "940-r14"),
                                      ("quasar-540.profdata", "quasar-940.profdata"), strict=True):
        folder = ROOT / "quasar/pgo" / directory
        training = json.loads((folder / "training.json").read_text(encoding="utf-8"))
        if (sha(folder / name) != entry["sha256"] or training["profileSha256"] != entry["sha256"]
                or training["sourceProfileSha256"] != entry["trainingSourceProfileSha256"]):
            raise ValueError("PGO provenance mismatch for " + directory)
    return profile, record


def validate_elf(path, target):
    data = path.read_bytes()
    if (data[:6] != b"\x7fELF\x02\x01" or struct.unpack_from("<HH", data, 16) != (3, 183)
            or b"vk_icdGetInstanceProcAddr\0" not in data):
        raise ValueError("Expected an AArch64 Vulkan shared ICD")
    if target == "linux":
        versions = [tuple(map(int, m)) for m in re.findall(rb"GLIBC_(\d+)\.(\d+)", data)]
        if b"libc.so.6\0" not in data or not versions or max(versions) > (2, 31):
            raise ValueError("Expected a glibc ICD compatible with glibc 2.31")
    elif b"libc.so\0" not in data or b"libc.so.6\0" in data:
        raise ValueError("Expected an Android bionic ICD")


def linux_cross(out, zig):
    def binary(command):
        return repr([str(x) for x in command])

    pkg = shutil.which("pkg-config")
    if not pkg:
        raise ValueError("pkg-config is required")
    wrapper = out / "pkg-config.py"
    wrapper.write_text(
        "import os, subprocess, sys\n"
        "env = os.environ.copy()\n"
        "env['PKG_CONFIG_ALLOW_SYSTEM_CFLAGS'] = '1'\n"
        f"p = subprocess.run([{pkg!r}, *sys.argv[1:]], env=env, text=True, capture_output=True)\n"
        "sys.stderr.write(p.stderr)\n"
        "sys.stdout.write(p.stdout.replace('-I/usr/include', '-idirafter /usr/include'))\n"
        "sys.exit(p.returncode)\n", encoding="utf-8")
    ar = [sys.executable, SCRIPTS / "glibc-ar.py", zig]
    cross = out / "cross.ini"
    cross.write_text(
        "[binaries]\n"
        f"c = {binary([zig, 'cc', '-target', 'aarch64-linux-gnu.2.31'])}\n"
        f"cpp = {binary([zig, 'c++', '-target', 'aarch64-linux-gnu.2.31'])}\n"
        f"ar = {binary(ar)}\nnm = '/usr/bin/aarch64-linux-gnu-nm'\n"
        "strip = '/usr/bin/aarch64-linux-gnu-strip'\n"
        f"pkg-config = {binary([sys.executable, wrapper])}\n"
        "[properties]\nneeds_exe_wrapper = true\n"
        "pkg_config_libdir = ['/usr/lib/aarch64-linux-gnu/pkgconfig', '/usr/share/pkgconfig']\n"
        "[host_machine]\nsystem = 'linux'\ncpu_family = 'aarch64'\n"
        "cpu = 'aarch64'\nendian = 'little'\n", encoding="utf-8")
    native = out / "native.ini"
    native.write_text("[binaries]\n" + f"c = {binary([zig, 'cc'])}\n"
                      f"cpp = {binary([zig, 'c++'])}\nar = {binary(ar)}\n", encoding="utf-8")
    return ["--cross-file", cross, "--native-file", native]


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--target", choices=("android", "linux"), required=True)
    ap.add_argument("--ndk", type=Path, required=True)
    ap.add_argument("--zig", type=Path)
    ap.add_argument("--output", type=Path, required=True)
    ap.add_argument("--jobs", type=int, default=4)
    args = ap.parse_args()
    out = args.output.resolve()
    if sys.platform != "linux" or out.exists() or args.jobs < 1:
        ap.error("Use Linux, a new output directory and a positive job count")
    ndk = args.ndk.resolve() / "toolchains/llvm/prebuilt/linux-x86_64/bin"
    for tool in ("llvm-profdata", "llvm-strip", "llvm-readelf"):
        if not (ndk / tool).is_file():
            ap.error(f"Missing NDK tool {tool}")
    profile, merge = verify_inputs()
    out.mkdir(parents=True)
    build = out / "build"
    build.mkdir()
    common = [
        "-Dbuildtype=release", "-Db_ndebug=true", "-Dvulkan-drivers=amd",
        "-Dgallium-drivers=[]", "-Dvulkan-layers=[]", "-Dtools=[]",
        "-Dllvm=disabled", "-Dzstd=disabled", "-Dlmsensors=disabled",
        "-Dperfetto=false", "-Dglx=disabled", "-Dgbm=disabled", "-Degl=disabled",
        "-Dgles1=disabled", "-Dgles2=disabled", "-Dlibunwind=disabled", "-Dvalgrind=disabled",
        "-Dlibdrm:default_library=static", "-Dexpat:default_library=static", "-Dzlib:default_library=static",
        f"-Dquasar-source-dir={ROOT / 'quasar'}", f"-Dradv-build-id={profile['radv_build_id_override']}",
        "-Db_lto=true", "-Db_lto_mode=thin", "-Dallow-broken-lto=true", "-Db_pgo=use",
    ]
    if args.target == "android":
        cross = out / "cross.ini"
        cross.write_text("[binaries]\n" + "".join(
            f"{key} = '{ndk / name}'\n" for key, name in
            (("c", "aarch64-linux-android34-clang"), ("cpp", "aarch64-linux-android34-clang++"),
             ("ar", "llvm-ar"), ("nm", "llvm-nm"), ("strip", "llvm-strip"))) +
            "[built-in options]\ncpp_link_args = ['-static-libstdc++']\n"
            "[properties]\nneeds_exe_wrapper = true\n"
            "[host_machine]\nsystem = 'android'\ncpu_family = 'aarch64'\n"
            "cpu = 'aarch64'\nendian = 'little'\n", encoding="utf-8")
        machine = ["--cross-file", cross]
        options = ["-Dplatforms=android", "-Dplatform-sdk-version=34", "-Dandroid-stub=true",
                   "-Dandroid-strict=false", "-Dandroid-libbacktrace=disabled",
                   "-Dallow-fallback-for=libdrm,perfetto", "--force-fallback-for=expat,libdrm,zlib",
                   "-Dc_args=-march=armv8.2-a -DRADV_XCLIPSE_MEM_LOG_DEFAULT=0", "-Dcpp_args=-march=armv8.2-a"]
    else:
        if not args.zig or not args.zig.is_file():
            ap.error("Linux build requires Zig 0.15.2")
        zig = args.zig.resolve()
        if subprocess.check_output([str(zig), "version"], text=True).strip() != "0.15.2":
            ap.error("Linux build requires Zig 0.15.2")
        machine = linux_cross(out, zig)
        options = ["-Dplatforms=x11,wayland", "-Dwayland-protocols:tests=false",
                   "-Dallow-fallback-for=libdrm,perfetto",
                   "--force-fallback-for=expat,libdrm,zlib,wayland-protocols",
                   "-Dc_args=-mcpu=generic+v8_2a -DRADV_XCLIPSE_MEM_LOG_DEFAULT=0",
                   "-Dcpp_args=-mcpu=generic+v8_2a"]
    run(sys.executable, SCRIPTS / "pgo_profile.py", "materialize", "--llvm-profdata", ndk / "llvm-profdata",
        "--build", build, "--input", COMBINED / "quasar-540-940.profdata", "--output", build / "default.profdata")
    run(sys.executable, "-m", "mesonbuild.mesonmain", "setup", build, ROOT / "mesa", *machine, *common, *options)
    run("ninja", "-C", build, "src/amd/vulkan/libvulkan_radeon.so", "-j", args.jobs)
    library = out / ("vulkan.quasar.so" if args.target == "android" else "libvulkan_radeon.so")
    shutil.copyfile(build / "src/amd/vulkan/libvulkan_radeon.so", library)
    strip = ndk / "llvm-strip" if args.target == "android" else Path("/usr/bin/aarch64-linux-gnu-strip")
    run(strip, "--strip-unneeded", library)
    validate_elf(library, args.target)
    manifest = {"target": args.target, "architecture": "aarch64", "librarySha256": sha(library),
                "sourceProfileSha256": sha(PROFILE), "mesaCommit": profile["base"],
                "combinedProfileSha256": merge["profileSha256"], "pgoReused": True,
                "thinLto": True, "deviceValidated": False}
    (out / "build-manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(manifest, indent=2))


if __name__ == "__main__":
    main()
