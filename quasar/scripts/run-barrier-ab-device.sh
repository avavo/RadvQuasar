#!/system/bin/sh
# 0027/0029: a long vk-geom-probe case per driver, with GPU counter deltas.
#   [CASE=copy_barrier|dispatch_chain] sh run-barrier-ab-device.sh <out-label> <seconds> stock geom5 geom5-nopws ...
# stock = system driver; <x> = ./icd_<x>.so; <x>-nopws = RADV_XCLIPSE_PWS=0; <x>-prefetch =
# RADV_XCLIPSE_PREFETCH=1. Unlike run-geometry-device.sh it does not stop on a counter change: a
# hang of the old behaviour is the expected "before" result. One GPU process at a time.
cd "$(dirname "$0")" || exit 1
OUT=raw/${1:?label}; SECS=${2:?seconds}; shift 2
CASE=${CASE:-copy_barrier}
mkdir -p "$OUT"
if ps -A | grep -Eiq 'Cuphead|gta_sa|GTAIV|GTA5|RDR2|wineserver'; then
    echo 'REFUSED: close games before running GPU probes' >&2
    exit 2
fi
[ -r /sys/kernel/gpu/gpu_info ] || exit 2
for label in "$@"; do
    knob=
    case $label in
        stock) driver=system;;
        *-nopws) driver=$PWD/icd_${label%-nopws}.so; knob=RADV_XCLIPSE_PWS=0;;
        *-prefetch) driver=$PWD/icd_${label%-prefetch}.so; knob=RADV_XCLIPSE_PREFETCH=1;;
        *) driver=$PWD/icd_$label.so;;
    esac
    cat /sys/kernel/gpu/gpu_info > "$OUT/$label.before.json"
    env $knob QUASAR_BARRIER_SECONDS=$SECS timeout -s KILL $((SECS + 40)) \
        ./vk-geom-probe "$driver" . "$CASE" > "$OUT/$label.log" 2>&1
    r=$?
    cat /sys/kernel/gpu/gpu_info > "$OUT/$label.after.json"
    printf '%s %s exit=%s before=%s after=%s %s\n' "$CASE" "$label" "$r" "$(cat "$OUT/$label.before.json")" \
        "$(cat "$OUT/$label.after.json")" "$(grep -E '^RESULT' "$OUT/$label.log" | head -1)" | tee -a "$OUT/exits.txt"
    sleep 3
done
