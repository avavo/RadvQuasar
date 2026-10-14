#!/system/bin/sh
# Isolated Windows -> Wine -> Android loader -> Wrapper -> Quasar validation.
set -eu
cd "$(dirname "$0")"
out=${1:?fresh output name}
case "$out" in *[!A-Za-z0-9_-]*|'') exit 2;; esac
[ ! -e "$out" ] || exit 2
if ps -A -o NAME | grep -Eiq '(^|[ /])(eden|yuzu|citron|wine|wineserver|RE2([.]exe)?|Cuphead([.]exe)?|gta_sa|GTAIV|GTA5|RDR2)($|[ /.])'; then exit 2; fi
base=/data/user/0/com.winlator.vanilla
prefix=$base/files/imagefs/usr
original=$base/files/contents/Wine/10-arm64ec-0
hooks=$(dirname "$(pm path com.winlator.vanilla 2>/dev/null | head -1 | cut -d: -f2)")/lib/arm64
[ -d "$hooks" ] || hooks="$prefix/lib"
mkdir "$out" "$out/empty-implicit" "$out/wine" "$out/wine/bin" "$out/wine/lib" "$out/wine/lib/wine" "$out/home" "$out/tmp"
root=$PWD/$out/wine
for arch in aarch64-unix aarch64-windows i386-windows; do
    mkdir "$root/lib/wine/$arch"
    cp -as "$original/lib/wine/$arch/." "$root/lib/wine/$arch/"
done
# Bionic resolves the ntdll symlink before Wine determines its default DLL
# directory. Materialize ntdll so both PE and Unix halves come from this root.
[ -L "$root/lib/wine/aarch64-unix/ntdll.so" ]
rm "$root/lib/wine/aarch64-unix/ntdll.so"
cp "$original/lib/wine/aarch64-unix/ntdll.so" "$root/lib/wine/aarch64-unix/ntdll.so"
[ -L "$root/lib/wine/aarch64-windows/winevulkan.dll" ]
[ -L "$root/lib/wine/aarch64-unix/winevulkan.so" ]
rm "$root/lib/wine/aarch64-windows/winevulkan.dll" "$root/lib/wine/aarch64-unix/winevulkan.so"
cp "$original/bin/wine" "$root/bin/wine"
ln -s "$original/bin/wineserver" "$root/bin/wineserver"
ln -s "$original/share" "$root/share"
cp ./winevulkan.dll "$root/lib/wine/aarch64-windows/winevulkan.dll"
cp ./winevulkan.so "$root/lib/wine/aarch64-unix/winevulkan.so"
chmod 755 "$root/bin/wine"
printf '{"ICD":{"api_version":"1.3.289","library_path":"%s/libvulkan_wrapper.so"},"file_format_version":"1.0.0"}\n' "$PWD" > "$out/wrapper.json"
export LD_LIBRARY_PATH="$PWD:$prefix/lib:$hooks" LD_PRELOAD=/system/lib64/libcrypto.so
if [ "${QUASAR_TRACE_MPROTECT:-0}" = 1 ]; then export LD_PRELOAD="$PWD/mprotect-trace.so:$LD_PRELOAD"; fi
export VK_ICD_FILENAMES="$PWD/$out/wrapper.json"
export VK_IMPLICIT_LAYER_PATH="$PWD/$out/empty-implicit" VK_LAYER_PATH="$PWD/$out/empty-implicit"
export ADRENOTOOLS_DRIVER_PATH="$PWD/" ADRENOTOOLS_DRIVER_NAME=vulkan.quasar.so ADRENOTOOLS_HOOKS_PATH="$hooks"
export RADV_XCLIPSE_ADPF=0 DISABLE_BCN_COMPUTE=1 WRAPPER_EMULATE_BCN=0 WRAPPER_LOG_LEVEL=error
export HOME="$PWD/$out/home" WINEPREFIX="$PWD/$out/prefix" TMPDIR="$prefix/tmp" PREFIX="$prefix"
if [ "${QUASAR_TEST_EXISTING_PREFIX:-0}" = 1 ]; then export WINEPREFIX="$base/files/imagefs/home/xuser-1/.wine"; fi
export PATH="$root/bin:$prefix/bin:/system/bin" WINEDLLPATH="$root/lib/wine:$original/lib/wine"
export WINELOADER="$root/bin/wine" WINESERVER="$root/bin/wineserver" WINEDEBUG=+err,+warn,+vulkan
export DISPLAY=:0 XDG_DATA_DIRS="$prefix/share" XDG_CONFIG_DIRS="$prefix/etc/xdg" FONTCONFIG_PATH="$prefix/etc/fonts"
export WINEDLLOVERRIDES='winevulkan=b;vulkan-1=b' WINEESYNC=0 WINEFSYNC=0 WINE_NO_DUPLICATE_EXPLORER=1
export HODLL=libwow64fex.dll
if [ "${QUASAR_TEST_EXISTING_PREFIX:-0}" != 1 ]; then
    mkdir -p "$WINEPREFIX/drive_c/windows/system32"
    for name in libarm64ecfex.dll libwow64fex.dll; do
        cp "$base/files/imagefs/home/xuser-1/.wine/drive_c/windows/system32/$name" "$WINEPREFIX/drive_c/windows/system32/$name"
    done
fi
trap '"$WINESERVER" -k 2>/dev/null || true' EXIT
sha256sum ./vulkan.quasar.so ./libvulkan_wrapper.so ./winevulkan.dll ./winevulkan.so ./vk-quasar-hints-probe.exe > "$out/input-sha256.txt"
modes='absent api gpu'
if [ "${QUASAR_ENUM_ONLY:-0}" = 1 ]; then modes=enum; fi
if [ "${QUASAR_API_ONLY:-0}" = 1 ]; then modes='absent api'; fi
for mode in $modes; do
    export QUASAR_PROBE_MODE="$mode"
    export QUASAR_PROBE_LOG="C:\\windows\\temp\\quasar4-$out-$mode.calls.log"
    calls="$WINEPREFIX/drive_c/windows/temp/quasar4-$out-$mode.calls.log"
    if [ "$mode" = absent ]; then export RADV_QUASAR_EXPERIMENTAL_EXTENSIONS=0; else export RADV_QUASAR_EXPERIMENTAL_EXTENSIONS=1; fi
    cat /sys/kernel/gpu/gpu_info > "$out/$mode.before.txt"
    result=0
    timeout -s KILL 50 "$WINELOADER" "$PWD/vk-quasar-hints-probe.exe" > "$out/$mode.log" 2>&1 || result=$?
    echo "$result" > "$out/$mode.exit-code"
    cat /sys/kernel/gpu/gpu_info > "$out/$mode.after.txt"
    grep -E 'FAIL|quasar_hints_probe=|backend_.*observed|err:|warn:' "$out/$mode.log" || true
    if [ -f "$calls" ]; then cp "$calls" "$out/$mode.calls.log"; cat "$out/$mode.calls.log"; fi
    cmp -s "$out/$mode.before.txt" "$out/$mode.after.txt" || exit 2
    [ "$result" = 0 ] || exit "$result"
    grep -q '^quasar_hints_probe=PASS' "$out/$mode.calls.log" || exit 1
    "$WINESERVER" -k
done
"$WINESERVER" -k
echo 'quasar4_wine_api=PASS modes=absent,api,gpu counters=stable'
