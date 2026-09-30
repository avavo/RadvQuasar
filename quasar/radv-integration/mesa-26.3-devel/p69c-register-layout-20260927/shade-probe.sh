#!/system/bin/sh
# P6.9d shading-rate / varying probe. Full-screen triangle (QUASAR_BIG_TRIANGLE=1), two shader
# pairs, stock driver vs Quasar ICD, raw RGBA readback saved per run for comparison on the PC.
#   gradient: triangle.vert + gradient.frag  (colour from gl_FragCoord: distinct per pixel)
#   varying:  varying.vert  + varying.frag   (colour from an interpolated VS output)
# Each (driver, pair) runs REPS times; the stock run always precedes the Quasar one.
# Usage: sh shade-probe.sh [icd] [reps]
ICD=${1:-./icd_p69d.so}
REPS=${2:-3}
HARNESS=${HARNESS:-./gfx/vktri}
OUT=/data/local/tmp/p69d-shade-$(date +%Y%m%d-%H%M%S)
mkdir -p "$OUT" || exit 2
echo "icd=$ICD sha256=$(sha256sum "$ICD" | cut -c1-16) reps=$REPS" | tee "$OUT/manifest.txt"

r=1
while [ "$r" -le "$REPS" ]; do
    for pair in gradient varying; do
        if [ "$pair" = gradient ]; then vs=gfx/triangle.vert.spv; fs=gfx/gradient.frag.spv
        else vs=gfx/varying.vert.spv; fs=gfx/varying.frag.spv; fi
        for drv in stock quasar; do
            icd=$ICD; [ "$drv" = stock ] && icd=system
            cap="$OUT/$drv-$pair-$(printf %02d $r)"
            mkdir -p "$cap"
            ( export MESA_SHADER_CACHE_DISABLE=true QUASAR_QUERY_PROBE=1 QUASAR_BIG_TRIANGLE=1 QUASAR_CAPTURE_DIR=$cap
              timeout 60 "$HARNESS" "$icd" "$vs" "$fs" ) > "$cap.log" 2>&1
            rc=$?
            fs_inv=$(grep -o 'fs_invocations=[0-9]*' "$cap.log" | tail -n 1)
            capok=$(grep -o 'capture_rgba=[A-Z]* path=[^ ]*readback[^ ]*' "$cap.log" | head -n 1)
            printf '%s\t%s\t%02d\trc=%s\t%s\t%s\n' "$drv" "$pair" "$r" "$rc" "${fs_inv:-fs=NA}" "${capok:-capture=NONE}" | tee -a "$OUT/results.tsv"
        done
    done
    r=$((r + 1))
done
echo "results in $OUT"
