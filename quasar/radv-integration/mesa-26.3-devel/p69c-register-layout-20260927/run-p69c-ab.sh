#!/system/bin/sh
# P6.9c on the S926B: one ICD built with 0008+0009, the three experiments toggled by
# environment knobs, plus the unmodified P6.9 ICD as reference.
#
# Configurations (run interleaved, one fresh process each, nothing retried or filtered):
#   stock  Samsung's own driver via Android's libvulkan.so (positive control: must be 1152/1024)
#   ref    ICD_REF, no knobs                 (the ICD P6.9 measured)
#   off    ICD_NEW, no knobs                 (must behave like ref: knobs default off)
#   cvc    ICD_NEW, RADV_XCLIPSE_CVCINIT=1
#   rsrc4  ICD_NEW, RADV_XCLIPSE_RSRC4GS=11
#   rmi    ICD_NEW, RADV_XCLIPSE_RMILAYOUT=10
#   all    ICD_NEW, all three
# The shader cache is disabled for every run so no configuration reuses another's binaries.
#
# Usage (adb shell, from the P6.5+ working dir that holds gfx/):
#   sh run-p69c-ab.sh [ICD_REF] [ICD_NEW] [N]
# Defaults: ICD_REF=./icd_cachenoa.so  ICD_NEW=./icd_p69c.so  N=10
# Environment overrides: HARNESS (default ./gfx/vktri-p68v2), CONFIGS (default all seven).

ICD_REF=${1:-./icd_cachenoa.so}
ICD_NEW=${2:-./icd_p69c.so}
N=${3:-10}
HARNESS=${HARNESS:-./gfx/vktri-p68v2}
VS=gfx/triangle.vert.spv
FS=gfx/triangle.frag.spv
OUT=/data/local/tmp/p69c-ab-$(date +%Y%m%d-%H%M%S)
CONFIGS=${CONFIGS:-"stock ref off cvc rsrc4 rmi all"}

for f in "$ICD_REF" "$ICD_NEW" "$HARNESS" "$VS" "$FS"; do
    [ -f "$f" ] || { echo "missing: $f" >&2; exit 2; }
done
mkdir -p "$OUT" || exit 2

{
    echo "date=$(date)"
    echo "device=$(getprop ro.product.model) build=$(getprop ro.build.fingerprint)"
    echo "icd_ref=$ICD_REF sha256=$(sha256sum "$ICD_REF" | cut -d' ' -f1)"
    echo "icd_new=$ICD_NEW sha256=$(sha256sum "$ICD_NEW" | cut -d' ' -f1)"
    echo "harness_sha256=$(sha256sum "$HARNESS" | cut -d' ' -f1)"
    echo "n=$N configs=$CONFIGS order=interleaved fresh_process=1 shader_cache=disabled"
    # A leftover Android property would silently override the "off"/"ref" runs.
    for p in debug.radv_xclipse_cvcinit debug.radv_xclipse_rsrc4gs debug.radv_xclipse_rmilayout; do
        echo "prop $p=[$(getprop $p)]"
    done
} > "$OUT/manifest.txt"
cat "$OUT/manifest.txt"

# One run: $1=config $2=geometry(small|big) $3=iteration
run_one() {
    log="$OUT/$1-$2-$(printf %02d "$3").log"
    icd=$ICD_NEW; cvc=; rsrc4=; rmi=
    case "$1" in
        stock) icd=system ;;
        ref) icd=$ICD_REF ;;
        off) ;;
        cvc) cvc=1 ;;
        rsrc4) rsrc4=11 ;;
        rmi) rmi=10 ;;
        all) cvc=1; rsrc4=11; rmi=10 ;;
    esac
    big=
    [ "$2" = big ] && big=1
    (
        export MESA_SHADER_CACHE_DISABLE=true QUASAR_QUERY_PROBE=1
        [ -n "$big" ] && export QUASAR_BIG_TRIANGLE=1
        [ -n "$cvc" ] && export RADV_XCLIPSE_CVCINIT=$cvc
        [ -n "$rsrc4" ] && export RADV_XCLIPSE_RSRC4GS=$rsrc4
        [ -n "$rmi" ] && export RADV_XCLIPSE_RMILAYOUT=$rmi
        timeout 60 "$HARNESS" "$icd" "$VS" "$FS"
    ) > "$log" 2>&1
    rc=$?
    fs=$(grep -o 'fs_invocations=[0-9]*' "$log" | tail -n 1 | cut -d= -f2)
    wrong=$(grep -o 'wrong_pixels=[0-9]*' "$log" | tail -n 1 | cut -d= -f2)
    guards=$(grep -o 'guard_violations=[0-9]*' "$log" | tail -n 1 | cut -d= -f2)
    verdict=$(grep -o 'first_triangle=[A-Z]*' "$log" | tail -n 1 | cut -d= -f2)
    # What the ICD actually read (one stderr line from 0009). "ref" predates 0009 and prints none.
    # A config whose knobs line does not match its intent is not a valid sample.
    knobs=$(grep -o 'P6.9c cvc_init=.*' "$log" | head -n 1 | tr -d '\r')
    printf '%s\t%s\t%02d\trc=%s\tfs=%s\twrong=%s\tguards=%s\t%s\t%s\n' \
        "$1" "$2" "$3" "$rc" "${fs:-NA}" "${wrong:-NA}" "${guards:-NA}" "${knobs:-knobs=NOT_LOGGED}" \
        "${verdict:-NO_VERDICT}" | tee -a "$OUT/results.tsv"
}

for geom in small big; do
    i=1
    while [ "$i" -le "$N" ]; do
        for c in $CONFIGS; do run_one "$c" "$geom" "$i"; done
        i=$((i + 1))
    done
done

echo
echo "== summary (fs_invocations distribution; expected small=1152, big=1024)"
TAB=$(printf '\t')
for c in $CONFIGS; do
    for geom in small big; do
        pass=$(grep -c "^$c$TAB$geom$TAB.*${TAB}PASS\$" "$OUT/results.tsv")
        dist=$(grep "^$c$TAB$geom$TAB" "$OUT/results.tsv" | cut -f5 | sort | uniq -c | tr '\n' ' ')
        echo "$c $geom pass=$pass/$N fs: $dist"
    done
done | tee "$OUT/summary.txt"
echo "results in $OUT"
