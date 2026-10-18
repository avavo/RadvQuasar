"""Build the Wine 10 ntdll unix library (ntdll.so) for aarch64 Android with the NDK.
Copyright 2026 Quasar. SPDX-License-Identifier: MIT

Runs a small configure (header, function and member checks against the NDK sysroot),
writes config.h and unix/version.c, then compiles dlls/ntdll/unix/*.c and links ntdll.so
the way Wine's makefiles do for linux-android (-shared -Wl,-Bsymbolic -Wl,-z,defs).
"""
import argparse
import subprocess
from pathlib import Path

UNIX_SOURCES = ("cdrom.c", "debug.c", "env.c", "file.c", "loader.c", "loadorder.c", "process.c",
                "registry.c", "security.c", "serial.c", "server.c", "signal_arm64.c", "socket.c",
                "sync.c", "system.c", "tape.c", "thread.c", "virtual.c")

HEADERS = ("asm/termbits.h", "asm/types.h", "elf.h", "ifaddrs.h", "libprocstat.h", "link.h",
           "linux/cdrom.h", "linux/hdreg.h", "linux/ioctl.h", "linux/ipx.h", "linux/irda.h",
           "linux/major.h", "linux/param.h", "linux/serial.h", "linux/types.h", "linux/ucdrom.h",
           "lwp.h", "machine/cpu.h", "machine/sysarch.h", "mach/mach.h", "mntent.h", "netinet/in.h",
           "netinet/tcp.h", "netipx/ipx.h", "net/if.h", "pthread_np.h", "pwd.h", "sched.h",
           "scsi/scsi.h", "scsi/scsi_ioctl.h", "scsi/sg.h", "syscall.h", "sys/attr.h", "sys/auxv.h",
           "sys/cdio.h", "sys/conf.h", "sys/extattr.h", "sys/filio.h", "sys/modem.h", "sys/mount.h",
           "sys/mtio.h", "sys/param.h", "sys/prctl.h", "sys/queue.h", "sys/random.h",
           "sys/resource.h", "sys/scsiio.h", "sys/signal.h", "sys/statfs.h", "sys/statvfs.h",
           "sys/strtio.h", "sys/syscall.h", "sys/sysctl.h", "sys/sysinfo.h", "sys/thr.h",
           "sys/times.h", "sys/ucontext.h", "sys/uio.h", "sys/un.h", "sys/user.h", "sys/utsname.h",
           "sys/vnode.h", "sys/xattr.h", "valgrind/valgrind.h")

FUNCTIONS = ("clock_gettime", "fstatfs", "futimens", "futimes", "futimesat", "getattrlist",
             "getauxval", "getifaddrs", "getrandom", "kqueue", "pipe2", "posix_fallocate", "prctl",
             "pthread_getthreadid_np", "sched_getcpu", "sched_yield", "setproctitle", "setprogname",
             "sysinfo", "tcdrain")

