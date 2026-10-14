#!/system/bin/sh
# CPU-only diagnosis in a fresh Winlator app-cache directory, via run-as.
# Does not install/change a driver, wrapper, container setting or system property.
set -eu
cd "$(dirname "$0")"
out=${1:?fresh result name}
case "$out" in *[!A-Za-z0-9_-]*|'') exit 2;; esac
[ ! -e "$out" ] || exit 2
if ps -A -o NAME | grep -Eiq '(^|[ /])(eden|yuzu|citron|winlator.*[.]exe|wine|RE2([.]exe)?|Cuphead([.]exe)?|gta_sa|GTAIV|GTA5|RDR2)($|[ /.])'; then
    echo 'REFUSED: game/emulator detected' >&2
    exit 2
fi
prefix=/data/user/0/com.winlator.vanilla/files/imagefs/usr
hooks=$(dirname "$(pm path com.winlator.vanilla 2>/dev/null | head -1 | cut -d: -f2)")/lib/arm64
[ -d "$hooks" ] || exit 2
[ -r /sys/kernel/gpu/gpu_info ] || exit 2
chmod 755 ./vk-capability-audit
mkdir "$out" "$out/empty-implicit"
sha256sum ./vulkan.quasar.so ./vk-capability-audit "$prefix/lib/libvulkan_wrapper.so" > "$out/input-sha256.txt"
export RADV_XCLIPSE_ADPF=0 TMPDIR="$PWD/$out"
export ADRENOTOOLS_DRIVER_PATH="$PWD/" ADRENOTOOLS_DRIVER_NAME=vulkan.quasar.so ADRENOTOOLS_HOOKS_PATH="$hooks"
export VK_IMPLICIT_LAYER_PATH="$PWD/$out/empty-implicit" VK_LAYER_PATH="$PWD/$out/empty-implicit"
for route in direct wrapper; do
    if [ "$route" = wrapper ]; then
        export LD_LIBRARY_PATH="$prefix/lib:$hooks" LD_PRELOAD=/system/lib64/libcrypto.so
        export VK_ICD_FILENAMES="$prefix/share/vulkan/icd.d/wrapper_icd.aarch64.json"
        library=system
    else
        library="$PWD/vulkan.quasar.so"
    fi
    for opt_in in 0 1; do
        export RADV_QUASAR_EXPERIMENTAL_EXTENSIONS="$opt_in"
        name="$route-$opt_in"
        cat /sys/kernel/gpu/gpu_info > "$out/$name.before.txt"
        result=0
        timeout -s KILL 20 ./vk-capability-audit "$library" > "$out/$name.log" 2>&1 || result=$?
        echo "$result" > "$out/$name.exit-code"
        cat /sys/kernel/gpu/gpu_info > "$out/$name.after.txt"
        if ! cmp -s "$out/$name.before.txt" "$out/$name.after.txt"; then
            echo 'STOP: GPU error counters changed' >&2
            exit 2
        fi
        [ "$result" = 0 ] || exit "$result"
        grep -q '^capability_audit=COLLECTED' "$out/$name.log" || exit 1
        found=$(grep -c '^EXT VK_QUASAR_' "$out/$name.log" || true)
        echo "quasar4_enum route=$route opt_in=$opt_in advertised=$found exit=0 gpu_submits=0"
        grep '^EXT VK_QUASAR_' "$out/$name.log" || true
    done
done
echo 'quasar4_wrapper_diagnosis=COLLECTED counters=stable'
