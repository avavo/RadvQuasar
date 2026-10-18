"""Build the counted-loop NIR validator against a completed Android Mesa build."""
import argparse
import hashlib
import json
from pathlib import Path
import shlex
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--mesa-build', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
p.add_argument('--ndk', type=Path, required=True)
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
build = a.mesa_build.resolve()
out = a.output.resolve()
out.mkdir(parents=True, exist_ok=True)
commands = json.loads((build / 'compile_commands.json').read_bytes())
row = next(r for r in commands if r['file'].replace('\\', '/').endswith('/nir_opt_loop_unroll.c'))
argv = shlex.split(row['command'], posix=True)
flags = [v for v in argv[1:argv.index('-MD')] if v != '-DNDEBUG'] + ['-UNDEBUG']
sources = [root / 'quasar/tests/nir-chunk-unroll.c', root / 'mesa/src/compiler/nir/nir_validate.c']
objects = []
for source in sources:
    target = out / (source.stem + '.o')
    subprocess.run([argv[0], *flags, '-c', str(source), '-o', str(target)], cwd=build, check=True)
    objects.append(target)
libraries = [build / name for name in ['src/compiler/nir/libnir.a', 'src/compiler/libcompiler.a',
    'src/util/libmesa_util.a', 'src/util/libmesa_util_simd.a', 'src/util/blake3/libblake3.a',
    'src/c11/impl/libmesa_util_c11.a', 'subprojects/zlib-1.3.1/libz.a']]
compiler = a.ndk / 'toolchains/llvm/prebuilt/windows-x86_64/bin/aarch64-linux-android34-clang++.cmd'
target = out / 'nir-chunk-test'
subprocess.run([str(compiler), '-static-libstdc++', *map(str, objects), '-Wl,--start-group',
                *map(str, libraries), '-Wl,--end-group', '-llog', '-ldl', '-lm', '-o', str(target)], check=True)
sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
(out / 'build.json').write_text(json.dumps({
    'target': 'aarch64-linux-android34', 'binary_sha256': sha(target),
    'sources_sha256': {f.relative_to(root).as_posix(): sha(f) for f in sources},
    'assertions_enabled_in_test_and_validator': True,
}, indent=2) + '\n', encoding='utf-8')
print('nir_chunk_test_build=PASS assertions_enabled=true')