# (macro, prologue, expression) compiled as "prologue; int main(void) { return sizeof(expr); }"
MEMBERS = (
    ("HAVE_STRUCT_STAT_ST_ATIM", "#include <sys/stat.h>\nstruct stat s;", "s.st_atim"),
    ("HAVE_STRUCT_STAT_ST_MTIM", "#include <sys/stat.h>\nstruct stat s;", "s.st_mtim"),
    ("HAVE_STRUCT_STAT_ST_CTIM", "#include <sys/stat.h>\nstruct stat s;", "s.st_ctim"),
    ("HAVE_STRUCT_STAT_ST_ATIMESPEC", "#include <sys/stat.h>\nstruct stat s;", "s.st_atimespec"),
    ("HAVE_STRUCT_STAT_ST_MTIMESPEC", "#include <sys/stat.h>\nstruct stat s;", "s.st_mtimespec"),
    ("HAVE_STRUCT_STAT_ST_CTIMESPEC", "#include <sys/stat.h>\nstruct stat s;", "s.st_ctimespec"),
    ("HAVE_STRUCT_STAT_ST_BIRTHTIM", "#include <sys/stat.h>\nstruct stat s;", "s.st_birthtim"),
    ("HAVE_STRUCT_STAT_ST_BIRTHTIME", "#include <sys/stat.h>\nstruct stat s;", "s.st_birthtime"),
    ("HAVE_STRUCT_STAT_ST_BIRTHTIMESPEC", "#include <sys/stat.h>\nstruct stat s;", "s.st_birthtimespec"),
    ("HAVE_STRUCT_STAT___ST_BIRTHTIM", "#include <sys/stat.h>\nstruct stat s;", "s.__st_birthtim"),
    ("HAVE_STRUCT_STAT___ST_BIRTHTIME", "#include <sys/stat.h>\nstruct stat s;", "s.__st_birthtime"),
    ("HAVE_STRUCT_SOCKADDR_IN6_SIN6_SCOPE_ID", "#include <sys/types.h>\n#include <netinet/in.h>\nstruct sockaddr_in6 s;", "s.sin6_scope_id"),
    ("HAVE_STRUCT_SOCKADDR_UN_SUN_LEN", "#include <sys/types.h>\n#include <sys/un.h>\nstruct sockaddr_un s;", "s.sun_len"),
    ("HAVE_STRUCT_IN6_PKTINFO_IPI6_ADDR", "#include <sys/types.h>\n#include <netinet/in.h>\nstruct in6_pktinfo s;", "s.ipi6_addr"),
    ("HAVE_STRUCT_MTGET_MT_BLKSIZ", "#include <sys/types.h>\n#include <sys/mtio.h>\nstruct mtget s;", "s.mt_blksiz"),
    ("HAVE_STRUCT_MTGET_MT_GSTAT", "#include <sys/types.h>\n#include <sys/mtio.h>\nstruct mtget s;", "s.mt_gstat"),
    ("HAVE_STRUCT_MTGET_MT_BLKNO", "#include <sys/types.h>\n#include <sys/mtio.h>\nstruct mtget s;", "s.mt_blkno"),
    ("HAVE_STRUCT_SYSINFO_TOTALRAM", "#include <sys/sysinfo.h>\nstruct sysinfo s;", "s.totalram"),
    ("HAVE_STRUCT_SYSINFO_MEM_UNIT", "#include <sys/sysinfo.h>\nstruct sysinfo s;", "s.mem_unit"),
    ("HAVE_SG_IO_HDR_T_INTERFACE_ID", "#include <sys/types.h>\n#include <scsi/sg.h>\nsg_io_hdr_t s;", "s.interface_id"),
    ("HAVE_SCSIREQ_T_CMD", "#include <sys/types.h>\n#include <sys/scsiio.h>\nscsireq_t s;", "s.cmd"),
    ("HAVE_REQUEST_SENSE", "#include <linux/cdrom.h>\nrequest_sense s;", "s"),
    ("HAVE___CLEAR_CACHE", "char buf[16];", "(__clear_cache( buf, buf + 16 ), 0)"),
)


def macro_name(text):
    return "HAVE_" + "".join(c.upper() if c.isalnum() else "_" for c in text)


class Compiler:
    def __init__(self, ndk, api, work):
        self.bin = ndk.resolve() / "toolchains/llvm/prebuilt/windows-x86_64/bin"
        self.cc = [str(self.bin / "clang.exe"), f"--target=aarch64-linux-android{api}"]
        self.work = work
        self.count = 0

    def works(self, source, link=False, flags=()):
        self.count += 1
        path = self.work / f"conftest{self.count}.c"
        path.write_text(source, encoding="utf-8")
        output = self.work / (f"conftest{self.count}" + ("" if link else ".o"))
        command = [*self.cc, "-D_GNU_SOURCE", *flags, str(path), "-o", str(output)]
        if not link: command.insert(len(self.cc), "-c")
        return subprocess.run(command, capture_output=True, text=True).returncode == 0


