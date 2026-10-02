#!/system/bin/sh
# Controlled GFX user-fence A/B; same diag3-avail base and reset observer in both ICDs.
set -u
cd "${1:?fresh directory}" || exit 1
[ ! -e controls ] || exit 2
mkdir -p controls/diag || exit 1
export MESA_SHADER_CACHE_DISABLE=true
export QUASAR_DIAG_DIR="$PWD/controls/diag"
busy() { ps -A -o COMM | grep -Eqi '^[[:space:]]*\[?(Cuphead|gta_sa)\.exe\]?[[:space:]]*$'; }
run() {
    tag=$1
    shift
    if busy; then echo "STOP game running"; exit 2; fi
    timeout -s KILL 45 "$@" > "controls/$tag.log" 2>&1
    result=$?
    printf '%s exit=%s\n' "$tag" "$result" | tee -a controls/exits.txt
    if [ "$result" -ne 0 ]; then cat "controls/$tag.log"; exit 1; fi
}
cat /sys/kernel/gpu/gpu_info > controls/gpu-info-before.txt
for variant in uf1 uf0; do
    ICD="$PWD/$variant/vulkan.quasar.so"
    QUASAR_DIAG_STAT_MS=250 QUASAR_DIAG_STALL_MS=500 run "stall-$variant" ./vk-stall-probe "$ICD" stall.comp.spv 1200
    for i in 1 2 3; do
        run "zero-$variant-$i" ./vk-stall-probe "$ICD" stall.comp.spv 800 zero
    done
    if busy; then echo "STOP game running"; exit 2; fi
    sh ./run-diag3-regression-device.sh "$PWD/$variant" > "controls/regression-$variant.log" 2>&1
    result=$?
    printf 'regression-%s exit=%s\n' "$variant" "$result" | tee -a controls/exits.txt
    if [ "$result" -ne 0 ]; then cat "controls/regression-$variant.log"; exit 1; fi
done
cat /sys/kernel/gpu/gpu_info > controls/gpu-info-after.txt
grep -H '^ZERO' controls/zero-*.log > controls/zero-summary.txt
printf 'controls_diag4=COLLECTED\n'
