#!/system/bin/sh
set -eu
cd "$(dirname "$0")"
out=${1:?new output label}; shift
case "$out" in *[!A-Za-z0-9_-]*|'') exit 2;; esac
[ ! -e "$out" ] || exit 2
mkdir "$out"
for entry in "$@"; do
    if ps -A | grep -Eiq 'Cuphead|gta_sa|GTAIV|GTA5|RDR2'; then
        echo 'REFUSED: close games before GPU probes' >&2
        exit 2
    fi
    label=${entry%%:*}
    mode=${entry#*:}
    case "$label" in wrapper) driver=system;; extensions4|extensions5) driver=$PWD/$label.so;; *) exit 2;; esac
    case "$mode" in alignment|descriptors|copy) ;; *) exit 2;; esac
    cat /sys/kernel/gpu/gpu_info > "$out/$label-$mode.before.json"
    result=0
    RADV_XCLIPSE_ADPF=0 timeout -s KILL 35 ./vk-extension-memory-probe "$driver" . "$mode" > "$out/$label-$mode.log" 2>&1 || result=$?
    cat /sys/kernel/gpu/gpu_info > "$out/$label-$mode.after.json"
    if ! cmp -s "$out/$label-$mode.before.json" "$out/$label-$mode.after.json"; then
        echo "STOP: GPU counters changed $entry" >&2
        exit 2
    fi
    cat "$out/$label-$mode.log"
    [ "$result" = 0 ] || exit "$result"
    grep -q '^extension_memory_probe=PASS.*wrong=0 guard_violations=0' "$out/$label-$mode.log" || exit 1
done
