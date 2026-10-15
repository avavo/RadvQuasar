"""Compile the actual raster module against Mesa NIR and its debug validator."""
import argparse
import hashlib
import json
from pathlib import Path
import shlex
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('source', type=Path)
p.add_argument('build', type=Path)
p.add_argument('output', type=Path)
p.add_argument('--ndk', type=Path, default=Path.home() / 'android-ndk-r29')
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
a.source, a.build, a.output = a.source.resolve(), a.build.resolve(), a.output.resolve()
a.output.mkdir(parents=True, exist_ok=False)
tool = a.ndk / 'toolchains/llvm/prebuilt/windows-x86_64/bin'
entries = json.loads((a.build / 'compile_commands.json').read_text(encoding='utf-8'))
entry = next(e for e in entries if e['file'].endswith('/radv_nir_lower_viewport_swizzle.c') or
             e['file'].endswith('/quasar_nir_raster.c'))
flags, skip = [], False
for arg in shlex.split(entry['command'])[1:]:
    if skip:
        skip = False
        continue
    if arg in ('-o', '-MQ', '-MF', '-MT'):
        skip = True
    elif arg not in ('-c', '-MD', '-MMD', '-MP', '-fdiagnostics-color=always', entry['file']):
        flags.append(arg)
flags += ['-I' + str(root / 'quasar/include')]
commands = []

def run(command):
    commands.append([str(x) for x in command])
    result = subprocess.run(commands[-1], cwd=a.build, capture_output=True, text=True)
    with (a.output / 'build.log').open('a', encoding='utf-8') as log:
        log.write(result.stdout + result.stderr)
    if result.returncode:
        raise RuntimeError(result.stdout + result.stderr)

objects = []
for name, source, extra in (
    ('module', root / 'quasar/src/quasar_nir_raster.c', []),
    ('validator', a.source / 'src/compiler/nir/nir_validate.c', ['-UNDEBUG', '-Dnir_validate_shader=quasar_validate_shader']),
    ('test', root / 'quasar/tests/raster-nir.c', []),
):
    obj = a.output / (name + '.o')
    run([tool / 'clang.exe', '--target=aarch64-linux-android34', *flags, *extra, '-c', source, '-o', obj])
    objects.append(obj)
libraries = [a.build / name for name in (
    'src/compiler/nir/libnir.a', 'src/compiler/libcompiler.a', 'src/util/libmesa_util.a',
    'src/util/libmesa_util_simd.a', 'src/c11/impl/libmesa_util_c11.a',
    'src/util/blake3/libblake3.a', 'subprojects/zlib-1.3.1/libz.a',
)]
binary = a.output / 'quasar-raster-nir-test'
run([tool / 'clang++.exe', '--target=aarch64-linux-android34', '-static-libstdc++',
     *objects, '-Wl,--start-group', *libraries, '-Wl,--end-group', '-lm', '-llog', '-ldl', '-o', binary])
sha = lambda f: hashlib.sha256(f.read_bytes()).hexdigest()
result = {'status': 'BUILD_PASS', 'gpu_tested': False,
          'binary_sha256': sha(binary), 'module_sha256': sha(root / 'quasar/src/quasar_nir_raster.c'),
          'header_sha256': sha(root / 'quasar/include/quasar_nir_raster.h'),
          'harness_sha256': sha(root / 'quasar/tests/raster-nir.c'),
          'debug_validator_sha256': sha(a.source / 'src/compiler/nir/nir_validate.c'),
          'libraries': {str(f): sha(f) for f in libraries}, 'commands': commands}
(a.output / 'build.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
print('raster_nir_build=PASS binary=' + str(binary))
