#!/system/bin/sh
# 0044 batch probe on the 940: direct ICD (all, enable-all) and through the Winlator Wrapper.
set -eu
cd "$(dirname "$0")"
out=${1:?new output label}
case "$out" in *[!A-Za-z0-9_-]*|'') exit 2;; esac
[ ! -e "$out" ] || exit 2
mkdir "$out"
for mode in all enable-all wrapper; do
    if ps -A | grep -Eiq 'Cuphead|gta_sa|GTAIV|GTA5|RDR2'; then
        echo 'REFUSED: close games before GPU probes' >&2
        exit 2
    fi
    cat /sys/kernel/gpu/gpu_info > "$out/$mode.before.json"
    result=0
    if [ "$mode" = wrapper ]; then
        timeout -s KILL 90 sh ./run-extension-wrapper.sh extensions250.so ./vk-batch250-probe system . wrapper \
            > "$out/$mode.log" 2>&1 || result=$?
    else
        RADV_XCLIPSE_ADPF=0 timeout -s KILL 90 ./vk-batch250-probe "$PWD/extensions250.so" . "$mode" \
            > "$out/$mode.log" 2>&1 || result=$?
    fi
    cat /sys/kernel/gpu/gpu_info > "$out/$mode.after.json"
    if ! cmp -s "$out/$mode.before.json" "$out/$mode.after.json"; then
        echo "STOP: GPU counters changed $mode" >&2
        exit 2
    fi
    grep -E 'contract=|^batch250_probe' "$out/$mode.log"
    [ "$result" = 0 ] || exit "$result"
    grep -q "^batch250_probe=PASS mode=$mode" "$out/$mode.log" || exit 1
done
