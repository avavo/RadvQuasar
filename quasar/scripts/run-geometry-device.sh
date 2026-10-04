#!/system/bin/sh
# Geometry/streamout cases, one GPU process at a time; records GPU error-counter changes.
cd "$(dirname "$0")" || exit 1
OUT=raw/${1:?label}; shift
mkdir -p "$OUT"
for label in "$@"; do
    case $label in stock) driver=system;; *) driver=$PWD/icd_$label.so;; esac
    for t in gs_xfb gs_streams draw_auto pipestats primgen gs_render tess_render tess_xfb tess_gs_small tess_gs_amp; do
        b=$(head -c 60 /sys/kernel/gpu/gpu_info)
        timeout -s KILL 20 ./vk-geom-probe "$driver" . "$t" > "$OUT/$t-$label.log" 2>&1
        r=$?
        a=$(head -c 60 /sys/kernel/gpu/gpu_info)
        [ "$a" = "$b" ] && g=same || g=CHANGED
        printf '%s %s exit=%s gpu=%s %s\n' "$t" "$label" "$r" "$g" "$(grep -E '^(RESULT|SKIP)' "$OUT/$t-$label.log" | head -1)" | tee -a "$OUT/exits.txt"
    done
done
