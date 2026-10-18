"""Build the prepared QUASAR Wrapper with the Android NDK on Windows.
Copyright 2026 Quasar. SPDX-License-Identifier: MIT

Requires the pinned shims archive and copies of libraries already installed
in the target Winlator imagefs. Never modifies the device or a system SDK.
"""
import argparse
import hashlib
import json
import os
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("build", type=Path)
    parser.add_argument("--shims", required=True, type=Path)
    parser.add_argument("--device-libs", required=True, type=Path)
    parser.add_argument("--ndk", required=True, type=Path)
    parser.add_argument("--python-packages", required=True, type=Path)
    parser.add_argument("--glslang", required=True, type=Path)
    parser.add_argument("--android-strict", action=argparse.BooleanOptionalAction, default=True)
    args = parser.parse_args()
    source, build = args.source.resolve(), args.build.resolve()
    build.mkdir(parents=True, exist_ok=True)
    # Git/GitHub symlink entries materialize as a path string on Windows.
    sync_header = source / "include/android_stub/sync/sync.h"
    if sync_header.read_text().strip() == "../android/sync.h":
        sync_header.write_bytes((source / "include/android_stub/android/sync.h").read_bytes())
    for link in (source / "src/vulkan/wrapper").glob("*.py"):
        value = link.read_text().strip()
        if len(value) < 100 and value.startswith("../") and value.endswith(".py"):
            target = (link.parent / value).resolve()
            target.relative_to(source)
            link.write_bytes(target.read_bytes())
    stub_meson = source / "src/android_stub/meson.build"
    stub_text = stub_meson.read_text(encoding="utf-8")
    if "stub_libs += static_library(" in stub_text:
        stub_meson.write_text(stub_text.replace("stub_libs += static_library(", "stub_libs += shared_library("), encoding="utf-8", newline="\n")
    shims = build / "shims"
    with zipfile.ZipFile(args.shims) as z:
        for item in z.infolist():
            parts = Path(item.filename).parts
            if Path(item.filename).is_absolute() or ".." in parts or not parts or parts[0] != "shims":
                raise ValueError(f"Unsafe shim path {item.filename}")
            if item.is_dir():
                continue
            target = build / item.filename
            target.parent.mkdir(parents=True, exist_ok=True)
            if not target.exists():
                target.write_bytes(z.read(item))
    for library in args.device_libs.glob("*.so"):
        (shims / library.name).write_bytes(library.read_bytes())
    adreno = shims / "include/adrenotools/driver.h"
    adreno.parent.mkdir(parents=True, exist_ok=True)
    adreno.write_text('''#pragma once
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif
enum { ADRENOTOOLS_DRIVER_CUSTOM = 1, ADRENOTOOLS_DRIVER_FILE_REDIRECT = 2, ADRENOTOOLS_DRIVER_GPU_MAPPING_IMPORT = 4 };
void *adrenotools_open_libvulkan(int, int, const char *, const char *, const char *, const char *, const char *, void **);
#ifdef __cplusplus
}
#endif
''', encoding="utf-8")
    for name, library, version in [("x11", "X11", "1.8.10"), ("xext", "Xext", "1.3.6")]:
        (shims / (name + ".pc")).write_text(f"Name: {name}\nDescription: Target imagefs library\nVersion: {version}\nLibs: -l{library}\nCflags:\n")
    # Use the target's already installed shared adrenotools instead of fetching
    # an unpinned recursive Git subproject at configure time.
    meson = source / "src/vulkan/wrapper/meson.build"
    text = meson.read_text(encoding="utf-8")
    begin = text.find("adrenotools_subproj = subproject('libadrenotools')")
    if begin >= 0:
        end = text.index("wrapper_files = files(", begin)
        text = text[:begin] + "adrenotools_dep = cpp.find_library('adrenotools', dirs : ['" + shims.as_posix() + "'])\n\n" + text[end:]
        meson.write_text(text, encoding="utf-8", newline="\n")
    toolchain = args.ndk.resolve() / "toolchains/llvm/prebuilt/windows-x86_64/bin"
    q = lambda p: "'" + Path(p).as_posix() + "'"
    cross = build / "cross.ini"
    includes = ["-D__TERMUX__", "-DHAVE_STRUCT_TIMESPEC", "-DHAVE_DLFCN_H", "-DSYS_memfd_create=__NR_memfd_create", "-I" + (shims / "include").as_posix(), "-include", "fcntl.h", "-include", "time.h", "-include", "sys/syscall.h", "-include", "asm/unistd.h", "-include", "linux/kcmp.h", "-include", "unistd.h"]
    cross.write_text("\n".join([
        "[binaries]", "c = " + q(toolchain / "aarch64-linux-android34-clang.cmd"),
        "cpp = " + q(toolchain / "aarch64-linux-android34-clang++.cmd"),
        "ar = " + q(toolchain / "llvm-ar.exe"), "strip = " + q(toolchain / "llvm-strip.exe"), "nm = " + q(toolchain / "llvm-nm.exe"), "python3 = " + q(sys.executable),
        "pkg-config = [" + q(sys.executable) + ", " + q(Path(__file__).with_name("wrapper-shim-pkgconfig.py")) + ", " + q(shims) + "]",
        "[host_machine]", "system = 'android'", "cpu_family = 'aarch64'", "cpu = 'aarch64'", "endian = 'little'",
        "[properties]", "needs_exe_wrapper = true",
        "[built-in options]", "c_args = " + repr(includes), "cpp_args = " + repr(includes),
        "c_link_args = ['-L" + shims.as_posix() + "', '-landroid-shmem']",
        "cpp_link_args = ['-static-libstdc++', '-L" + shims.as_posix() + "', '-landroid-shmem']", ""
    ]), encoding="ascii")
    native = build / "native.ini"
    native.write_text("[binaries]\npython3 = " + q(sys.executable) + "\nc = ['C:/Users/usuario/tools/zigx/zig-x86_64-windows-0.15.2/zig.exe', 'cc']\ncpp = ['C:/Users/usuario/tools/zigx/zig-x86_64-windows-0.15.2/zig.exe', 'c++']\nar = " + q(toolchain / "llvm-ar.exe") + "\n", encoding="ascii")
    env = os.environ.copy()
    tool_bin = build / "tool-bin"
    tool_bin.mkdir(exist_ok=True)
    shutil.copyfile(sys.executable, tool_bin / "python3.exe")
    env["PYTHONHOME"] = str(Path(sys.executable).parent)
    env["PYTHONPATH"] = str(args.python_packages.resolve()) + os.pathsep + env.get("PYTHONPATH", "")
    env["PATH"] = str(tool_bin) + os.pathsep + str(Path(sys.executable).parent) + os.pathsep + str(args.glslang.resolve()) + os.pathsep + str(args.python_packages.resolve() / "bin") + os.pathsep + env.get("PATH", "")
    setup = [sys.executable, "-m", "mesonbuild.mesonmain", "setup", str(build), str(source), "--cross-file", str(cross), "--native-file", str(native),
             "-Dbuildtype=release", "-Db_ndebug=true", "-Dcpp_rtti=false", "-Dgbm=disabled", "-Dopengl=false",
             "-Dllvm=disabled", "-Dshared-llvm=disabled", "-Dplatforms=x11,android", "-Dplatform-sdk-version=34",
             "-Dandroid-stub=true", "-Dandroid-strict=" + str(args.android_strict).lower(), "-Dandroid-libbacktrace=disabled", "-Dgallium-drivers=[]", "-Dxmlconfig=disabled",
             "-Dvulkan-drivers=wrapper", "-Dvulkan-layers=[]", "-Dtools=[]", "-Dglx=disabled", "-Degl=disabled",
             "-Dgles1=disabled", "-Dgles2=disabled", "-Dzstd=disabled", "-Dlibunwind=disabled", "-Dlmsensors=disabled",
             "-Dc_args=" + repr(includes), "-Dcpp_args=" + repr(includes)]
    if (build / "build.ninja").exists():
        setup.append("--reconfigure")
    subprocess.run(setup, env=env, check=True)
    ninja = args.python_packages.resolve() / "bin/ninja.exe"
    subprocess.run([str(ninja), "-C", str(build), "src/vulkan/wrapper/libvulkan_wrapper.so", "-j", "4"], env=env, check=True)
    binary = build / "src/vulkan/wrapper/libvulkan_wrapper.so"
    subprocess.run([str(toolchain / "llvm-strip.exe"), "--strip-unneeded", "-o", str(build / "libvulkan_wrapper.so"), str(binary)], check=True)
    dynamic = subprocess.check_output([str(toolchain / "llvm-readelf.exe"), "-d", str(build / "libvulkan_wrapper.so")], text=True)
    symbols = subprocess.check_output([str(toolchain / "llvm-readelf.exe"), "--dyn-syms", "--wide", str(build / "libvulkan_wrapper.so")], text=True)
    for name in ("libnativewindow.so", "libhardware.so", "libsync.so", "liblog.so", "libcutils.so"):
        if "Shared library: [" + name + "]" not in dynamic:
            raise RuntimeError("Wrapper must load the real Android library: " + name)
    for name in ("AHardwareBuffer_allocate", "AHardwareBuffer_describe", "hw_get_module", "property_get"):
        rows = [line for line in symbols.splitlines() if line.split() and line.split()[-1].split("@")[0] == name]
        if not rows or any(" UND " not in row for row in rows):
            raise RuntimeError("Wrapper contains an Android stub or lacks an import: " + name)
    print("quasar4_wrapper_build=PASS", hashlib.sha256((build / "libvulkan_wrapper.so").read_bytes()).hexdigest())

if __name__ == "__main__":
    main()
