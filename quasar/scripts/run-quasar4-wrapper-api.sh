#!/system/bin/sh
# Test a staged Wrapper + staged ICD without changing the installed app files.
set -eu
cd "$(dirname "$0")"
out=${1:?fresh output name}
case "$out" in *[!A-Za-z0-9_-]*|'') exit 2;; esac
[ ! -e "$out" ] || exit 2
if ps -A -o NAME | grep -Eiq '(^|[ /])(eden|yuzu|citron|wine|RE2([.]exe)?|Cuphead([.]exe)?|gta_sa|GTAIV|GTA5|RDR2)($|[ /.])'; then
    echo 'REFUSED: game/emulator detected' >&2
    exit 2
fi
prefix=/data/user/0/com.winlator.vanilla/files/imagefs/usr
hooks=$(dirname "$(pm path com.winlator.vanilla 2>/dev/null | head -1 | cut -d: -f2)")/lib/arm64
mkdir "$out" "$out/empty-implicit"
printf '{"ICD":{"api_version":"1.3.289","library_path":"%s/libvulkan_wrapper.so"},"file_format_version":"1.0.0"}\n' "$PWD" > "$out/wrapper.json"
export LD_LIBRARY_PATH="$PWD:$prefix/lib:$hooks" LD_PRELOAD=/system/lib64/libcrypto.so
export VK_ICD_FILENAMES="$PWD/$out/wrapper.json"
export VK_IMPLICIT_LAYER_PATH="$PWD/$out/empty-implicit" VK_LAYER_PATH="$PWD/$out/empty-implicit"
export ADRENOTOOLS_DRIVER_PATH="$PWD/" ADRENOTOOLS_DRIVER_NAME=vulkan.quasar.so ADRENOTOOLS_HOOKS_PATH="$hooks"
export RADV_XCLIPSE_ADPF=0 TMPDIR="$PWD/$out" DISABLE_BCN_COMPUTE=1 WRAPPER_EMULATE_BCN=0 WRAPPER_LOG_LEVEL=error
sha256sum ./vulkan.quasar.so ./libvulkan_wrapper.so ./vk-quasar-hints-probe > "$out/input-sha256.txt"
for mode in absent api gpu; do
    cat /sys/kernel/gpu/gpu_info > "$out/$mode.before.txt"
    result=0
    timeout -s KILL 25 ./vk-quasar-hints-probe "loader:$prefix/lib/libvulkan.so" "$mode" > "$out/$mode.log" 2>&1 || result=$?
    echo "$result" > "$out/$mode.exit-code"
    cat /sys/kernel/gpu/gpu_info > "$out/$mode.after.txt"
    cat "$out/$mode.log"
    cmp -s "$out/$mode.before.txt" "$out/$mode.after.txt" || exit 2
    [ "$result" = 0 ] || exit "$result"
    grep -q '^quasar_hints_probe=PASS' "$out/$mode.log" || exit 1
done
echo 'quasar4_wrapper_api=PASS modes=absent,api,gpu counters=stable'
