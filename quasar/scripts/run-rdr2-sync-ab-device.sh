#!/system/bin/sh
cd "$(dirname "$0")" || exit 1
OUT=raw/${1:?fresh-output-label}
[ ! -e "$OUT" ] || exit 2
if ps -A | grep -Eiq 'Cuphead|gta_sa|GTAIV|GTA5|RDR2'; then
    echo 'REFUSED: close games before running GPU probes' >&2
    exit 2
fi
[ -r /sys/kernel/gpu/gpu_info ] || exit 2
mkdir -p "$OUT" || exit 1
export TMPDIR=$PWD
export QUASAR_DIAG=1
export QUASAR_DIAG_STAT_MS=250
export QUASAR_DIAG_STALL_MS=2000
run() {
    name=$1; driver=$2; mode=$3
    cat /sys/kernel/gpu/gpu_info > "$OUT/$name.before.json"
    if [ "$mode" = zero ]; then
        timeout -s KILL 20 ./vk-stall-probe "$driver" stall.comp.spv 800 zero > "$OUT/$name.log" 2>&1
    else
        timeout -s KILL 20 ./vk-stall-probe "$driver" stall.comp.spv 800 > "$OUT/$name.log" 2>&1
    fi
    result=$?
    cat /sys/kernel/gpu/gpu_info > "$OUT/$name.after.json"
    cmp -s "$OUT/$name.before.json" "$OUT/$name.after.json" && gpu=same || gpu=CHANGED
    printf '%s exit=%s gpu=%s %s\n' "$name" "$result" "$gpu" "$(grep '^stall_probe=' "$OUT/$name.log")" | tee -a "$OUT/exits.txt"
    if [ "$result" != 0 ] || [ "$gpu" != same ]; then
        echo 'STOP: probe failed, timed out or GPU counters changed' >&2
        exit 2
    fi
}
run zero-stock system zero
for repeat in 1 2 3; do
    run "zero-diag-$repeat" "$PWD/icd_diag.so" zero
    run "zero-avail-$repeat" "$PWD/icd_avail.so" zero
done
run dependency-diag "$PWD/icd_diag.so" dependency
run dependency-avail "$PWD/icd_avail.so" dependency
