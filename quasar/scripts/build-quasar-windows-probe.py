"""Build an ARM64EC Windows probe with the same public API tests as Android.
Copyright 2026 Quasar. SPDX-License-Identifier: MIT
"""
import argparse
import subprocess
from pathlib import Path

def run(command, log):
    result = subprocess.run([str(x) for x in command], capture_output=True, text=True)
    log.write_text(result.stdout + result.stderr, encoding="utf-8")
    if result.returncode:
        print("\n".join((result.stdout + result.stderr).splitlines()[-24:]), flush=True)
        raise RuntimeError(f"Build failed; see {log}")

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("wine", type=Path)
    p.add_argument("build", type=Path)
    p.add_argument("headers", type=Path)
    p.add_argument("--ndk", type=Path, required=True)
    a = p.parse_args()
    wine, build = a.wine.resolve(), a.build.resolve()
    tool = a.ndk.resolve() / "toolchains/llvm/prebuilt/windows-x86_64/bin"
    module = Path(__file__).resolve().parents[1]
    flags = ["--target=arm64ec-pc-windows-msvc", "-std=gnu11", "-O2", "-fshort-wchar", "-fms-extensions", "-Wno-pragma-pack",
             "-D__WINE_PE_BUILD", "-D__WINESRC__", "-D_WIN64", "-I" + str(wine / "include/msvcrt"), "-I" + str(wine / "include"), "-I" + str(a.headers.resolve())]
    objects = []
    for name in ("vk-quasar-hints-probe.c", "vk-quasar-hints-probe-windows-entry.c"):
        obj = build / (name + ".obj")
        run([tool / "clang.exe", *flags, "-c", module / "tools" / name, "-o", obj], build / (name + "-pe.log"))
        objects.append(obj)
    run([build / "winebuild.exe", "-b", "arm64ec-w64-mingw32", "--exe", "--subsystem=console", "-F", "vk-quasar-hints-probe.exe", "-o", build / "probe-spec.s"], build / "probe-spec.log")
    run([tool / "clang.exe", "--target=arm64ec-w64-windows-gnu", "-c", build / "probe-spec.s", "-o", build / "probe-spec.obj"], build / "probe-spec-asm.log")
    objects += [build / "probe-spec.obj", build / "winecrt0-arm64ec.c.obj"]
    run([tool / "ld.lld.exe", "-flavor", "link", "/machine:arm64ec", "/entry:quasar_probe_entry", "/nodefaultlib", "/subsystem:console", "/out:" + str(build / "vk-quasar-hints-probe.exe"), *objects, build / "kernel32.lib", build / "ucrtbase.lib"], build / "probe-link.log")
    print("quasar4_windows_probe_build=PASS", flush=True)

if __name__ == "__main__":
    main()
