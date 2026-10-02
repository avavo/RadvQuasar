#!/system/bin/sh
# Rendering/GPU regression of the diag3 addon against the 0019 outputs already on the device.
#   sh run-diag3-regression-device.sh <fresh-dir-containing-vulkan.quasar.so>
# Runs as uid 2000 (adb shell). Refuses to run next to Cuphead/GTA SA. Each process is
# killed after 45 s. The diag3 logs go to <dir>/diag via TMPDIR.
set -u
cd "${1:?fresh test directory required}" || exit 1
[ -f vulkan.quasar.so ] || exit 1
[ ! -e regression ] || exit 2
mkdir -p regression/scenes-diag3 diag || exit 1
export MESA_SHADER_CACHE_DISABLE=true
export TMPDIR="$PWD/diag"
BASE=/data/local/tmp/quasar-gta-0018-20261001
REF=/data/local/tmp/quasar-0019-20261001-01/regression/scenes-new
ICD="$PWD/vulkan.quasar.so"
busy() { ps -A -o NAME,ARGS | grep -Eqi 'Cuphead\.exe|gta_sa\.exe'; }
run() {
    tag=$1
    shift
    if busy; then echo "STOP game running"; exit 2; fi
    timeout -s KILL 45 "$@" > "regression/$tag.log" 2>&1
    result=$?
    printf '%s exit=%s\n' "$tag" "$result" | tee -a regression/exits.txt
    if [ "$result" -ne 0 ] && [ "$result" -ne 3 ]; then cat "regression/$tag.log"; exit 1; fi
}
for i in 1 2 3; do
    run "triangle-diag3-$i" "$BASE/gfx/vktri" "$ICD" "$BASE/gfx/triangle.vert.spv" "$BASE/gfx/triangle.frag.spv"
done
run opaque "$BASE/opaque-probe" "$ICD"
run native-dma "$BASE/opaque-probe" "$ICD" native-dma
run ahb "$BASE/ahb-probe" --lib "$ICD" --only t1,t2,t3,t4 --w 64 --h 64 --frames 3
run image-memory-256 ./vk-image-memory-probe "$ICD" . 4 256
for scene in $("$BASE/l1/vkscenes" list); do
    if busy; then echo "STOP game running"; exit 2; fi
    timeout -s KILL 45 "$BASE/l1/vkscenes" "$ICD" "$BASE/l1/spv" regression/scenes-diag3 "$scene" \
        > "regression/scenes-diag3/$scene.log" 2>&1
    result=$?
    printf '%s exit=%s\n' "$scene" "$result" >> regression/scenes-diag3/exits.txt
    if [ "$result" -ne 0 ] && [ "$result" -ne 3 ]; then cat "regression/scenes-diag3/$scene.log"; exit 1; fi
done
same=0
diff=0
missing=0
for ref in "$REF"/*.bin; do
    name=${ref##*/}
    if [ ! -f "regression/scenes-diag3/$name" ]; then
        missing=$((missing + 1))
        echo "MISSING $name" >> regression/compare.txt
    elif cmp -s "$ref" "regression/scenes-diag3/$name"; then
        same=$((same + 1))
    else
        diff=$((diff + 1))
        echo "DIFF $name" >> regression/compare.txt
    fi
done
extra=$(ls regression/scenes-diag3/*.bin | wc -l)
faults=$(cat diag/*.log 2>/dev/null | grep -c 'QUASAR_DIAG FAULT')
printf 'scenes_0019_vs_diag3 same=%s diff=%s missing=%s diag3_outputs=%s diag_faults=%s\n' \
    "$same" "$diff" "$missing" "$extra" "$faults" | tee -a regression/compare.txt
printf 'regression_diag3=COLLECTED\n'
