#!/system/bin/sh
# Runs existing graphics controls without changing their source or the ICD.
set -u
BASE=${1:?existing P7.1b device directory required}
OUT=${2:?fresh regression output directory required}
if [ -e "$OUT" ]; then echo "refusing to overwrite $OUT"; exit 2; fi
mkdir -p "$OUT/triangle" || exit 1
cd "$BASE" || exit 1
export MESA_SHADER_CACHE_DISABLE=true QUASAR_QUERY_PROBE=1
for i in 1 2 3 4 5 6 7 8 9 10; do
    for label in stock quasar; do
        driver=system
        [ "$label" = quasar ] && driver=./icd_p71b_0016.so
        timeout -s KILL 30 ./gfx/vktri "$driver" gfx/triangle.vert.spv gfx/triangle.frag.spv > "$OUT/triangle/$i-$label.log" 2>&1
        printf '%s %s exit=%s\n' "$i" "$label" "$?" | tee -a "$OUT/triangle/exits.txt"
    done
done
sh run-scenes.sh p72-stock-repeat system > "$OUT/stock-repeat-exits.txt" 2>&1
printf 'stock_repeat_runner_exit=%s\n' "$?"
