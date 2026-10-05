#!/system/bin/sh
# Scratch A/B: one compute dispatch and one fragment draw per driver; records GPU counter changes.
cd "$(dirname "$0")" || exit 1
OUT=raw/${1:?label}; shift
mkdir -p "$OUT"
for label in "$@"; do
    case $label in stock) driver=system;; *) driver=$PWD/icd_$label.so;; esac
    for t in compute fragment; do
        b=$(head -c 60 /sys/kernel/gpu/gpu_info)
        if [ $t = compute ]; then
            timeout -s KILL 20 ./vk-scratch-probe "$driver" scratch-growth.comp.spv 200 scratch > "$OUT/$t-$label.log" 2>&1
        else
            timeout -s KILL 20 ./vk-geom-probe "$driver" . fs_scratch > "$OUT/$t-$label.log" 2>&1
        fi
        r=$?
        a=$(head -c 60 /sys/kernel/gpu/gpu_info)
        [ "$a" = "$b" ] && g=same || g="CHANGED $b -> $a"
        printf '%s %s exit=%s gpu=%s %s\n' "$t" "$label" "$r" "$g" "$(grep -E '^(scratch_probe|RESULT)' "$OUT/$t-$label.log" | head -1)" | tee -a "$OUT/exits.txt"
    done
done
