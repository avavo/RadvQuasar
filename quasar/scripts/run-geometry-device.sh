#!/system/bin/sh
# Geometry/streamout cases, one GPU process at a time; stops on GPU errors.
cd "$(dirname "$0")" || exit 1
OUT=raw/${1:?label}; shift
mkdir -p "$OUT"
if ps -A | grep -Eiq 'Cuphead|gta_sa|GTAIV|GTA5|RDR2'; then
    echo 'REFUSED: close games before running GPU probes' >&2
    exit 2
fi
[ -r /sys/kernel/gpu/gpu_info ] || exit 2
failed=0
for label in "$@"; do
    case $label in stock) driver=system;; *) driver=$PWD/icd_$label.so;; esac
    for t in gs_xfb gs_streams draw_auto pipestats primgen gs_render tess_render tess_xfb tess_gs_small tess_gs_amp; do
        cat /sys/kernel/gpu/gpu_info > "$OUT/$t-$label.before.json"
        timeout -s KILL 20 ./vk-geom-probe "$driver" . "$t" > "$OUT/$t-$label.log" 2>&1
        r=$?
        cat /sys/kernel/gpu/gpu_info > "$OUT/$t-$label.after.json"
        cmp -s "$OUT/$t-$label.before.json" "$OUT/$t-$label.after.json" && g=same || g=CHANGED
        printf '%s %s exit=%s gpu=%s %s\n' "$t" "$label" "$r" "$g" "$(grep -E '^(RESULT|SKIP)' "$OUT/$t-$label.log" | head -1)" | tee -a "$OUT/exits.txt"
        if [ "$g" != same ] || [ "$r" -ge 124 ]; then
            echo 'STOP: GPU counters changed or probe timed out' >&2
            exit 2
        fi
        [ "$r" = 0 ] || [ "$r" = 3 ] || failed=1
    done
done
exit "$failed"
