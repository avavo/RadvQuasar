#!/system/bin/sh
# P6.9c order test: context registers are not reset between processes on MGFX (CLEAR_STATE is a
# no-op), so a run's result may depend on what the previous GPU client left behind. Runs the
# given configurations strictly in the given order, one fresh process each, logs numbered so a
# repeated configuration never overwrites an earlier one.
#
# Usage: sh seq-p69c.sh <small|big> <config> [config ...]
#   configs: stock ref off cvc rsrc4 rmi all   (same meaning as run-p69c-ab.sh)
#            cvcrsrc4 cvcrmi                    (CVC plus one of the other two knobs)
#            nocvc                              (RADV_XCLIPSE_CVCINIT=0, for the default-on ICD)
# Env: VS / FS override the shader pair (the red/black verdict only means something for the
#      default constant-red pair).
# Env: HARNESS (./gfx/vktri), ICD_REF (./icd_ref.so), ICD_NEW (./icd_p69c.so)

GEOM=$1; shift
HARNESS=${HARNESS:-./gfx/vktri}
ICD_REF=${ICD_REF:-./icd_ref.so}
ICD_NEW=${ICD_NEW:-./icd_p69c.so}
VS=${VS:-gfx/triangle.vert.spv}
FS=${FS:-gfx/triangle.frag.spv}
OUT=/data/local/tmp/p69c-seq-$(date +%Y%m%d-%H%M%S)
mkdir -p "$OUT" || exit 2
echo "geometry=$GEOM sequence=$* icd_ref=$(sha256sum "$ICD_REF" | cut -c1-16) icd_new=$(sha256sum "$ICD_NEW" | cut -c1-16) screen=$(dumpsys power 2>/dev/null | grep -o 'mWakefulness=[A-Za-z]*' | head -n 1)" | tee "$OUT/manifest.txt"

i=0
for c in "$@"; do
    i=$((i + 1))
    icd=$ICD_NEW; cvc=; rsrc4=; rmi=
    case "$c" in
        stock) icd=system ;;
        ref) icd=$ICD_REF ;;
        off) ;;
        cvc) cvc=1 ;;
        rsrc4) rsrc4=11 ;;
        rmi) rmi=10 ;;
        all) cvc=1; rsrc4=11; rmi=10 ;;
        cvcrsrc4) cvc=1; rsrc4=11 ;;   # the other two fixes on top of CVC: without CVC their
        cvcrmi) cvc=1; rmi=10 ;;       # runs already fail at random, so alone they prove nothing
        nocvc) cvc=0 ;;                # P6.9d ICD (CVC on by default) with the fix switched off
        *) echo "unknown config $c" >&2; exit 2 ;;
    esac
    log="$OUT/$(printf %02d $i)-$c-$GEOM.log"
    (
        export MESA_SHADER_CACHE_DISABLE=true QUASAR_QUERY_PROBE=1
        [ "$GEOM" = big ] && export QUASAR_BIG_TRIANGLE=1
        [ -n "$cvc" ] && export RADV_XCLIPSE_CVCINIT=$cvc
        [ -n "$rsrc4" ] && export RADV_XCLIPSE_RSRC4GS=$rsrc4
        [ -n "$rmi" ] && export RADV_XCLIPSE_RMILAYOUT=$rmi
        timeout 60 "$HARNESS" "$icd" "$VS" "$FS"
    ) > "$log" 2>&1
    rc=$?
    fs=$(grep -o 'fs_invocations=[0-9]*' "$log" | tail -n 1 | cut -d= -f2)
    red=$(grep -o 'red_pixels=[0-9]*' "$log" | tail -n 1 | cut -d= -f2)
    black=$(grep -o 'black_pixels=[0-9]*' "$log" | tail -n 1 | cut -d= -f2)
    guards=$(grep -o 'guard_violations=[0-9]*' "$log" | tail -n 1 | cut -d= -f2)
    knobs=$(grep -o 'P6.9c cvc_init=[0-9]* ([a-z]*) rsrc4_gs_gfx11=[0-9]* ([a-z]*) rmi_vendor_layout=[0-9]* ([a-z]*)' "$log" | head -n 1)
    # small: 1152 red + 2944 black; big: 4096 red. The harness verdict only knows the small image.
    if [ "$GEOM" = big ]; then want_red=4096; want_black=0; else want_red=1152; want_black=2944; fi
    ok=FAIL
    [ "$red" = "$want_red" ] && [ "$black" = "$want_black" ] && [ "$guards" = 0 ] && ok=PASS
    printf '%02d\t%s\t%s\trc=%s\tfs=%s\tred=%s\tblack=%s\tguards=%s\t%s\t%s\n' \
        "$i" "$c" "$GEOM" "$rc" "${fs:-NA}" "${red:-NA}" "${black:-NA}" "${guards:-NA}" "$ok" "${knobs:--}" \
        | tee -a "$OUT/results.tsv"
done
echo "results in $OUT"
