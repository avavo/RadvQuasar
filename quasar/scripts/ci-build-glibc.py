#!/usr/bin/env python3
"""Build the X11 and Wayland AArch64 Linux glibc Vulkan ICD."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import zipfile
from pgo_profile import verify_training

ROOT = Path(__file__).resolve().parents[2]
PROFILE = ROOT / 'quasar/radv-integration/vendored-mesa-v058-r14/source.json'


def run(*args):
    subprocess.run([str(arg) for arg in args], check=True, cwd=ROOT)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--zig', required=True, type=Path)
    parser.add_argument('--nm', required=True, type=Path)
    parser.add_argument('--strip', required=True, type=Path)
    parser.add_argument('--readelf', required=True, type=Path)
    parser.add_argument('--llvm-profdata', type=Path)
    parser.add_argument('--no-pgo', action='store_true', help='Build without the reused Xclipse 940 profile')
    parser.add_argument('--no-thin-lto', action='store_true', help='Build without ThinLTO')
    parser.add_argument('--output', required=True, type=Path)
    parser.add_argument('--jobs', type=int, default=4)
    args = parser.parse_args()
    output = args.output.resolve()
    if output.exists() or args.jobs < 1:
        parser.error('Use a new output directory and a positive job count')
    zig, nm, strip, readelf = (p.resolve() for p in (args.zig, args.nm, args.strip, args.readelf))
    llvm_profdata = args.llvm_profdata.resolve() if args.llvm_profdata else None
    for tool in (zig, nm, strip, readelf):
        if not tool.is_file():
            parser.error(f'Missing tool: {tool}')
    if not args.no_pgo and (llvm_profdata is None or not llvm_profdata.is_file()):
        parser.error('Pass --llvm-profdata for the default PGO-enabled release build, or use --no-pgo')
    version = subprocess.check_output([str(zig), 'version'], text=True).strip()
    if version != '0.15.2':
        parser.error('This profile requires Zig 0.15.2')
    run(sys.executable, ROOT / 'quasar/scripts/mesa-source.py')
    profile = json.loads(PROFILE.read_bytes())
    pgo_data = None
    output.mkdir(parents=True)
    ar = ROOT / 'quasar/scripts/glibc-ar.py'
    archive_command = [Path(sys.executable).as_posix(), ar.as_posix(), zig.as_posix()]
    def binary(command):
        return repr([str(x) for x in command])
    pkg_config = shutil.which('pkg-config')
    if not pkg_config:
        parser.error('pkg-config is required for the glibc cross-build')
    pkg_config_wrapper = output / 'pkg-config-zig-cross.py'
    pkg_config_wrapper.write_text(
        'import os, subprocess, sys\n'
        'env = os.environ.copy()\n'
        "env['PKG_CONFIG_ALLOW_SYSTEM_CFLAGS'] = '1'\n"
        'result = subprocess.run([%r, *sys.argv[1:]], env=env, text=True, '
        'stdout=subprocess.PIPE, stderr=subprocess.PIPE)\n' % pkg_config +
        'sys.stderr.write(result.stderr)\n'
        "sys.stdout.write(result.stdout.replace('-I/usr/include', '-idirafter /usr/include'))\n"
        'sys.exit(result.returncode)\n', encoding='utf-8')
    cross = output / 'cross.ini'
    cross.write_text(
        '[binaries]\n'
        f'c = {binary([zig.as_posix(), "cc", "-target", "aarch64-linux-gnu.2.31"])}\n'
        f'cpp = {binary([zig.as_posix(), "c++", "-target", "aarch64-linux-gnu.2.31"])}\n'
        f'ar = {binary(archive_command)}\nnm = {repr(nm.as_posix())}\n'
        f'strip = {repr(strip.as_posix())}\n'
        f'pkg-config = {binary([sys.executable, pkg_config_wrapper.as_posix()])}\n'
        "[properties]\nneeds_exe_wrapper = true\n"
        "pkg_config_libdir = ['/usr/lib/aarch64-linux-gnu/pkgconfig', '/usr/share/pkgconfig']\n"
        "[host_machine]\nsystem = 'linux'\ncpu_family = 'aarch64'\n"
        "cpu = 'aarch64'\nendian = 'little'\n", encoding='utf-8')
    native = output / 'native.ini'
    native.write_text('[binaries]\n'
                      f'c = {binary([zig.as_posix(), "cc"])}\n'
                      f'cpp = {binary([zig.as_posix(), "c++"])}\n'
                      f'ar = {binary(archive_command)}\n', encoding='utf-8')
    build = output / 'build'
    options = [
        '-Dbuildtype=release', '-Db_ndebug=true', '-Dplatforms=x11,wayland',
        '-Dvulkan-drivers=amd', '-Dgallium-drivers=[]', '-Dvulkan-layers=[]', '-Dtools=[]',
        '-Dllvm=disabled', '-Dzstd=disabled', '-Dlmsensors=disabled', '-Dperfetto=false',
        '-Dvalgrind=disabled', '-Dlibunwind=disabled', '-Dglx=disabled', '-Dgbm=disabled',
        '-Degl=disabled', '-Dgles1=disabled', '-Dgles2=disabled',
        '-Dallow-fallback-for=libdrm,perfetto', '-Dlibdrm:default_library=static',
        '-Dexpat:default_library=static', '-Dzlib:default_library=static',
        '-Dwayland-protocols:tests=false',
        # Zig 0.15.2 misparses -march=armv8.2-a alongside a versioned glibc
        # target. The equivalent CPU feature spelling keeps the glibc 2.31 ABI.
        '-Dc_args=-mcpu=generic+v8_2a -DRADV_XCLIPSE_MEM_LOG_DEFAULT=0',
        '-Dcpp_args=-mcpu=generic+v8_2a', '--force-fallback-for=expat,libdrm,zlib,wayland-protocols',
        f'-Dquasar-source-dir={ROOT / "quasar"}',
        f'-Dradv-build-id={profile["radv_build_id_override"]}',
    ]
    if not args.no_thin_lto:
        options += ['-Db_lto=true', '-Db_lto_mode=thin', '-Dallow-broken-lto=true']
    if not args.no_pgo:
        pgo = ROOT / 'quasar/pgo/940/quasar-940.profdata'
        pgo_data = verify_training(pgo, ROOT / 'quasar/pgo/940/training.json', PROFILE)
        build.mkdir()
        run(sys.executable, ROOT / 'quasar/scripts/pgo_profile.py', 'materialize',
            '--llvm-profdata', llvm_profdata, '--build', build,
            '--input', pgo, '--output', build / 'default.profdata')
        options += ['-Db_pgo=use']
    run(sys.executable, '-m', 'mesonbuild.mesonmain', 'setup', build, ROOT / 'mesa',
        '--cross-file', cross, '--native-file', native, *options)
    run('ninja', '-C', build, 'src/amd/vulkan/libvulkan_radeon.so', '-j', args.jobs)
    package = output / 'package'
    package.mkdir()
    library = package / 'libvulkan_quasar.so'
    shutil.copyfile(build / 'src/amd/vulkan/libvulkan_radeon.so', library)
    run(strip, '--strip-unneeded', library)
    data = library.read_bytes()
    if (data[:6] != b'\x7fELF\x02\x01' or struct.unpack_from('<HH', data, 16) != (3, 183)
            or b'libc.so.6\0' not in data or b'vk_icdGetInstanceProcAddr\0' not in data):
        raise RuntimeError('Output is not an AArch64 glibc Vulkan ICD')
    dynamic = subprocess.check_output([str(readelf), '-d', str(library)], text=True)
    needed = sorted(set(re.findall(r'Shared library: \[(.+?)\]', dynamic)))
    if not any(name.startswith('libwayland-client.so') for name in needed):
        raise RuntimeError('The ICD is missing its Wayland WSI dependency')
    if not any(name.startswith('libxcb.so') for name in needed):
        raise RuntimeError('The ICD is missing its X11/XCB WSI dependency')
    versions = [tuple(map(int, v)) for v in re.findall(rb'GLIBC_(\d+)\.(\d+)', data)]
    if not versions or max(versions) > (2, 31):
        raise RuntimeError('The ICD exceeds the glibc 2.31 ABI target')
    (package / 'quasar_icd.json').write_text(json.dumps({
        'file_format_version': '1.0.0', 'ICD': {
            'library_path': './libvulkan_quasar.so', 'api_version': '1.4.0'}}, indent=2) + '\n',
        encoding='utf-8')
    (package / 'README.txt').write_text(
        'Quasar 0.5.8 rc14 Linux AArch64 glibc ICD with X11 and Wayland WSI\n'
        'Extract all files together. Set VK_DRIVER_FILES to the absolute path of quasar_icd.json.\n'
        'Requires a Linux Vulkan loader, glibc 2.31 or newer, and access to the GPU render node.\n'
        'X11/XCB and Wayland client runtime libraries must be installed on the target system.\n'
        'This package is separate from the Android WSI package. Device rendering and Vulkan CTS have not been validated.\n',
        encoding='utf-8')
    shutil.copyfile(ROOT / 'LICENSE', package / 'LICENSE')
    shutil.copyfile(ROOT / 'dist/THIRD_PARTY_NOTICES.txt', package / 'THIRD_PARTY_NOTICES.txt')
    archive = output / 'Quasar_0.5.8_rc14_glibc_aarch64.zip'
    with zipfile.ZipFile(archive, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name in ('README.txt', 'quasar_icd.json', 'libvulkan_quasar.so',
                     'LICENSE', 'THIRD_PARTY_NOTICES.txt'):
            entry = zipfile.ZipInfo(name, (2026, 12, 26, 0, 0, 0))
            entry.compress_type = zipfile.ZIP_DEFLATED
            entry.external_attr = 0o100644 << 16
            z.writestr(entry, (package / name).read_bytes(), compresslevel=9)
    with zipfile.ZipFile(archive) as z:
        if z.testzip() is not None:
            raise RuntimeError('ZIP integrity check failed')
    (output / 'SHA256SUMS.txt').write_text(f'{digest(archive)}  {archive.name}\n', encoding='utf-8')
    (output / 'build-manifest.json').write_text(json.dumps({
        'target': 'aarch64-linux-gnu.2.31', 'zig': version, 'mesaCommit': profile['base'],
        'radvBuildId': profile['radv_build_id_override'], 'sourceProfileSha256': digest(PROFILE),
        'librarySha256': digest(library), 'zipSha256': digest(archive),
        'highestGlibcSymbol': '.'.join(map(str, max(versions))),
        'needed': needed, 'wsi': ['x11', 'wayland', 'headless'],
        'thinLto': not args.no_thin_lto, 'pgoEnabled': bool(pgo_data),
        'pgoTrainedOnThisSource': bool(pgo_data and
            pgo_data['sourceProfileSha256'] == digest(PROFILE)),
        'pgoReused': bool(pgo_data and pgo_data['sourceProfileSha256'] != digest(PROFILE)),
        'pgoTrainingSourceProfileSha256': pgo_data['sourceProfileSha256'] if pgo_data else None,
        'deviceValidated': False, 'vulkanCtsRun': False,
    }, indent=2) + '\n', encoding='utf-8')


if __name__ == '__main__':
    main()
