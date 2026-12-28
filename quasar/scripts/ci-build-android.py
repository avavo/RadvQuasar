#!/usr/bin/env python3
"""Build the pinned Quasar Android ARM64 release on a Linux CI host."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import zipfile
from pgo_profile import verify_training

ROOT = Path(__file__).resolve().parents[2]
PROFILE = ROOT / 'quasar/radv-integration/vendored-mesa-v058-r10/source.json'


def run(*args, **kwargs):
    subprocess.run([str(x) for x in args], check=True, **kwargs)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--ndk', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--jobs', type=int, default=4)
    parser.add_argument('--no-thin-lto', action='store_true', help='Disable experimental ThinLTO')
    parser.add_argument('--no-pgo', action='store_true', help='Disable the bundled Xclipse 940 profile')
    parser.add_argument('--bc5-compact', action='store_true', help='Build the lossy Xclipse 940 BC5 ASTC comparison variant')
    args = parser.parse_args()
    if sys.platform != 'linux' or args.jobs < 1:
        parser.error('Use a Linux host and a positive job count')
    if args.bc5_compact and (args.no_pgo or args.no_thin_lto):
        parser.error('The BC5 compact comparison build requires PGO and ThinLTO')
    out = args.output.resolve()
    if out.exists():
        parser.error('The output directory must be new')
    toolchain = args.ndk.resolve() / 'toolchains/llvm/prebuilt/linux-x86_64/bin'
    tools = {k: toolchain / v for k, v in {'c': 'aarch64-linux-android34-clang',
             'cpp': 'aarch64-linux-android34-clang++', 'ar': 'llvm-ar',
             'nm': 'llvm-nm', 'strip': 'llvm-strip', 'readelf': 'llvm-readelf'}.items()}
    for tool in tools.values():
        if not tool.is_file():
            parser.error(f'Missing NDK tool: {tool}')
    run(sys.executable, ROOT / 'quasar/scripts/mesa-source.py', cwd=ROOT)
    profile = json.loads(PROFILE.read_bytes())
    out.mkdir(parents=True)
    cross = out / 'cross.ini'
    cross.write_text('[binaries]\n' + ''.join(f"{k} = '{tools[k]}'\n" for k in ('c','cpp','ar','nm','strip')) +
                     "[built-in options]\ncpp_link_args = ['-static-libstdc++']\n"
                     "[properties]\nneeds_exe_wrapper = true\n"
                     "[host_machine]\nsystem = 'android'\ncpu_family = 'aarch64'\ncpu = 'aarch64'\nendian = 'little'\n",
                     encoding='utf-8')
    build = out / 'build'
    options = ['-Dbuildtype=release', '-Db_ndebug=true', '-Dplatforms=android',
               '-Dplatform-sdk-version=34', '-Dandroid-stub=true', '-Dandroid-strict=false',
               '-Dandroid-libbacktrace=disabled', '-Dvulkan-drivers=amd', '-Dgallium-drivers=[]',
               '-Dvulkan-layers=[]', '-Dtools=[]', '-Dllvm=disabled', '-Dzstd=disabled',
               '-Dlmsensors=disabled', '-Dperfetto=false', '-Dglx=disabled', '-Dgbm=disabled',
               '-Degl=disabled', '-Dgles1=disabled', '-Dgles2=disabled',
               '-Dallow-fallback-for=libdrm,perfetto', '-Dlibdrm:default_library=static',
               '-Dexpat:default_library=static', '-Dzlib:default_library=static',
               '-Dc_args=-march=armv8.2-a -DRADV_XCLIPSE_MEM_LOG_DEFAULT=0' +
               (' -DQUASAR_940_BC5_ASTC_DEFAULT=1' if args.bc5_compact else ''),
               '-Dcpp_args=-march=armv8.2-a', '--force-fallback-for=expat,libdrm,zlib',
               f'-Dquasar-source-dir={ROOT / "quasar"}', f'-Dradv-build-id={profile["radv_build_id_override"]}']
    if not args.no_thin_lto:
        options += ['-Db_lto=true', '-Db_lto_mode=thin', '-Dallow-broken-lto=true']
    use_pgo = not args.no_pgo and not args.no_thin_lto
    training = None
    if use_pgo:
        pgo = ROOT / 'quasar/pgo/940/quasar-940.profdata'
        training = verify_training(pgo, ROOT / 'quasar/pgo/940/training.json', PROFILE)
        build.mkdir()
        run(sys.executable, ROOT / 'quasar/scripts/pgo_profile.py', 'materialize',
            '--llvm-profdata', toolchain / 'llvm-profdata', '--build', build,
            '--input', pgo, '--output', build / 'default.profdata')
        options += ['-Db_pgo=use']
    run(sys.executable, '-m', 'mesonbuild.mesonmain', 'setup', build, ROOT / 'mesa',
        '--cross-file', cross, *options, cwd=ROOT)
    run('ninja', '-C', build, 'src/amd/vulkan/libvulkan_radeon.so', '-j', args.jobs, cwd=ROOT)
    package = out / 'package'
    package.mkdir()
    library = package / 'vulkan.quasar.so'
    shutil.copyfile(build / 'src/amd/vulkan/libvulkan_radeon.so', library)
    header = subprocess.check_output([str(tools['readelf']), '-h', str(library)], text=True)
    if 'AArch64' not in header or 'DYN' not in header:
        raise RuntimeError('Output is not an AArch64 shared object')
    run(tools['strip'], '--strip-unneeded', library)
    variant = 'BC5Compact' if args.bc5_compact else (None if use_pgo else ('NoThinLTO' if args.no_thin_lto else 'NoPGO'))
    if variant:
        meta = json.loads((ROOT / 'meta.json').read_text(encoding='utf-8-sig'))
        meta['name'] = meta['packageVersion'] = f'Quasar-v0.5.8-rc10-{variant}'
        meta['description'] = ('Quasar 0.5.8 Xclipse 940 BC5 ASTC comparison build; lossy texture conversion.'
                               if args.bc5_compact else f'Quasar 0.5.8 Android ARM64 {variant} build.')
        (package / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n', encoding='utf-8')
    else:
        shutil.copyfile(ROOT / 'meta.json', package / 'meta.json')
    digest = hashlib.sha256(library.read_bytes()).hexdigest()
    suffix = f'_{variant}' if variant else ''
    package_archive = out / f'Quasar_0.5.8_rc10{suffix}.zip'
    with zipfile.ZipFile(package_archive, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        for name, source in (('meta.json', package / 'meta.json'),
                             ('vulkan.quasar.so', library), ('LICENSE', ROOT / 'LICENSE'),
                             ('THIRD_PARTY_NOTICES.txt', ROOT / 'dist/THIRD_PARTY_NOTICES.txt')):
            entry = zipfile.ZipInfo(name, (2026, 12, 26, 0, 0, 0))
            entry.compress_type = zipfile.ZIP_DEFLATED
            entry.external_attr = 0o100644 << 16
            archive.writestr(entry, source.read_bytes(), compresslevel=9)
    zip_digest = hashlib.sha256(package_archive.read_bytes()).hexdigest()
    (out / 'SHA256SUMS.txt').write_text(
        f'{digest}  vulkan.quasar.so\n{zip_digest}  {package_archive.name}\n', encoding='utf-8')
    profile_digest = hashlib.sha256(PROFILE.read_bytes()).hexdigest()
    (out / 'build-manifest.json').write_text(json.dumps({'mesaCommit': profile['base'],
        'sourceProfileSha256': profile_digest, 'librarySha256': digest, 'zipSha256': zip_digest,
        'target': 'aarch64-linux-android34', 'thinLto': not args.no_thin_lto,
        'pgoEnabled': use_pgo, 'bc5CompactDefaultOverride': args.bc5_compact,
        'pgoTrained': bool(training and training['sourceProfileSha256'] == profile_digest),
        'pgoReused': bool(training and training['sourceProfileSha256'] != profile_digest),
        'pgoTrainingSourceProfileSha256': training['sourceProfileSha256'] if training else None,
        'deviceValidated': False}, indent=2) + '\n', encoding='utf-8')


if __name__ == '__main__':
    main()
