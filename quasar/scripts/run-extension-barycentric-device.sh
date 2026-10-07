#!/system/bin/sh
set -eu
cd "$(dirname "$0")"
if ps -A | grep -Eiq 'Cuphead|gta_sa|GTAIV|GTA5|RDR2'; then
    echo 'REFUSED: close games before running GPU probes' >&2
    exit 2
fi
out=${1:?new output directory}; shift
case "$out" in *[!A-Za-z0-9_-]*|'') exit 2;; esac
[ ! -e "$out" ] || exit 2
mkdir -p "$out"
[ -r /sys/kernel/gpu/gpu_info ] || exit 2
for entry in "$@"; do
    label=${entry%%:*}
    alias=${entry#*:}
    case "$label" in stock|wrapper) driver=system;; *) driver=$PWD/$label.so;; esac
    case "$alias" in nv|khr) ;; *) exit 2;; esac
    cat /sys/kernel/gpu/gpu_info > "$out/$label-$alias.before.json"
    result=0
    RADV_XCLIPSE_ADPF=0 timeout -s KILL 20 ./vk-barycentric-probe "$driver" . "$alias" gpu "$out/$label-$alias.bin" > "$out/$label-$alias.log" 2>&1 || result=$?
    cat /sys/kernel/gpu/gpu_info > "$out/$label-$alias.after.json"
    if ! cmp -s "$out/$label-$alias.before.json" "$out/$label-$alias.after.json"; then
        echo "STOP: GPU counters changed $entry" >&2
        exit 2
    fi
    cat "$out/$label-$alias.log"
    [ "$result" = 0 ] || exit "$result"
    grep -q '^barycentric_probe=PASS.*wrong=0 guard_violations=0' "$out/$label-$alias.log" || exit 1
done