def configure(compiler, version):
    defines = {"_GNU_SOURCE": "1", "PACKAGE_VERSION": f'"{version}"'}
    for header in HEADERS:
        if compiler.works(f"#include <sys/types.h>\n#include <sys/socket.h>\n#include <{header}>\n"):
            defines[macro_name(header[:-2]) + "_H"] = "1"
    if "HAVE_SYS_SYSMACROS_H" in defines or compiler.works("#include <sys/sysmacros.h>\n"):
        defines["MAJOR_IN_SYSMACROS"] = "1"
    for function in FUNCTIONS:
        if compiler.works(f"char {function}(void);\nint main(void) {{ return {function}(); }}\n", link=True, flags=["-fno-builtin"]):
            defines[macro_name(function)] = "1"
    for macro, prologue, expression in MEMBERS:
        if compiler.works(f"{prologue}\nint main(void) {{ return sizeof({expression}); }}\n", link=True):
            defines[macro] = "1"
    return defines


def run(command, log):
    result = subprocess.run([str(x) for x in command], capture_output=True, text=True)
    log.write_text(result.stdout + result.stderr, encoding="utf-8")
    if result.returncode:
        print("\n".join((result.stdout + result.stderr).splitlines()[-30:]), flush=True)
        raise RuntimeError(f"Build failed; see {log}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("source", type=Path, help="Wine source tree (needs include/ and dlls/ntdll/)")
    parser.add_argument("build", type=Path)
    parser.add_argument("--ndk", required=True, type=Path)
    parser.add_argument("--api", type=int, default=28, help="Android API level (the Winlator ntdll.so uses 28)")
    parser.add_argument("--build-id", default="wine-10.0", help="wine_build string (git describe in Wine)")
    parser.add_argument("--prefix", default="/data/data/com.winlator.cmod/files/imagefs/opt/wine")
    parser.add_argument("--only", nargs="*", help="compile only these unix sources (no link)")
    args = parser.parse_args()
    src, build = args.source.resolve(), args.build.resolve()
    work = build / "conftest"
    work.mkdir(parents=True, exist_ok=True)
    compiler = Compiler(args.ndk, args.api, work)

    defines = configure(compiler, (src / "VERSION").read_text().split()[-1])
    config = "#ifndef __WINE_CONFIG_H\n#define __WINE_CONFIG_H\n"
    config += "".join(f"#define {name} {value}\n" for name, value in sorted(defines.items()))
    config += "#endif\n"
    (build / "config.h").write_text(config, encoding="utf-8")
    print(f"configure=PASS checks={compiler.count} defines={len(defines)}", flush=True)

    version = build / "version.c"
    version.write_text(f'const char wine_build[] = "{args.build_id}";\n', encoding="utf-8")

    common = [*compiler.cc, "-c", "-std=gnu11", "-O2", "-g", "-fPIC", "-fasynchronous-unwind-tables",
              "-fvisibility=hidden", "-fno-strict-aliasing", "-Wall", "-Wno-pragma-pack",
              "-D__WINESRC__", "-D_NTSYSTEM_", "-D_ACRTIMP=", "-DWINBASEAPI=", "-DWINE_UNIX_LIB", "-D_REENTRANT",
              "-I" + str(build), "-I" + str(src / "dlls/ntdll"), "-I" + str(src / "include")]
    loader_defs = [f'-DBINDIR="{args.prefix}/bin"', f'-DLIBDIR="{args.prefix}/lib"',
                   f'-DDATADIR="{args.prefix}/share"', f'-DSYSTEMDLLPATH=""']
    objects = []
    sources = [src / "dlls/ntdll/unix" / name for name in (args.only or UNIX_SOURCES)]
    if not args.only: sources.append(version)
    for source in sources:
        output = build / (source.stem + ".o")
        extra = loader_defs if source.name == "loader.c" else []
        run([*common, *extra, source, "-o", output], build / (source.stem + ".log"))
        objects.append(output)
    print(f"compile=PASS objects={len(objects)}", flush=True)
    if args.only: return

    run([*compiler.cc, "-shared", "-Wl,-Bsymbolic", "-Wl,-z,defs", "-Wl,-z,now", "-Wl,-soname,ntdll.so",
         *objects, "-ldl", "-o", build / "ntdll.so"], build / "link.log")
    print(f"link=PASS {build / 'ntdll.so'}", flush=True)


if __name__ == "__main__":
    main()
