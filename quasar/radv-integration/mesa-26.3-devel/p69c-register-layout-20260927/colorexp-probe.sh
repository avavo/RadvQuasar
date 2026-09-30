#!/system/bin/sh
# P6.9e colour-export probe: same ICD, RADV_XCLIPSE_COLOREXP_BITS = extra bits OR'ed into every
# colour EXP. GFX10 COMPR = 0x400, VM = 0x1000; 0x300000 = the P6.5 default (bits 20+21);
# 0x800000 = bit 23 (also set by the stock compiler). Full-screen gradient + constant red,
# stock before each Quasar run, readback RGBA saved.
# Usage: sh colorexp-probe.sh <icd> <mask> [mask ...]
ICD=$1; shift
HARNESS=${HARNESS:-./gfx/vktri}
OUT=/data/local/tmp/p69e-colorexp-$(date +%Y%m%d-%H%M%S)
mkdir -p "$OUT" || exit 2
echo "icd=$ICD sha256=$(sha256sum "$ICD" | cut -c1-16) masks=$*" | tee "$OUT/manifest.txt"
run() { # $1 label $2 icd $3 fs $4 geom
    cap="$OUT/$1"; mkdir -p "$cap"
    ( export MESA_SHADER_CACHE_DISABLE=true QUASAR_QUERY_PROBE=1 QUASAR_CAPTURE_DIR=$cap
      [ "$4" = big ] && export QUASAR_BIG_TRIANGLE=1
      [ -n "$MASK" ] && export RADV_XCLIPSE_COLOREXP_BITS=$MASK
      timeout 60 "$HARNESS" "$2" gfx/triangle.vert.spv "$3" ) > "$cap.log" 2>&1
    echo "$1 rc=$? $(grep -o 'fs_invocations=[0-9]*' "$cap.log" | tail -n 1) $(grep -o 'red_pixels=[0-9]* black_pixels=[0-9]*' "$cap.log" | tail -n 1)" | tee -a "$OUT/results.txt"
}
for m in "$@"; do
    MASK=; run "stock-grad-$m" system gfx/gradient.frag.spv big
    MASK=$m; run "q-grad-$m" "$ICD" gfx/gradient.frag.spv big
    MASK=; run "stock-red-$m" system gfx/triangle.frag.spv small
    MASK=$m; run "q-red-$m" "$ICD" gfx/triangle.frag.spv small
done
echo "results in $OUT"
