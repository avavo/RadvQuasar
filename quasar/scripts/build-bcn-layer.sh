#!/usr/bin/env bash
# Build leegao/bcn_layer (MIT) for Android arm64 from a source checkout, with the flags of its own
# Makefile (-std=c++17 -fPIC, no -O) and the NDK clang that built the copy installed in Ludashi.
# Shaders: glslangValidator -V (the Makefile uses glslc; no glslc on this machine), headers in the
# `xxd -i` form the sources include. libc++ is linked statically so the result has no dependency on
# the launcher's libc++_shared.so.
#
# usage: build-bcn-layer.sh <bcn_layer source dir> <output dir>
set -euo pipefail
src=${1:?bcn_layer source dir}
out=${2:?output dir}
ndk=${NDK:-/c/Users/usuario/android-ndk-r29}
glslang=${GLSLANG:-/c/Users/usuario/tools/glslang-16.6.0/bin/glslangValidator.exe}
py=${PYTHON:-python}
cxx="$ndk/toolchains/llvm/prebuilt/windows-x86_64/bin/clang++.exe"

[ ! -e "$out" ] || { echo "Refusing to overwrite a build: $out" >&2; exit 2; }
mkdir -p "$out/gen"
for comp in "$src"/src/*.comp; do
    name=$(basename "$comp" .comp)
    # glslc turns on GL_GOOGLE_include_directive implicitly; glslangValidator needs it in the source
    sed '1a #extension GL_GOOGLE_include_directive : require' "$comp" > "$out/gen/$name.comp"
    "$glslang" -V --target-env vulkan1.0 -S comp -I"$src/src" -o "$out/gen/$name.spv" "$out/gen/$name.comp" >/dev/null
    # same symbol names as `cd src && xxd -i <name>.spv`
    "$py" - "$out/gen/$name.spv" "$out/gen/${name}_spv.h" "${name}_spv" <<'EOF'
import sys
data = open(sys.argv[1], 'rb').read()
sym = sys.argv[3]
lines = [', '.join('0x%02x' % b for b in data[i:i + 12]) for i in range(0, len(data), 12)]
with open(sys.argv[2], 'w', newline='\n') as f:
    f.write('unsigned char %s[] = {\n  %s\n};\nunsigned int %s_len = %d;\n' % (sym, ',\n  '.join(lines), sym, len(data)))
EOF
done

sources=()
for s in bcn_layer image buffer bcn command_buffer queue fence logger; do sources+=("$src/src/$s.cpp"); done
"$cxx" --target=aarch64-linux-android26 -std=c++17 -fPIC -shared -static-libstdc++ \
    -I"$out/gen" -I"$src/src" "${sources[@]}" -o "$out/libbcn_layer.so"
cp "$src/libbcn_layer.json" "$out/libbcn_layer.json"
if grep -q restore_state "$src/src/command_buffer.hpp"; then
    script_dir=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
    "$cxx" --target=aarch64-linux-android26 -std=c++17 -Wall -Wextra -Werror -static-libstdc++ \
        -I"$src/src" "$script_dir/../tests/test_bcn_staging.cpp" "$src/src/buffer.cpp" -o "$out/test-bcn-staging"
fi
echo "$out/libbcn_layer.so"
