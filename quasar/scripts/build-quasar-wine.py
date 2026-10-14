"""Build Wine 10 QUASAR Vulkan bridge components with local Windows toolchains.
Copyright 2026 Quasar. SPDX-License-Identifier: MIT
"""
import argparse
import subprocess
import struct
from pathlib import Path

def run(command, log):
    result = subprocess.run([str(x) for x in command], capture_output=True, text=True)
    log.write_text(result.stdout + result.stderr, encoding="utf-8")
    if result.returncode:
        print("\n".join((result.stdout + result.stderr).splitlines()[-24:]), flush=True)
        raise RuntimeError(f"Build failed; see {log}")

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("build", type=Path)
    parser.add_argument("--ndk", required=True, type=Path)
    parser.add_argument("--zig", required=True, type=Path)
    parser.add_argument("--target-libs", required=True, type=Path)
    args = parser.parse_args()
    src, build = args.source.resolve(), args.build.resolve()
    build.mkdir(parents=True, exist_ok=True)
    config = '''#ifndef __WINE_CONFIG_H
#define __WINE_CONFIG_H
#define PACKAGE_VERSION "10.0-quasar4"
#define EXEEXT ".exe"
#define HAVE_UNISTD_H 1
#define HAVE_STDINT_H 1
#define HAVE_SYS_TYPES_H 1
#define HAVE_SYS_TIME_H 1
#define HAVE_SYS_SYSCALL_H 1
#define HAVE_PTHREAD_H 1
#define HAVE_GETOPT_LONG 1
#define HAVE_GETAUXVAL 1
#define HAVE_SYS_AUXV_H 1
#define HAVE_DLFCN_H 1
#define HAVE_DLOPEN 1
#define SONAME_LIBVULKAN "libvulkan.so"
#endif
'''
    (build / "config.h").write_text(config, encoding="utf-8")
    host_prefix = build / "host-prefix.h"
    host_prefix.write_text('#include <stddef.h>\n#include <stdio.h>\n#include <stdlib.h>\n#define __fastfail quasar_tool_fastfail\n', encoding="utf-8")
    host_files = [src / "tools/winebuild" / n for n in ("import.c", "main.c", "parser.c", "relay.c", "res16.c", "res32.c", "spec16.c", "spec32.c", "utils.c")]
    run([args.zig, "cc", "-target", "x86_64-windows-gnu", "-O2", "-include", host_prefix, "-I" + str(build), "-I" + str(src / "include"),
         "-I" + str(src / "tools/winebuild"), *host_files, "-o", build / "winebuild.exe"], build / "winebuild-host.log")
    print("winebuild_host=PASS", flush=True)
    tool = args.ndk.resolve() / "toolchains/llvm/prebuilt/windows-x86_64/bin"
    common = ["-std=gnu11", "-O2", "-fPIC", "-fshort-wchar", "-D__WINESRC__", "-D_WIN64", "-DWINE_UNIX_LIB",
              "-I" + str(build), "-I" + str(src / "include"), "-I" + str(src / "dlls/winevulkan")]
    objects = []
    for name in ("vulkan.c", "vulkan_thunks.c"):
        output = build / (name + ".o")
        run([tool / "aarch64-linux-android34-clang.cmd", *common, "-c", src / "dlls/winevulkan" / name, "-o", output], build / (name + ".log"))
        objects.append(output)
    run([tool / "aarch64-linux-android34-clang.cmd", "-shared", *objects, "-L" + str(args.target_libs.resolve()),
         args.target_libs / "ntdll.so", args.target_libs / "win32u.so", "-ldl", "-Wl,-soname,winevulkan.so", "-Wl,--no-undefined", "-o", build / "winevulkan.so"], build / "unix-link.log")
    print("quasar4_wine_unix=PASS", flush=True)
    pe = ["--target=arm64ec-pc-windows-msvc", "-std=gnu11", "-O2", "-D__WINE_PE_BUILD", "-D__WINESRC__", "-D_WIN64", "-D_DLL", "-fshort-wchar", "-fms-extensions", "-Wno-pragma-pack",
          "-I" + str(build), "-I" + str(src / "include/msvcrt"), "-I" + str(src / "include"), "-I" + str(src / "dlls/winevulkan")]
    pe_objects = []
    sources = [("winevulkan", "loader.c"), ("winevulkan", "loader_thunks.c"),
               ("winecrt0", "unix_lib.c"), ("winecrt0", "debug.c"), ("winecrt0", "arm64ec.c"),
               ("winecrt0", "stub.c"), ("winecrt0", "crt_dllmain.c")]
    for folder, name in sources:
        output = build / (folder + "-" + name + ".obj")
        run([tool / "clang.exe", *pe, "-c", src / "dlls" / folder / name, "-o", output], build / (folder + "-" + name + "-pe.log"))
        pe_objects.append(output)
    run([build / "winebuild.exe", "-b", "arm64ec-w64-mingw32", "--dll", "-F", "winevulkan.dll", "-E", (src / "dlls/winevulkan/winevulkan.spec").as_posix(), "-o", build / "winevulkan-spec.s"], build / "spec.log")
    spec_object = build / "winevulkan-spec.obj"
    run([tool / "clang.exe", "--target=arm64ec-w64-windows-gnu", "-c", build / "winevulkan-spec.s", "-o", spec_object], build / "spec-asm.log")
    pe_objects.append(spec_object)
    libraries = []
    for name in ("user32", "gdi32", "advapi32", "setupapi", "win32u", "kernel32", "ntdll", "ucrtbase"):
        spec = src / "dlls" / name / (name + ".spec")
        definition, library = build / (name + ".def"), build / (name + ".lib")
        run([build / "winebuild.exe", "-b", "arm64ec-w64-mingw32", "--def", "-F", name + ".dll", "-E", spec.as_posix(), "-o", definition], build / (name + "-def.log"))
        run([tool / "llvm-dlltool.exe", "-m", "arm64ec", "-d", definition, "-l", library], build / (name + "-import.log"))
        libraries.append(library)
    # Emit the RCDATA resource from winevulkan.rc so DllRegisterServer retains
    # the real ICD JSON. The file follows the standard Win32 .res encoding.
    data = (src / "dlls/winevulkan/winevulkan.json").read_bytes()
    empty = struct.pack("<IIHHHHIHHII", 0, 32, 0xffff, 0, 0xffff, 0, 0, 0, 0, 0, 0)
    identifiers = struct.pack("<HH", 0xffff, 10) + "WINEVULKAN_JSON\0".encode("utf-16-le")
    identifiers += b"\0" * (-len(identifiers) % 4)
    header = struct.pack("<II", len(data), 8 + len(identifiers) + 16) + identifiers + struct.pack("<IHHII", 0, 0x30, 0x409, 0, 0)
    resource = build / "winevulkan.res"
    resource.write_bytes(empty + header + data + b"\0" * (-len(data) % 4))
    run([tool / "ld.lld.exe", "-flavor", "link", "/dll", "/machine:arm64ec", "/entry:DllMainCRTStartup", "/nodefaultlib", "/subsystem:windows", "/out:" + str(build / "winevulkan.dll"), *pe_objects, *libraries, resource], build / "pe-link.log")
    run([build / "winebuild.exe", "--builtin", build / "winevulkan.dll"], build / "builtin.log")
    print("quasar4_wine_pe=PASS", flush=True)

if __name__ == "__main__":
    main()
